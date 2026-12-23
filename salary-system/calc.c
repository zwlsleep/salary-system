#include "salary.h"

#include <math.h>
#include <stdio.h>

/* ==================== 工资、个税与五险一金计算 ==================== */

long long money_to_cents(double amount)
{
    if (!isfinite(amount)) return 0;
    if (amount >= 0.0) return (long long)(amount * 100.0 + 0.5);
    return (long long)(amount * 100.0 - 0.5);
}

double money_from_cents(long long cents)
{
    return (double)cents / 100.0;
}

static long long monthly_tax_cents(long long taxable_c)
{
    long long rate_percent;
    long long deduction_cents;
    if (taxable_c <= 0) return 0;
    if (taxable_c < 300001) { rate_percent = 3; deduction_cents = 0; }
    else if (taxable_c < 1200001) { rate_percent = 10; deduction_cents = 21000; }
    else if (taxable_c < 2500001) { rate_percent = 20; deduction_cents = 141000; }
    else if (taxable_c < 3500001) { rate_percent = 25; deduction_cents = 266000; }
    else if (taxable_c < 5500001) { rate_percent = 30; deduction_cents = 441000; }
    else if (taxable_c < 8000001) { rate_percent = 35; deduction_cents = 716000; }
    else { rate_percent = 45; deduction_cents = 1516000; }
    return (taxable_c * rate_percent - deduction_cents * 100 + 50) / 100;
}

static long long annual_tax_cents(long long taxable_c)
{
    long long rate_percent;
    long long deduction_cents;
    if (taxable_c <= 0) return 0;
    if (taxable_c <= 3600000) { rate_percent = 3; deduction_cents = 0; }
    else if (taxable_c <= 14400000) { rate_percent = 10; deduction_cents = 252000; }
    else if (taxable_c <= 30000000) { rate_percent = 20; deduction_cents = 1692000; }
    else if (taxable_c <= 42000000) { rate_percent = 25; deduction_cents = 3192000; }
    else if (taxable_c <= 66000000) { rate_percent = 30; deduction_cents = 5292000; }
    else if (taxable_c <= 96000000) { rate_percent = 35; deduction_cents = 8592000; }
    else { rate_percent = 45; deduction_cents = 18192000; }
    return (taxable_c * rate_percent - deduction_cents * 100 + 50) / 100;
}

static long long clamp_base_cents(long long base_c, double min_yuan, double max_yuan)
{
    long long min_c = money_to_cents(min_yuan);
    long long max_c = money_to_cents(max_yuan);
    if (max_c > 0 && base_c > max_c) base_c = max_c;
    if (base_c < min_c) base_c = min_c;
    return base_c;
}

static long long rate_cents(long long base_c, double rate)
{
    long long basis_points = (long long)(rate * 10000.0 + 0.5);
    if (base_c <= 0 || basis_points <= 0) return 0;
    return (base_c * basis_points + 5000) / 10000;
}

typedef struct tax_history {
    long long income_c;
    long long social_c;
    long long tax_c;
    int months;
} TaxHistory;

static void collect_tax_history(long emp_id, int month, TaxHistory *history)
{
    int year = month / 100;
    int current_month = month % 100;
    int m;
    for (m = 1; m < current_month; ++m) {
        char file[64];
        Node *first = NULL, *last = NULL;
        Node *found;
        if (!month_filename(year * 100 + m, file, sizeof file)) continue;
        if (load_month(file, &first, &last) != 0) {
            free_list(first);
            continue;
        }
        found = find_effective(first, emp_id);
        if (found != NULL) {
            ++history->months;
            history->income_c += money_to_cents(found->gross);
            history->social_c += money_to_cents(found->house_fund)
                + money_to_cents(found->pension) + money_to_cents(found->medical)
                + money_to_cents(found->unemp);
            history->tax_c += money_to_cents(found->tax);
        }
        free_list(first);
    }
}

void calc_salary(Node* p)
{
    long long base_c, post_c, other_c, bonus_c;
    long long house_base_c, pension_base_c, medical_base_c, unemp_base_c;
    long long gross_c, house_c, pension_c, medical_c, unemp_c, social_c;
    long long tax_c, deduct_c, net_c;
    if (p == NULL) return;
    base_c = money_to_cents(p->base_pay);
    post_c = money_to_cents(p->post_allow);
    other_c = money_to_cents(p->other_allow);
    bonus_c = money_to_cents(p->bonus);
    gross_c = base_c + post_c + other_c + bonus_c;
    house_base_c = clamp_base_cents(base_c, HOUSE_FUND_BASE_MIN, HOUSE_FUND_BASE_MAX);
    pension_base_c = clamp_base_cents(base_c, PENSION_BASE_MIN, PENSION_BASE_MAX);
    medical_base_c = clamp_base_cents(base_c, MEDICAL_BASE_MIN, MEDICAL_BASE_MAX);
    unemp_base_c = clamp_base_cents(base_c, UNEMP_BASE_MIN, UNEMP_BASE_MAX);
    house_c = rate_cents(house_base_c, HOUSE_FUND_RATE);
    pension_c = rate_cents(pension_base_c, PENSION_RATE);
    medical_c = rate_cents(medical_base_c, MEDICAL_RATE);
    unemp_c = rate_cents(unemp_base_c, UNEMP_RATE);
    social_c = house_c + pension_c + medical_c + unemp_c;
    if (cur_month > 0) {
        TaxHistory history = { 0, 0, 0, 0 };
        long long taxable_c;
        long long due_c;
        collect_tax_history(p->emp_id, cur_month, &history);
        taxable_c = history.income_c + gross_c - history.social_c - social_c
                  - (long long)(TAX_THRESHOLD * 100.0 + 0.5) * (history.months + 1);
        due_c = annual_tax_cents(taxable_c);
        tax_c = due_c - history.tax_c;
        if (tax_c < 0) tax_c = 0;
    } else {
        tax_c = monthly_tax_cents(gross_c - social_c
                                  - (long long)(TAX_THRESHOLD * 100.0 + 0.5));
    }
    deduct_c = tax_c + social_c;
    net_c = gross_c - deduct_c;
    p->gross = money_from_cents(gross_c);
    p->house_fund = money_from_cents(house_c);
    p->pension = money_from_cents(pension_c);
    p->medical = money_from_cents(medical_c);
    p->unemp = money_from_cents(unemp_c);
    p->tax = money_from_cents(tax_c);
    p->total_deduct = money_from_cents(deduct_c);
    p->net = money_from_cents(net_c);
}

void calc_all(void)
{
    Node *p;
    for (p = head; p != NULL; p = p->next) calc_salary(p);
}

double calc_tax(double taxable)
{
    long long taxable_c;
    if (!(taxable > 0.0)) return 0.0;
    taxable_c = money_to_cents(taxable);
    return money_from_cents(monthly_tax_cents(taxable_c));
}

