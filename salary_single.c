/* 企业员工薪资管理系统 —— 单文件独立版本（C11） */

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER) && _MSC_VER >= 1900
#pragma execution_character_set("utf-8")
#endif

#ifdef _WIN32
#include <windows.h>
#include <conio.h>
#include <io.h>
#else
#include <dirent.h>
#include <termios.h>
#include <unistd.h>
#include <sys/select.h>
#endif

#define NAME_SIZE 20
#define DEPT_SIZE 20
#define TITLE_SIZE 20
#define REMARK_SIZE 64

#define PENSION_RATE 0.08
#define MEDICAL_RATE 0.02
#define UNEMP_RATE 0.005
#define HOUSE_FUND_RATE 0.12
#define TAX_THRESHOLD 5000.0

/* 各险种缴费基数上下限（元）；按当地政策调整后生效。 */
#define PENSION_BASE_MIN 0.0
#define PENSION_BASE_MAX 100000000.0
#define MEDICAL_BASE_MIN 0.0
#define MEDICAL_BASE_MAX 100000000.0
#define UNEMP_BASE_MIN 0.0
#define UNEMP_BASE_MAX 100000000.0
#define HOUSE_FUND_BASE_MIN 0.0
#define HOUSE_FUND_BASE_MAX 100000000.0

#define EMP_ID_LENGTH 6
#define EMP_ID_MIN 100000
#define EMP_ID_MAX 999999

#define PAGE_SIZE 10

struct salary_info {
    long emp_id;
    char name[NAME_SIZE];
    char dept[DEPT_SIZE];
    char title[TITLE_SIZE];
    double base_pay;
    double post_allow;
    double other_allow;
    double bonus;
    double gross;
    double tax;
    double house_fund;
    double pension;
    double medical;
    double unemp;
    double total_deduct;
    double net;
    int deleted;
    char remark[REMARK_SIZE];
    struct salary_info* prev;
    struct salary_info* next;
};

typedef struct salary_info SalaryInfo;
typedef struct salary_info Node;

extern Node* head;
extern Node* tail;
extern long count;
extern int cur_month;
extern int dirty;

struct menu_state {
    int end_of_input;
    int input_error;
    int signed_out;
};

typedef struct menu_state Input;

Input handle_choice(int choice);
Input menu(void);
Input month_manage(void);
Input month_compare(void);
Input add_record(void);
Input display(void);
Input find(void);
Input modify(void);
Input del_record(void);
Input statistics(void);
Input sort(void);
Input report_print(void);
Input help(void);

int load_month(const char* file, Node** head, Node** tail);
int save_month(const char* file, Node* head);
Node* find_by_id(Node* head, long id);
long get_count(void);
void set_text_format(int escaped);
int write_escaped_field(FILE *out, const char *key, const char *value);
int text_is_safe(const char *text, int required);
void set_list(void);
int exist(long id);
Node* remove_node(Node* p);
Input warn_exit(void);
void menu_pause(void);
void clrscr(void);
int YesOrNo(void);
void print_newline(void);
void print_money(double amount);
void print_money_column(double amount, size_t width);

void calc_salary(Node* p);
void calc_all(void);
double calc_tax(double taxable);
long long money_to_cents(double amount);
double money_from_cents(long long cents);

/* 各模块共用的输入、链表和档案接口。 */
int read_line(char **line, size_t *allocated);
int ask_yes_no(const char *prompt);
int ask_choice(const char *prompt, int low, int high);
int ui_menu_select(const char *title, int width, const char *rows[], int row_count, const char *prompt);
int ask_text(const char *prompt, char *out, size_t size, int required);
int ask_int(const char *prompt, long low, long high, long *out);
int ask_money(const char *prompt, double *out);
int ask_emp_id(const char *prompt, long *out);
int read_id(const char *prompt, long *out, int allow_cancel);
int ask_period(const char *prompt, int *out);
int read_node(FILE *in, Node **out);
void free_list(Node *first);
void rebuild_links(Node *first);
void link_tail(Node *node);
int append_node(Node *node);
void recalc_if_active(void);
void sort_nodes(int field, int descending);
int valid_active(const Node *p);
int month_filename(int month, char *out, size_t size);
int month_exists(int month);
int open_period(int month);
int save_current(void);
int signed_out_with_changes(void);
int ensure_month_open(void);
int choose_month(void);
Node *find_effective(Node *first, long id);
void print_record(const Node *p, int index);
void print_record_head(void);
void print_record_foot(void);
void print_single_record(const Node *p);
int ui_record_table_width(void);
int print_page(const Node *first, int show_deleted);
int browse_records(Node **items, int total, const char *title);
void print_report(void);
int print_reports(const char *filename, int summary);

/* 统一界面框线与分页输入。 */
void ui_title_box(FILE *out, const char *title, int width);
void ui_box_header(FILE *out, const char *title, int width);
void ui_box_row(FILE *out, const char *text, int width);
void ui_box_end(FILE *out, int width);
int ui_table_width(const int *widths, int cols);
void ui_table_rule(FILE *out, const char *left, const char *middle,
                   const char *right, const int *widths, int count);
void ui_table_row(FILE *out, const char *cells[], const int *widths, int count);
int ask_page_nav(void);
int ui_browse_rows(const char *title, const char *subtitle, const char *heads[],
                   const int *widths, int cols, const char *cells[], int row_count);

/* ==================== 程序入口与 Windows 控制台编码配置 ==================== */

#if defined(_WIN32)
static void configure_console(void)
{
#if !defined(_MSC_VER) || _MSC_VER >= 1900
    const unsigned char *probe = (const unsigned char *)"企业";
    if (probe[0] == 0xE4 && probe[1] == 0xBC) {
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
    } else {
        SetConsoleOutputCP(936);
        SetConsoleCP(936);
    }
#endif
}
#else
static void configure_console(void)
{
}
#endif

int main(void)
{
    Input state;
    configure_console();
    setvbuf(stdin, NULL, _IONBF, 0);
    for (;;) {
        state = menu();
        if (state.end_of_input) {
            if (cur_month > 0 && dirty && signed_out_with_changes()) break;
            if (feof(stdin)) break;
            clearerr(stdin);
        } else if (state.signed_out) {
            if (cur_month > 0 && dirty && !signed_out_with_changes()) continue;
            break;
        }
    }
    free_list(head);
    head = tail = NULL;
    count = cur_month = 0;
    dirty = 0;
    return 0;
}

/* ==================== 主菜单与职工管理菜单 ==================== */

static Input employee_manage(void)
{
    for (;;) {
        int choice;
        Input result;
        char title[64];
        static const char *rows[] = {
            " 1. 录入职工", " 2. 显示列表", " 3. 查询记录",
            " 4. 修改记录", " 5. 删除记录", " 6. 打开或新建月份",
            " 0. 返回"
        };
        clrscr();
        if (cur_month > 0)
            snprintf(title, sizeof title, "职工管理（当前 %04d%02d）",
                     cur_month / 100, cur_month % 100);
        else snprintf(title, sizeof title, "职工管理");
        printf("\n");
        choice = ui_menu_select(title, 44, rows, 7, "请选择：");
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 0, 0};
        if (choice == 6) {
            int st = choose_month();
            if (st == 1) return (Input){0, 0, 1};
            if (st < 0) continue;
            menu_pause();
            continue;
        }
        switch (choice) {
        case 1: result = add_record(); break;
        case 2: result = display(); break;
        case 3: result = find(); break;
        case 4: result = modify(); break;
        default: result = del_record(); break;
        }
        if (result.end_of_input || result.signed_out) return result;
        if (result.input_error) continue;
        if (choice != 2 && choice != 3) menu_pause();
    }
}

Input handle_choice(int choice)
{
    switch (choice) {
    case 1: return month_manage();
    case 2: return employee_manage();
    case 3: return statistics();
    case 4: return help();
    case 0: return (Input){0, 0, 1};
    default: printf("\n请输入 0～4。\n"); return (Input){0, 0, 0};
    }
}

Input menu(void)
{
    static const char *rows[] = {
        " 1. 月度档案", " 2. 职工管理", " 3. 统计汇总",
        " 4. 帮助", " 0. 退出"
    };
    char title[64];
    int choice;
    clrscr();
    if (cur_month > 0)
        snprintf(title, sizeof title, "企业员工薪资管理系统（%04d%02d）",
                 cur_month / 100, cur_month % 100);
    else snprintf(title, sizeof title, "企业员工薪资管理系统");
    printf("\n");
    choice = ui_menu_select(title, 44, rows, 5, "请选择：");
    if (choice < 0) return (Input){1, 0, 0};
    return handle_choice(choice);
}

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

/* ==================== 全局链表状态与链表基础操作 ==================== */

Node* head = NULL;
Node* tail = NULL;
long count = 0;
int cur_month = 0;
int dirty = 0;

void free_list(Node *first)
{
    Node *p = first;
    while (p != NULL) {
        Node *next = p->next;
        free(p);
        p = next;
    }
}

void rebuild_links(Node *first)
{
    Node *prev = NULL;
    Node *p = first;
    while (p != NULL) {
        p->prev = prev;
        prev = p;
        p = p->next;
    }
}

void link_tail(Node *node)
{
    node->prev = tail;
    node->next = NULL;
    if (tail != NULL) tail->next = node;
    else head = node;
    tail = node;
    ++count;
}

int append_node(Node *node)
{
    if (node == NULL || !valid_active(node)) return 0;
    if (find_by_id(head, node->emp_id) != NULL) return 0;
    link_tail(node);
    return 1;
}

void recalc_if_active(void)
{
    if (head != NULL && cur_month > 0) calc_all();
}

/* ==================== 档案文件读取与解析 ==================== */

static void trim_line_end(char *s)
{
    size_t n = strlen(s);
    if (n > 0 && s[n - 1] == '\n') s[--n] = '\0';
    if (n > 0 && s[n - 1] == '\r') s[--n] = '\0';
}

/* 返回 0 成功、-1 输入/内存错误、-2 打开或读取错误、-3 文件内容无效。 */
int load_month(const char* file, Node** out_head, Node** out_tail)
{
    char line[128];
    char *end;
    long total;
    long i;
    int format;
    FILE *input;
    Node *first = NULL;
    Node *last = NULL;
    if (file == NULL || out_head == NULL || out_tail == NULL) return -1;
    input = fopen(file, "rb");
    if (input == NULL) return -2;
    if (fgets(line, sizeof line, input) == NULL) {
        fclose(input);
        return -3;
    }
    trim_line_end(line);
    if (strcmp(line, "SALARY_TEXT_1") == 0) format = 1;
    else if (strcmp(line, "SALARY_TEXT_2") == 0) format = 2;
    else {
        fclose(input);
        return -3;
    }
    if (fgets(line, sizeof line, input) == NULL) {
        fclose(input);
        return -3;
    }
    trim_line_end(line);
    if (strncmp(line, "total=", 6) != 0) {
        fclose(input);
        return -3;
    }
    total = strtol(line + 6, &end, 10);
    if (*end != '\0' || end == line + 6 || total < 0 || total > LONG_MAX / 64L) {
        fclose(input);
        return -3;
    }
    set_text_format(format == 2);
    for (i = 0; i < total; ++i) {
        Node *p = NULL;
        if (read_node(input, &p) != 0 || find_by_id(first, p->emp_id) != NULL) {
            if (p != NULL) free(p);
            free_list(first);
            fclose(input);
            return -3;
        }
        if (last != NULL) last->next = p;
        else first = p;
        p->prev = last;
        last = p;
    }
    if (fgetc(input) != EOF || ferror(input)) {
        free_list(first);
        fclose(input);
        return -3;
    }
    fclose(input);
    *out_head = first;
    *out_tail = last;
    return 0;
}

/* ==================== 档案文件保存 ==================== */

/* 以 UTF-8 文本格式保存，文件可直接用记事本/编辑器查看。
   返回 0 成功，非 0 失败。 */
int save_month(const char* file, Node* head)
{
    static const char magic[] = "SALARY_TEXT_2";
    char temp[FILENAME_MAX];
    FILE *output;
    Node *p;
    long total = 0;
    int index = 0;
    int ok;
    if (file == NULL || file[0] == '\0') {
        printf("\n[档案] 先新建或打开一个月份，再保存。\n");
        return 1;
    }
    for (p = head; p != NULL; p = p->next) ++total;
    if (snprintf(temp, sizeof temp, "%s.tmp", file) >= (int)sizeof temp) return 1;
    output = fopen(temp, "wb");
    if (output == NULL) {
        printf("\n[档案] 无法写入临时文件，请检查所在目录权限或空间。\n");
        return 1;
    }
    if (fprintf(output, "%s\ntotal=%ld\n", magic, total) < 0) goto fail;
    for (p = head; p != NULL; p = p->next) {
        ++index;
        if (fprintf(output, "--- 记录 %d ---\n编号=%06ld\n", index, p->emp_id) < 0) goto fail;
        if (write_escaped_field(output, "姓名=", p->name) != 0) goto fail;
        if (write_escaped_field(output, "部门=", p->dept) != 0) goto fail;
        if (write_escaped_field(output, "职务=", p->title) != 0) goto fail;
        if (fprintf(output,
                    "基本工资=%.2f\n"
                    "岗位津贴=%.2f\n"
                    "其他补贴=%.2f\n"
                    "奖金=%.2f\n"
                    "应发=%.2f\n"
                    "个税=%.2f\n"
                    "公积金=%.2f\n"
                    "养老=%.2f\n"
                    "医疗=%.2f\n"
                    "失业=%.2f\n"
                    "扣除合计=%.2f\n"
                    "实发=%.2f\n"
                    "已删除=%d\n",
                    p->base_pay, p->post_allow, p->other_allow, p->bonus,
                    p->gross, p->tax, p->house_fund, p->pension, p->medical, p->unemp,
                    p->total_deduct, p->net, p->deleted ? 1 : 0) < 0) goto fail;
        if (write_escaped_field(output, "备注=", p->remark) != 0) goto fail;
    }
    if (fflush(output) != 0 || fclose(output) != 0) {
        remove(temp);
        return 1;
    }
    ok = rename(temp, file) == 0;
#ifdef _WIN32
    if (!ok) {
        remove(file);
        ok = rename(temp, file) == 0;
    }
#endif
    if (!ok) remove(temp);
    return ok ? 0 : 1;
fail:
    fclose(output);
    remove(temp);
    return 1;
}

/* ==================== 记录校验、计数与编号查找 ==================== */

Node* find_by_id(Node* head, long id)
{
    Node *p;
    for (p = head; p != NULL; p = p->next) {
        if (p->emp_id == id) return p;
    }
    return NULL;
}

long get_count(void)
{
    return count;
}

int exist(long id)
{
    Node *p = find_by_id(head, id);
    return p != NULL && p->deleted == 0;
}

void set_list(void)
{
    head = NULL;
    tail = NULL;
    count = 0;
}

Node *find_effective(Node *first, long id)
{
    Node *p = find_by_id(first, id);
    return p != NULL && p->deleted == 0 ? p : NULL;
}

int valid_active(const Node *p)
{
    const char *fields[3];
    int i;
    size_t n;
    if (p == NULL || p->emp_id < EMP_ID_MIN || p->emp_id > EMP_ID_MAX
        || p->deleted != 0 || !isfinite(p->base_pay) || p->base_pay < 0.0
        || p->base_pay > 100000000.0) return 0;
    fields[0] = p->name;
    fields[1] = p->dept;
    fields[2] = p->title;
    for (i = 0; i < 3; ++i) {
        if (!memchr(fields[i], '\0', NAME_SIZE)) return 0;
        n = strlen(fields[i]);
        if (n == 0 || n >= NAME_SIZE || !text_is_safe(fields[i], 1)) return 0;
    }
    if (!memchr(p->remark, '\0', REMARK_SIZE)
        || strlen(p->remark) >= REMARK_SIZE
        || !text_is_safe(p->remark, 0)
        || !isfinite(p->post_allow) || p->post_allow < 0.0
        || !isfinite(p->other_allow) || p->other_allow < 0.0
        || !isfinite(p->bonus) || p->bonus < 0.0
        || p->gross > 100000000.0 || p->net > 100000000.0) return 0;
    return 1;
}

/* ==================== 职工列表显示与分页 ==================== */

static const int record_widths[12] = { 4, 6, 10, 8, 8, 11, 10, 10, 10, 10, 11, 4 };
static const char *record_heads[12] = {
    "序号", "编号", "姓名", "部门", "职务", "应发",
    "公积金", "养老", "医疗", "失业", "实发", "状态"
};

int ui_record_table_width(void)
{
    return ui_table_width(record_widths, 12);
}

void print_record_head(void)
{
    ui_table_rule(stdout, "┌", "┬", "┐", record_widths, 12);
    ui_table_row(stdout, record_heads, record_widths, 12);
    ui_table_rule(stdout, "├", "┼", "┤", record_widths, 12);
}

void print_record_foot(void)
{
    ui_table_rule(stdout, "└", "┴", "┘", record_widths, 12);
}

void print_record(const Node *p, int index)
{
    char buffers[12][32];
    const char *cells[12];
    int i;
    if (p == NULL) return;
    snprintf(buffers[0], sizeof buffers[0], "%d", index);
    snprintf(buffers[1], sizeof buffers[1], "%06ld", p->emp_id);
    snprintf(buffers[2], sizeof buffers[2], "%s", p->name);
    snprintf(buffers[3], sizeof buffers[3], "%s", p->dept);
    snprintf(buffers[4], sizeof buffers[4], "%s", p->title);
    snprintf(buffers[5], sizeof buffers[5], "%.2f", p->gross);
    snprintf(buffers[6], sizeof buffers[6], "%.2f", p->house_fund);
    snprintf(buffers[7], sizeof buffers[7], "%.2f", p->pension);
    snprintf(buffers[8], sizeof buffers[8], "%.2f", p->medical);
    snprintf(buffers[9], sizeof buffers[9], "%.2f", p->unemp);
    snprintf(buffers[10], sizeof buffers[10], "%.2f", p->net);
    snprintf(buffers[11], sizeof buffers[11], "%s", p->deleted ? "已删" : "有效");
    for (i = 0; i < 12; ++i) cells[i] = buffers[i];
    ui_table_row(stdout, cells, record_widths, 12);
}

void print_single_record(const Node *p)
{
    if (p == NULL) return;
    print_record_head();
    print_record(p, 1);
    print_record_foot();
}

int browse_records(Node **items, int total, const char *title)
{
    int page = 1;
    int pages;
    int i;
    int box_width = ui_record_table_width() - 2;
    if (total <= 0) {
        clrscr();
        printf("无记录。\n");
        return 0;
    }
    pages = (total + PAGE_SIZE - 1) / PAGE_SIZE;
    for (;;) {
        int start = (page - 1) * PAGE_SIZE;
        int end = start + PAGE_SIZE;
        if (end > total) end = total;
        clrscr();
        ui_title_box(stdout, title, box_width);
        printf("第 %d / %d 页，共 %d 条记录\n", page, pages, total);
        print_record_head();
        for (i = start; i < end; ++i) print_record(items[i], i + 1);
        print_record_foot();
        i = ask_page_nav();
        if (i == 0) return 0;
        if (i == 1) {
            if (page < pages) ++page;
            else printf("已是最后一页。\n");
        } else {
            if (page > 1) --page;
            else printf("已是第一页。\n");
        }
    }
}

int print_page(const Node *first, int show_deleted)
{
    const Node *p;
    Node **items;
    int total = 0;
    int used = 0;
    for (p = first; p != NULL; p = p->next) {
        if (!p->deleted || show_deleted) ++total;
    }
    if (total == 0) {
        clrscr();
        printf("无记录。\n");
        menu_pause();
        return 0;
    }
    items = malloc((size_t)total * sizeof *items);
    if (items == NULL) {
        clrscr();
        printf("内存不足，无法显示列表。\n");
        menu_pause();
        return 0;
    }
    for (p = first; p != NULL; p = p->next) {
        if (!p->deleted || show_deleted) items[used++] = (Node *)p;
    }
    browse_records(items, total, "职工记录列表");
    free(items);
    return 0;
}

Input display(void)
{
    clrscr();
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    for (;;) {
        int choice;
        static const char *rows[] = {
            " 1. 有效记录", " 2. 含已删除", " 0. 返回"
        };
        clrscr();
        choice = ui_menu_select("显示列表", 44, rows, 3, "请选择：");
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 1, 0};
        print_page(head, choice == 2);
    }
}

/* ==================== 录入职工记录 ==================== */

static Node *input_record(Node *p)
{
    int ok = ask_text("姓名：", p->name, sizeof p->name, 1)
          && ask_text("部门：", p->dept, sizeof p->dept, 1)
          && ask_text("职务：", p->title, sizeof p->title, 1)
          && ask_money("基本工资：", &p->base_pay)
          && ask_money("岗位津贴：", &p->post_allow)
          && ask_money("其他补贴：", &p->other_allow)
          && ask_money("奖金：", &p->bonus)
          && ask_text("备注（可留空）：", p->remark, sizeof p->remark, 0);
    return ok ? p : NULL;
}

static int commit_new(Node *p)
{
    int was_dirty = dirty;
    calc_salary(p);
    if (!append_node(p)) {
        printf("编号重复或记录输入无效，未添加。\n");
        return 0;
    }
    dirty = 1;
    if (save_current() == 0) {
        printf("新增完成。\n");
        return 1;
    }
    if (p->prev != NULL) p->prev->next = NULL;
    else head = NULL;
    tail = p->prev;
    p->prev = p->next = NULL;
    if (count > 0) --count;
    dirty = was_dirty;
    return 0;
}

Input add_record(void)
{
    long id;
    Node *p;
    clrscr();
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    printf("\n");
    ui_title_box(stdout, "录入职工记录", ui_record_table_width() - 2);
    if (!ask_emp_id("六位职工编号（输入 0 返回）：", &id)) return (Input){1, 0, 0};
    if (id == 0) return (Input){0, 1, 0};
    if (exist(id)) { printf("编号已存在。\n"); return (Input){0, 0, 0}; }
    p = calloc(1, sizeof *p);
    if (p == NULL) { printf("内存不足。\n"); return (Input){0, 0, 0}; }
    p->emp_id = id;
    if (input_record(p) == NULL) {
        free(p);
        return (Input){1, 0, 0};
    }
    calc_salary(p);
    print_single_record(p);
    if (ask_yes_no("确认添加")) {
        if (commit_new(p)) return (Input){0, 0, 0};
    } else printf("已取消。\n");
    free(p);
    return (Input){0, 0, 0};
}

/* ==================== 删除、恢复与永久删除职工记录 ==================== */

Input del_record(void)
{
    long id;
    Node *p;
    int action;
    int was_dirty;
    clrscr();
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    printf("\n");
    ui_title_box(stdout, "删除职工记录", ui_record_table_width() - 2);
    if (!ask_emp_id("职工编号（0 返回）：", &id)) return (Input){1, 0, 0};
    if (id == 0) return (Input){0, 1, 0};
    p = find_by_id(head, id);
    if (p == NULL) { printf("未找到该编号。\n"); return (Input){0, 0, 0}; }
    print_single_record(p);
    if (p->deleted) {
        int box_width = ui_record_table_width() - 2;
        static const char *rows[] = {
            " 1. 恢复", " 2. 永久删除", " 0. 返回"
        };
        action = ui_menu_select("已删除记录操作", box_width, rows, 3, "请选择：");
        if (action < 0) return (Input){1, 0, 0};
        if (action == 0) return (Input){0, 1, 0};
        if (action == 1 && ask_yes_no("确认恢复")) {
            was_dirty = dirty;
            p->deleted = 0;
            dirty = 1;
            if (save_current() == 0) printf("已恢复。\n");
            else { p->deleted = 1; dirty = was_dirty; }
        } else if (action == 2 && ask_yes_no("确认永久删除、不可恢复")) {
            Node *prev = p->prev, *next = p->next;
            if (prev != NULL) prev->next = next;
            else head = next;
            if (next != NULL) next->prev = prev;
            else tail = prev;
            if (count > 0) --count;
            was_dirty = dirty;
            dirty = 1;
            if (save_current() == 0) {
                p->prev = p->next = NULL;
                free(p);
                printf("已永久删除。\n");
            } else {
                dirty = was_dirty;
                p->prev = prev;
                p->next = next;
                if (prev != NULL) prev->next = p;
                else head = p;
                if (next != NULL) next->prev = p;
                else tail = p;
                ++count;
            }
        }
    } else {
        if (ask_yes_no("确认逻辑删除（可恢复）")) {
            was_dirty = dirty;
            p->deleted = 1;
            dirty = 1;
            if (save_current() == 0) printf("已逻辑删除。\n");
            else { p->deleted = 0; dirty = was_dirty; }
        } else printf("已取消。\n");
    }
    return (Input){0, 0, 0};
}

/* ==================== 链表节点摘除 ==================== */

Node* remove_node(Node* p)
{
    Node *victim = NULL;
    Node *q;
    if (p == NULL) return NULL;
    for (q = head; q != NULL; q = q->next) {
        if (q == p) {
            victim = q;
            break;
        }
    }
    if (victim == NULL) return NULL;
    if (victim->prev != NULL) victim->prev->next = victim->next;
    else head = victim->next;
    if (victim->next != NULL) victim->next->prev = victim->prev;
    else tail = victim->prev;
    victim->prev = NULL;
    victim->next = NULL;
    if (count > 0) --count;
    free(victim);
    return count == 0 ? NULL : (head != NULL ? head : tail);
}

/* ==================== 职工记录查询 ==================== */

static int contains(const char *text, const char *query)
{
    size_t i, j;
    if (query[0] == '\0') return 1;
    for (i = 0; text[i] != '\0'; ++i) {
        for (j = 0; query[j] != '\0'; ++j) {
            if (text[i + j] == '\0') break;
            if (tolower((unsigned char)text[i + j])
                != tolower((unsigned char)query[j])) break;
        }
        if (query[j] == '\0') return 1;
    }
    return 0;
}

static int parse_amount(const char *text, double *out)
{
    char extra;
    double n;
    if (sscanf(text, " %lf %c", &n, &extra) != 1 || !isfinite(n) || n < 0.0) return 0;
    *out = n;
    return 1;
}

static int matches(const Node *p, int field, const char *query, double low, double high)
{
    double salary;
    if (p->deleted) return 0;
    if (field <= 3) {
        const char *text = field == 0 ? p->name : field == 1 ? p->dept
                          : field == 2 ? p->title : p->remark;
        return contains(text, query);
    }
    salary = field == 6 ? p->gross : p->net;
    return salary >= low && salary <= high;
}

static Input query_records(void)
{
    int fields[] = { 7, 6, 0, 1, 2, 3 };
    for (;;) {
        int chosen, field = 0;
        long wanted_id = 0;
        char query[32] = "";
        double low = 0.0, high = 100000000.0;
        Node *p;
        Node **items;
        int total = 0, i;
        static const char *rows[] = {
            " 1. 编号", " 2. 实发区间", " 3. 应发区间", " 4. 姓名",
            " 5. 部门", " 6. 职务", " 7. 备注", " 0. 返回"
        };
        clrscr();
        printf("\n");
        chosen = ui_menu_select("查询记录", 44, rows, 8, "查询方式（0 返回）：");
        if (chosen < 0) return (Input){1, 0, 0};
        if (chosen == 0) return (Input){0, 1, 0};
        if (head == NULL) {
            printf("无记录。\n");
            menu_pause();
            continue;
        }
        if (chosen == 1) {
            if (!ask_int("六位职工编号（0 返回）：", 0, EMP_ID_MAX, &wanted_id)) return (Input){1, 0, 0};
            if (wanted_id == 0) continue;
        } else {
            field = fields[chosen - 2];
        }
        if (chosen >= 4) {
            if (!ask_text("查询关键字（不区分英文大小写；留空匹配全部）：",
                          query, sizeof query - 1, 0)) return (Input){1, 0, 0};
        } else if (chosen >= 2) {
            char bounds[2][128];
            int use_low, use_high;
            if (!ask_text("最低金额（回车不限）：", bounds[0], sizeof bounds[0], 0)
                || !ask_text("最高金额（回车不限）：", bounds[1], sizeof bounds[1], 0)) return (Input){1, 0, 0};
            use_low = bounds[0][0] != '\0';
            use_high = bounds[1][0] != '\0';
            if (use_low && !parse_amount(bounds[0], &low)) {
                printf("最低金额无效。\n"); menu_pause(); continue;
            }
            if (use_high && !parse_amount(bounds[1], &high)) {
                printf("最高金额无效。\n"); menu_pause(); continue;
            }
            if (use_low && use_high && low > high) {
                printf("最低金额不能高于最高金额。\n"); menu_pause(); continue;
            }
        }
        for (p = head; p != NULL; p = p->next) {
            if (chosen == 1 ? (p->emp_id == wanted_id && !p->deleted)
                : matches(p, field, query, low, high)) ++total;
        }
        if (total == 0) {
            printf("无符合条件的记录。\n");
            menu_pause();
            continue;
        }
        items = malloc((size_t)total * sizeof *items);
        if (items == NULL) {
            printf("内存不足，无法显示查询结果。\n");
            menu_pause();
            continue;
        }
        i = 0;
        for (p = head; p != NULL; p = p->next) {
            if (chosen == 1 ? (p->emp_id == wanted_id && !p->deleted)
                : matches(p, field, query, low, high)) items[i++] = p;
        }
        printf("共找到 %d 条。\n\n", total);
        browse_records(items, total, "查询结果");
        free(items);
    }
}

Input find(void)
{
    clrscr();
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    return query_records();
}

/* ==================== 修改职工记录 ==================== */

static int edit_text(const char *prompt, char *value, size_t size)
{
    char *line = NULL;
    size_t capacity = 0;
    for (;;) {
        printf("%s（当前 %s，回车不变）：", prompt, value);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        if (line[0] == '\0') { free(line); return 1; }
        if (strlen(line) < size && text_is_safe(line, 1)) {
            memcpy(value, line, strlen(line) + 1);
            free(line);
            return 1;
        }
        printf("输入无效，最多 %d 字节，且不能包含控制字符。\n", (int)size - 1);
    }
}

static int edit_money(const char *prompt, double *value)
{
    char *line = NULL;
    size_t capacity = 0;
    char extra;
    double n;
    for (;;) {
        printf("%s（当前 %.2f，回车不变）：", prompt, *value);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        if (line[0] == '\0') { free(line); return 1; }
        if (sscanf(line, " %lf %c", &n, &extra) == 1 && isfinite(n)
            && n >= 0.0 && n <= 100000000.0) {
            *value = n;
            free(line);
            return 1;
        }
        printf("请输入 0～100000000 的金额，回车可不修改。\n");
    }
}

Input modify(void)
{
    Node *p;
    Node copy;
    long id;
    clrscr();
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    printf("\n");
    ui_title_box(stdout, "修改职工记录", ui_record_table_width() - 2);
    if (!ask_emp_id("六位职工编号（0 返回）：", &id)) return (Input){1, 0, 0};
    if (id == 0) return (Input){0, 1, 0};
    p = find_effective(head, id);
    if (p == NULL) { printf("未找到该编号的有效记录。\n"); return (Input){0, 0, 0}; }
    print_single_record(p);
    copy = *p;
    copy.prev = copy.next = NULL;
    if (!edit_text("姓名：", copy.name, sizeof copy.name)
        || !edit_text("部门：", copy.dept, sizeof copy.dept)
        || !edit_text("职务：", copy.title, sizeof copy.title)
        || !edit_money("基本工资：", &copy.base_pay)
        || !edit_money("岗位津贴：", &copy.post_allow)
        || !edit_money("其他补贴：", &copy.other_allow)
        || !edit_money("奖金：", &copy.bonus)
        || !edit_text("备注：", copy.remark, sizeof copy.remark)) return (Input){1, 0, 0};
    calc_salary(&copy);
    print_single_record(&copy);
    if (ask_yes_no("确认保存修改")) {
        Node *prev = p->prev, *next = p->next, *held = p;
        Node original = *p;
        int was_dirty = dirty;
        *p = copy;
        p->prev = prev;
        p->next = next;
        p = held;
        dirty = 1;
        if (save_current() == 0) printf("已修改。\n");
        else { *p = original; dirty = was_dirty; }
    } else printf("已取消。\n");
    return (Input){0, 0, 0};
}

/* ==================== 职工记录排序 ==================== */

static int sort_field = 1;
static int sort_direction = -1;

static int compare_nodes(const void *a, const void *b)
{
    const Node *x = *(const Node *const *)a;
    const Node *y = *(const Node *const *)b;
    int c;
    if (x->deleted != y->deleted) return x->deleted < y->deleted ? -1 : 1;
    switch (sort_field) {
    case 1: c = x->emp_id < y->emp_id ? -1 : x->emp_id > y->emp_id; break;
    case 2: c = strcmp(x->name, y->name); if (c == 0) c = x->emp_id < y->emp_id ? -1 : x->emp_id > y->emp_id; break;
    case 3: c = strcmp(x->dept, y->dept); if (c == 0) c = x->emp_id < y->emp_id ? -1 : x->emp_id > y->emp_id; break;
    case 4: c = (x->gross < y->gross) ? -1 : (x->gross > y->gross); if (c == 0) c = x->emp_id < y->emp_id ? -1 : x->emp_id > y->emp_id; break;
    case 5: c = (x->net < y->net) ? -1 : (x->net > y->net); if (c == 0) c = x->emp_id < y->emp_id ? -1 : x->emp_id > y->emp_id; break;
    default: c = 0; break;
    }
    return sort_direction == -1 ? -c : c;
}

void sort_nodes(int field, int descending)
{
    Node *p;
    Node **items;
    long total = get_count();
    long i = 0;
    if (field < 1 || field > 5) return;
    if (total < 2) return;
    items = malloc((size_t)total * sizeof *items);
    if (items == NULL) { printf("内存不足，未排序。\n"); return; }
    sort_field = field;
    sort_direction = descending == 0 ? 1 : -1;
    for (p = head; p != NULL; p = p->next) items[i++] = p;
    for (i = 0; i < total; ++i) items[i]->prev = items[i]->next = NULL;
    qsort(items, (size_t)total, sizeof *items, compare_nodes);
    head = items[0];
    tail = items[total - 1];
    for (i = 0; i < total; ++i) {
        items[i]->prev = i > 0 ? items[i - 1] : NULL;
        items[i]->next = i < total - 1 ? items[i + 1] : NULL;
    }
    free(items);
}

Input sort(void)
{
    int field, direction, was_dirty;
    static const char *field_rows[] = {
        " 1. 编号", " 2. 姓名", " 3. 部门",
        " 4. 应发工资", " 5. 实发工资", " 0. 返回"
    };
    static const char *dir_rows[] = { " 1. 升序", " 2. 降序" };
    clrscr();
    if (get_count() == 0) { printf("\n无记录，无可排序的职工。\n"); return (Input){0, 0, 0}; }
    printf("\n");
    field = ui_menu_select("工资排序", 44, field_rows, 6, "请选择排序键：");
    if (field < 0) return (Input){1, 0, 0};
    if (field == 0) return (Input){0, 1, 0};
    clrscr();
    direction = ui_menu_select("排序方向", 44, dir_rows, 2, "请选择方向：");
    if (direction < 0) return (Input){1, 0, 0};
    was_dirty = dirty;
    sort_nodes(field, direction == 2);
    dirty = 1;
    if (save_current() == 0) printf("已将排序后的链表顺序写入档案。\n");
    else {
        sort_nodes(field, direction != 2);
        dirty = was_dirty;
        printf("排序未保存；顺序保持不变。\n");
    }
    return (Input){0, 0, 0};
}

/* ==================== 使用说明 ==================== */

Input help(void)
{
    clrscr();
    printf("\n");
    ui_box_header(stdout, "使用说明", 78);
    ui_box_row(stdout, "1. 先打开或新建月份，档案名 sal_YYYYMM.dat；切换或退出时提示未保存修改。", 78);
    ui_box_row(stdout, "2. 编号为六位数字，金额非负；录入和修改确认后自动重算并保存。", 78);
    ui_box_row(stdout, "3. 列表与查询结果每页显示 10 条：n-下一页，p-上一页，q-返回。", 78);
    ui_box_row(stdout, "4. 删除分逻辑删除与永久删除；逻辑删除记录可在「删除记录」中恢复。", 78);
    ui_box_row(stdout, "5. 统计只含有效记录。养老8%、医疗2%、失业0.5%、公积金12%", 78);
    ui_box_row(stdout, "   按基本工资乘比例并受缴费基数上下限约束；个税按年度累计预扣法计算。", 78);
    ui_box_row(stdout, "6. 部门统计、应发分段、扣除合计和工资排序结果均保存在当月档案中。", 78);
    ui_box_row(stdout, "7. 汇总报表和工资条可输出到指定 UTF-8 文本文件，同名文件会被覆盖。", 78);
    ui_box_row(stdout, "8. 编译：在本目录执行 make，运行 ./salary；需要 C11 编译器与浮点库。", 78);
    ui_box_row(stdout, "9. 菜单支持上下键选择、回车确认，也可直接输入数字选项。", 78);
    ui_box_end(stdout, 78);
    menu_pause();
    return (Input){0, 0, 0};
}

/* ==================== 跨月对比、汇总报表与工资条 ==================== */

static void format_money_cell(char *out, size_t size, int present, double value)
{
    if (present) snprintf(out, size, "%.2f", value);
    else snprintf(out, size, "--");
}

/* 返回 0 已比较，-1 输入错误，1 无可比较记录或文件错误。 */
Input month_compare(void)
{
    static const int widths[9] = { 6, 10, 12, 12, 12, 12, 12, 12, 12 };
    static const char *heads[9] = {
        "编号", "姓名", "应发(早)", "应发(晚)", "应发差",
        "实发(早)", "实发(晚)", "实发差", "说明"
    };
    int other;
    char file[64];
    char info[192];
    Node *a, *b, *other_head = NULL, *other_tail = NULL;
    Node *scan, *early, *late, *p;
    int i, j, rc;
    int max_rows = 0, row_count = 0;
    char (*row_data)[9][32];
    const char **cells;
    clrscr();
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    if (!ask_period("对比历史年月（YYYY MM，不存在则新建，0 取消）：", &other)) return (Input){1, 0, 0};
    if (other == 0) return (Input){0, 1, 0};
    if (other == cur_month || !month_filename(other, file, sizeof file)) {
        printf("请选择另一个有效月份。\n"); menu_pause(); return (Input){0, 0, 0};
    }
    if (!month_exists(other)) {
        if (save_month(file, NULL) != 0) {
            printf("无法新建对比月份（%s）。\n", file);
            menu_pause();
            return (Input){0, 0, 0};
        }
        other_head = NULL;
        other_tail = NULL;
    } else {
        rc = load_month(file, &other_head, &other_tail);
        if (rc != 0) {
            printf("对比档案无法读取或格式无效（%s）。\n", file);
            menu_pause();
            return (Input){0, 0, 0};
        }
    }
    for (p = head; p != NULL; p = p->next) if (!p->deleted) ++max_rows;
    for (p = other_head; p != NULL; p = p->next) if (!p->deleted) ++max_rows;
    if (max_rows < 1) max_rows = 1;
    row_data = malloc((size_t)max_rows * sizeof *row_data);
    cells = malloc((size_t)max_rows * 9 * sizeof *cells);
    if (row_data == NULL || cells == NULL) {
        printf("内存不足，无法生成对比结果。\n");
        free(row_data);
        free(cells);
        free_list(other_head);
        menu_pause();
        return (Input){0, 0, 0};
    }
    for (i = 0; i < 2; ++i) {
        scan = i == 0 ? head : other_head;
        for (a = scan; a != NULL; a = a->next) {
            if (a->deleted) continue;
            b = find_effective(i == 0 ? other_head : head, a->emp_id);
            if (b == NULL) {
                int m = i == 0 ? cur_month : other;
                int is_early = i == 0 ? cur_month < other : other < cur_month;
                snprintf(row_data[row_count][0], sizeof row_data[row_count][0], "%06ld", a->emp_id);
                snprintf(row_data[row_count][1], sizeof row_data[row_count][1], "%s", a->name);
                format_money_cell(row_data[row_count][2], sizeof row_data[row_count][2], is_early, a->gross);
                format_money_cell(row_data[row_count][3], sizeof row_data[row_count][3], !is_early, a->gross);
                format_money_cell(row_data[row_count][4], sizeof row_data[row_count][4], 0, 0.0);
                format_money_cell(row_data[row_count][5], sizeof row_data[row_count][5], is_early, a->net);
                format_money_cell(row_data[row_count][6], sizeof row_data[row_count][6], !is_early, a->net);
                format_money_cell(row_data[row_count][7], sizeof row_data[row_count][7], 0, 0.0);
                snprintf(row_data[row_count][8], sizeof row_data[row_count][8], "仅在 %04d%02d", m / 100, m % 100);
                for (j = 0; j < 9; ++j) cells[row_count * 9 + j] = row_data[row_count][j];
                ++row_count;
                continue;
            }
            if (i == 1) continue;
            early = cur_month < other ? a : b;
            late = cur_month < other ? b : a;
            snprintf(row_data[row_count][0], sizeof row_data[row_count][0], "%06ld", a->emp_id);
            snprintf(row_data[row_count][1], sizeof row_data[row_count][1], "%s", a->name);
            snprintf(row_data[row_count][2], sizeof row_data[row_count][2], "%.2f", early->gross);
            snprintf(row_data[row_count][3], sizeof row_data[row_count][3], "%.2f", late->gross);
            snprintf(row_data[row_count][4], sizeof row_data[row_count][4], "%.2f",
                     money_from_cents(money_to_cents(late->gross) - money_to_cents(early->gross)));
            snprintf(row_data[row_count][5], sizeof row_data[row_count][5], "%.2f", early->net);
            snprintf(row_data[row_count][6], sizeof row_data[row_count][6], "%.2f", late->net);
            snprintf(row_data[row_count][7], sizeof row_data[row_count][7], "%.2f",
                     money_from_cents(money_to_cents(late->net) - money_to_cents(early->net)));
            snprintf(row_data[row_count][8], sizeof row_data[row_count][8], "%s", "");
            for (j = 0; j < 9; ++j) cells[row_count * 9 + j] = row_data[row_count][j];
            ++row_count;
        }
    }
    free_list(other_head);
    snprintf(info, sizeof info,
             "本月 %04d%02d 对比历史 %04d%02d（差值按本月减历史计算；%s先显示的月份在左）。",
             cur_month / 100, cur_month % 100, other / 100, other % 100,
             cur_month < other ? "历史" : "本月");
    printf("\n");
    ui_browse_rows("跨月对比", info, heads, widths, 9, cells, row_count);
    free(cells);
    free(row_data);
    return (Input){0, 0, 0};
}

Input report_print(void)
{
    char file[64];
    clrscr();
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    for (;;) {
        int choice;
        static const char *rows[] = {
            " 1. 汇总报表（当前屏显示）", " 2. 工资条写文件", " 0. 返回"
        };
        clrscr();
        printf("\n");
        choice = ui_menu_select("汇总报表 / 工资条", 44, rows, 3, "请选择：");
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 0, 0};
        if (choice == 1) {
            print_report();
            continue;
        }
        if (!ask_text("打印文件名（空串取消，文件将被覆盖）：", file, sizeof file, 0)) return (Input){1, 0, 0};
        if (file[0] == '\0') continue;
        if (print_reports(file, 0) == 0) printf("已写入 %s。\n", file);
        else printf("写入失败，请检查文件名与目录权限。\n");
        menu_pause();
    }
}

/* ==================== 月度档案、历史月份读取与月份数据汇总 ==================== */

#ifdef _WIN32
#else
#endif

int month_filename(int month, char *out, size_t size)
{
    int y = month / 100;
    int m = month % 100;
    if (month <= 0 || y < 1900 || y > 9999 || m < 1 || m > 12
        || snprintf(out, size, "sal_%04d%02d.dat", y, m) >= (int)size) return 0;
    return 1;
}

int month_exists(int month)
{
    char path[64];
    FILE *f;
    if (!month_filename(month, path, sizeof path)) return 0;
    f = fopen(path, "rb");
    if (f == NULL) return 0;
    fclose(f);
    return 1;
}

static int exists_on_disk(const char *file)
{
    FILE *input;
    errno = 0;
    input = fopen(file, "rb");
    if (input != NULL) {
        fclose(input);
        return 1;
    }
    return errno != ENOENT;
}

int open_period(int month)
{
    char file[64];
    Node *first = NULL;
    Node *last = NULL;
    Node *scan;
    long loaded = 0;
    int result;
    if (!month_filename(month, file, sizeof file)) return 1;
    result = load_month(file, &first, &last);
    if (result != 0) {
        if (result == -2) printf("档案 %s 不存在或不可读。\n", file);
        else if (result == -3) printf("档案 %s 已损坏，未切换月份。\n", file);
        else printf("无法加载档案（文件或内存错误）。\n");
        return result == -2 ? 2 : 1;
    }
    for (scan = first; scan != NULL; scan = scan->next) ++loaded;
    free_list(head);
    head = first;
    tail = last;
    cur_month = month;
    count = loaded;
    dirty = 0;
    return 0;
}

static void open_or_create_period(int ym)
{
    char file[64];
    int result;
    if (!month_filename(ym, file, sizeof file)) return;
    if (!exists_on_disk(file)) {
        if (save_month(file, NULL) != 0) {
            printf("无法新建该月份。\n");
            return;
        }
        free_list(head);
        head = tail = NULL;
        count = 0;
        cur_month = ym;
        dirty = 0;
        printf("该月份不存在，已新建并打开空档案 %s。\n", file);
        return;
    }
    result = open_period(ym);
    if (result == 0) {
        long active = 0, removed = 0;
        Node *p;
        for (p = head; p != NULL; p = p->next) {
            if (p->deleted) ++removed;
            else ++active;
        }
        printf("已打开 %04d 年 %02d 月，有效记录 %ld，逻辑删除记录 %ld。\n",
               ym / 100, ym % 100, active, removed);
    }
}

int ensure_month_open(void)
{
    int ym;
    if (cur_month > 0) return 1;
    if (!ask_period("当前未打开月份，请输入要打开或新建的年月（YYYY MM，不存在则新建，0 取消）：", &ym)) return 0;
    if (ym == 0) return 0;
    open_or_create_period(ym);
    return cur_month > 0;
}

static int switch_month(int ym)
{
    int ans;
    if (dirty && cur_month > 0 && cur_month != ym) {
        ans = ask_choice("切换会放弃当前未保存的更改。(y=切换，n=取消，0=退出)：", 0, 1);
        if (ans == 0) return signed_out_with_changes() ? 1 : -1;
        if (ans <= 0) return -1;
    }
    open_or_create_period(ym);
    return 0;
}

int choose_month(void)
{
    int ym;
    clrscr();
    if (!ask_period("要打开或新建的年月（YYYY MM，不存在则新建，0 取消）：", &ym)) return -1;
    if (ym == 0) return -1;
    return switch_month(ym);
}

static int parse_archive_name(const char *name)
{
    char expected[64];
    int i, ym = 0;
    if (strlen(name) != 14) return 0;
    if (strncmp(name, "sal_", 4) != 0 || strcmp(name + 10, ".dat") != 0) return 0;
    for (i = 4; i < 10; ++i) {
        if (name[i] < '0' || name[i] > '9') return 0;
        ym = ym * 10 + (name[i] - '0');
    }
    if (!month_filename(ym, expected, sizeof expected)) return 0;
    return strcmp(expected, name) == 0 ? ym : 0;
}

static void add_month(int *months, int *count, int limit, int ym)
{
    int i;
    if (ym <= 0 || *count >= limit) return;
    for (i = 0; i < *count; ++i) if (months[i] == ym) return;
    months[(*count)++] = ym;
}

static int collect_months(int *months, int limit)
{
    int n = 0;
    int i, j;
#ifdef _WIN32
    WIN32_FIND_DATAA data;
    HANDLE handle;
    handle = FindFirstFileA("sal_*.dat", &data);
    if (handle == INVALID_HANDLE_VALUE) return 0;
    do {
        add_month(months, &n, limit, parse_archive_name(data.cFileName));
    } while (FindNextFileA(handle, &data));
    FindClose(handle);
#else
    DIR *dir;
    struct dirent *entry;
    dir = opendir(".");
    if (dir == NULL) return 0;
    while ((entry = readdir(dir)) != NULL)
        add_month(months, &n, limit, parse_archive_name(entry->d_name));
    closedir(dir);
#endif
    for (i = 1; i < n; ++i) {
        int value = months[i];
        j = i - 1;
        while (j >= 0 && months[j] > value) {
            months[j + 1] = months[j];
            --j;
        }
        months[j + 1] = value;
    }
    return n;
}

/* 0 已读取, 1 退出, -1 取消/保留, -2 EOF */
static int read_history_month(void)
{
    int months[120];
    int n, choice, i, ym;
    char row_data[122][64];
    const char *rows[122];
    n = collect_months(months, 120);
    if (n <= 0) return -1;
    printf("\n检测到已有档案月份：\n");
    for (i = 0; i < n; ++i) {
        snprintf(row_data[i], sizeof row_data[i], " %2d. %04d 年 %02d 月", i + 1,
                 months[i] / 100, months[i] % 100);
        rows[i] = row_data[i];
    }
    if (cur_month > 0)
        snprintf(row_data[n], sizeof row_data[n], "  0. 保留当前月份");
    else
        snprintf(row_data[n], sizeof row_data[n], "  0. 不读取");
    rows[n] = row_data[n];
    snprintf(row_data[n + 1], sizeof row_data[n + 1],
             " %2d. 读取其他年月（若不存在则新建月份）", n + 1);
    rows[n + 1] = row_data[n + 1];
    choice = ui_menu_select("选择月份", 52, rows, n + 2, "请选择要读取的月份：");
    if (choice < 0) return -2;
    if (choice == 0) return -1;
    if (choice == n + 1) {
        if (!ask_period("要读取的年月（YYYY MM，0 取消）：", &ym)) return -2;
        if (ym == 0) return -1;
        return switch_month(ym);
    }
    return switch_month(months[choice - 1]);
}

static void list_all_months(void)
{
    static const int widths[6] = { 8, 8, 8, 14, 14, 14 };
    static const char *heads[6] = {
        "月份", "有效人数", "已删记录", "应发合计", "扣除合计", "实发合计"
    };
    int months[120];
    int n = collect_months(months, 120);
    int i, j;
    char (*row_data)[6][32];
    const char **cells;
    if (n <= 0) { clrscr(); printf("\n暂无任何月份档案。\n"); menu_pause(); return; }
    row_data = malloc((size_t)n * sizeof *row_data);
    cells = malloc((size_t)n * 6 * sizeof *cells);
    if (row_data == NULL || cells == NULL) {
        clrscr();
        printf("内存不足，无法汇总月份数据。\n");
        free(row_data);
        free(cells);
        menu_pause();
        return;
    }
    for (i = 0; i < n; ++i) {
        char file[64];
        Node *mhead = NULL, *mtail = NULL, *p;
        long active = 0, deleted = 0;
        long long gross_c = 0, deduct_c = 0, net_c = 0;
        snprintf(row_data[i][0], sizeof row_data[i][0], "%04d-%02d",
                 months[i] / 100, months[i] % 100);
        if (!month_filename(months[i], file, sizeof file)
            || load_month(file, &mhead, &mtail) != 0) {
            snprintf(row_data[i][1], sizeof row_data[i][1], "读取失败");
            snprintf(row_data[i][2], sizeof row_data[i][2], "--");
            snprintf(row_data[i][3], sizeof row_data[i][3], "--");
            snprintf(row_data[i][4], sizeof row_data[i][4], "--");
            snprintf(row_data[i][5], sizeof row_data[i][5], "--");
            for (j = 0; j < 6; ++j) cells[i * 6 + j] = row_data[i][j];
            free_list(mhead);
            continue;
        }
        for (p = mhead; p != NULL; p = p->next) {
            if (p->deleted) { ++deleted; continue; }
            ++active;
            gross_c += money_to_cents(p->gross);
            deduct_c += money_to_cents(p->total_deduct);
            net_c += money_to_cents(p->net);
        }
        snprintf(row_data[i][1], sizeof row_data[i][1], "%ld", active);
        snprintf(row_data[i][2], sizeof row_data[i][2], "%ld", deleted);
        snprintf(row_data[i][3], sizeof row_data[i][3], "%.2f", money_from_cents(gross_c));
        snprintf(row_data[i][4], sizeof row_data[i][4], "%.2f", money_from_cents(deduct_c));
        snprintf(row_data[i][5], sizeof row_data[i][5], "%.2f", money_from_cents(net_c));
        for (j = 0; j < 6; ++j) cells[i * 6 + j] = row_data[i][j];
        free_list(mhead);
    }
    ui_browse_rows("所有月份数据", NULL, heads, widths, 6, cells, n);
    free(cells);
    free(row_data);
}

int save_current(void)
{
    char file[64];
    if (!month_filename(cur_month, file, sizeof file)) {
        printf("请先新建或打开月份。\n");
        return 1;
    }
    if (save_month(file, head) == 0) {
        dirty = 0;
        printf("已保存到 %s。\n", file);
        return 0;
    }
    printf("保存失败，原档案保持不变。\n");
    return 1;
}

int signed_out_with_changes(void)
{
    Input a = warn_exit();
    if (a.end_of_input) return 1;
    if (a.signed_out) {
        free_list(head);
        head = tail = NULL;
        count = 0;
        cur_month = 0;
        dirty = 0;
        return 1;
    }
    return 0;
}

Input month_manage(void)
{
    int pick;
    clrscr();
    pick = read_history_month();
    if (pick == -2) return (Input){1, 0, 0};
    if (pick == 1) return (Input){0, 0, 1};
    for (;;) {
        int choice;
        Input result;
        char title[64];
        static const char *rows[] = {
            " 1. 列出所有月份数据", " 2. 跨月对比",
            " 3. 汇总报表 / 工资条", " 4. 保存本月", " 0. 返回"
        };
        clrscr();
        if (cur_month > 0)
            snprintf(title, sizeof title, "月度档案（当前 %04d%02d）",
                     cur_month / 100, cur_month % 100);
        else snprintf(title, sizeof title, "月度档案");
        printf("\n");
        choice = ui_menu_select(title, 44, rows, 5, "请选择：");
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 0, 0};
        if (choice == 1) {
            list_all_months();
            result = (Input){0, 0, 0};
        }
        else if (choice == 2) result = month_compare();
        else if (choice == 3) result = report_print();
        else {
            if (cur_month <= 0 && !ensure_month_open()) continue;
            save_current();
            result = (Input){0, 0, 0};
        }
        if (result.end_of_input || result.signed_out) return result;
        if (result.input_error) continue;
        if (choice == 4) menu_pause();
    }
}

/* ==================== 控制台输入校验与金额格式化 ==================== */

#ifdef _WIN32
#else
#endif

void print_newline(void)
{
    printf("\n");
}

static size_t ui_char_columns(const unsigned char *p, size_t len)
{
    unsigned int cp;
    if (len == 1) cp = p[0];
    else if (len == 2) cp = ((unsigned int)(p[0] & 0x1F) << 6)
                          | (unsigned int)(p[1] & 0x3F);
    else if (len == 3) cp = ((unsigned int)(p[0] & 0x0F) << 12)
                          | ((unsigned int)(p[1] & 0x3F) << 6)
                          | (unsigned int)(p[2] & 0x3F);
    else if (len == 4) cp = ((unsigned int)(p[0] & 0x07) << 18)
                          | ((unsigned int)(p[1] & 0x3F) << 12)
                          | ((unsigned int)(p[2] & 0x3F) << 6)
                          | (unsigned int)(p[3] & 0x3F);
    else return 1;
    if (cp == 0) return 0;
    if ((cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x200B && cp <= 0x200F)
        || (cp >= 0x202A && cp <= 0x202E) || (cp >= 0xFE00 && cp <= 0xFE0F)) return 0;
    if ((cp >= 0x1100 && cp <= 0x115F) || cp == 0x2329 || cp == 0x232A
        || (cp >= 0x2E80 && cp <= 0xA4CF && cp != 0x303F)
        || (cp >= 0xAC00 && cp <= 0xD7A3)
        || (cp >= 0xF900 && cp <= 0xFAFF)
        || (cp >= 0xFE10 && cp <= 0xFE19)
        || (cp >= 0xFE30 && cp <= 0xFE6F)
        || (cp >= 0xFF00 && cp <= 0xFF60)
        || (cp >= 0xFFE0 && cp <= 0xFFE6)
        || (cp >= 0x1F300 && cp <= 0x1FAFF)
        || (cp >= 0x20000 && cp <= 0x3FFFD)) return 2;
    return 1;
}

static size_t ui_columns(const char *text)
{
    const unsigned char *p = (const unsigned char *)text;
    size_t used = 0;
    while (*p != '\0') {
        size_t len = *p < 0x80 ? 1 : (*p & 0xE0) == 0xC0 ? 2 :
                     (*p & 0xF0) == 0xE0 ? 3 : 4;
        used += ui_char_columns(p, len);
        p += len;
    }
    return used;
}

static void ui_repeat(FILE *out, const char *piece, int count)
{
    int i;
    for (i = 0; i < count; ++i) fputs(piece, out);
}

static void ui_text_cell(FILE *out, const char *text, int width)
{
    const unsigned char *p = (const unsigned char *)text;
    size_t used = 0;
    while (*p != '\0' && used < (size_t)width) {
        size_t len = *p < 0x80 ? 1 : (*p & 0xE0) == 0xC0 ? 2 :
                     (*p & 0xF0) == 0xE0 ? 3 : 4;
        size_t avail = strlen((const char *)p);
        size_t cols;
        if (len > avail) len = avail;
        cols = ui_char_columns(p, len);
        if (used + cols > (size_t)width) break;
        fwrite(p, 1, len, out);
        p += len;
        used += cols;
    }
    while (used < (size_t)width) {
        fputc(' ', out);
        ++used;
    }
}

static void ui_box_title_row(FILE *out, const char *title, int width)
{
    size_t cols = ui_columns(title);
    int left = cols < (size_t)width ? (int)(((size_t)width - cols) / 2) : 0;
    fputs("│", out);
    ui_repeat(out, " ", left);
    if (cols <= (size_t)width) fputs(title, out);
    else ui_text_cell(out, title, width);
    if (cols <= (size_t)width) ui_repeat(out, " ", width - left - (int)cols);
    fputs("│\n", out);
}

void ui_title_box(FILE *out, const char *title, int width)
{
    fputs("┌", out);
    ui_repeat(out, "─", width);
    fputs("┐\n", out);
    ui_box_title_row(out, title, width);
    fputs("└", out);
    ui_repeat(out, "─", width);
    fputs("┘\n", out);
}

void ui_box_header(FILE *out, const char *title, int width)
{
    fputs("┌", out);
    ui_repeat(out, "─", width);
    fputs("┐\n", out);
    ui_box_title_row(out, title, width);
    fputs("├", out);
    ui_repeat(out, "─", width);
    fputs("┤\n", out);
}

void ui_box_row(FILE *out, const char *text, int width)
{
    fputs("│ ", out);
    ui_text_cell(out, text, width - 2);
    fputs(" │\n", out);
}

void ui_box_end(FILE *out, int width)
{
    fputs("└", out);
    ui_repeat(out, "─", width);
    fputs("┘\n", out);
}

int ui_table_width(const int *widths, int cols)
{
    int i;
    int total = 1;
    for (i = 0; i < cols; ++i) total += widths[i] + 2;
    return total;
}

void ui_table_rule(FILE *out, const char *left, const char *middle,
                   const char *right, const int *widths, int count)
{
    int i;
    fputs(left, out);
    for (i = 0; i < count; ++i) {
        ui_repeat(out, "─", widths[i] + 1);
        fputs(i + 1 == count ? right : middle, out);
    }
    fputc('\n', out);
}

void ui_table_row(FILE *out, const char *cells[], const int *widths, int count)
{
    int i;
    fputs("│", out);
    for (i = 0; i < count; ++i) {
        fputc(' ', out);
        ui_text_cell(out, cells[i] == NULL ? "" : cells[i], widths[i]);
        fputs("│", out);
    }
    fputc('\n', out);
}

int ui_browse_rows(const char *title, const char *subtitle, const char *heads[],
                   const int *widths, int cols, const char *cells[], int row_count)
{
    int page = 1;
    int pages;
    int i;
    int box_width = ui_table_width(widths, cols) - 2;
    if (box_width < 2) box_width = 2;
    if (row_count <= 0) {
        clrscr();
        ui_title_box(stdout, title, box_width);
        if (subtitle != NULL && subtitle[0] != '\0') printf("%s\n", subtitle);
        printf("无记录。\n");
        menu_pause();
        return 0;
    }
    pages = (row_count + PAGE_SIZE - 1) / PAGE_SIZE;
    for (;;) {
        int start = (page - 1) * PAGE_SIZE;
        int end = start + PAGE_SIZE;
        if (end > row_count) end = row_count;
        clrscr();
        ui_title_box(stdout, title, box_width);
        if (subtitle != NULL && subtitle[0] != '\0') printf("%s\n", subtitle);
        printf("第 %d / %d 页，共 %d 条记录\n", page, pages, row_count);
        ui_table_rule(stdout, "┌", "┬", "┐", widths, cols);
        ui_table_row(stdout, heads, widths, cols);
        ui_table_rule(stdout, "├", "┼", "┤", widths, cols);
        for (i = start; i < end; ++i)
            ui_table_row(stdout, cells + (size_t)i * (size_t)cols, widths, cols);
        ui_table_rule(stdout, "└", "┴", "┘", widths, cols);
        i = ask_page_nav();
        if (i == 0) return 0;
        if (i == 1) {
            if (page < pages) ++page;
            else printf("已是最后一页。\n");
        } else {
            if (page > 1) --page;
            else printf("已是第一页。\n");
        }
    }
}

int ask_page_nav(void)
{
    char *line = NULL;
    size_t capacity = 0;
    for (;;) {
        printf("操作：n-下一页  p-上一页  q-返回：");
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        if (line == NULL) return 0;
        if (line[0] == '\0'
            || (line[1] == '\0' && (line[0] == 'q' || line[0] == 'Q' || line[0] == '0'))) {
            free(line);
            return 0;
        }
        if (line[1] == '\0' && (line[0] == 'n' || line[0] == 'N')) {
            free(line);
            return 1;
        }
        if (line[1] == '\0' && (line[0] == 'p' || line[0] == 'P')) {
            free(line);
            return 2;
        }
        printf("请输入 n、p 或 q。\n");
    }
}

Input warn_exit(void)
{
    char line[16];
    printf("\n存在未保存的更改，是否放弃修改并退出？(y/N)：");
    fflush(stdout);
    if (fgets(line, sizeof line, stdin) == NULL) return (Input){1, 0, 0};
    if (line[0] == 'y' || line[0] == 'Y') return (Input){0, 0, 1};
    printf("取消退出；可用「月度档案 -> 保存本月」。\n");
    return (Input){0, 0, 0};
}

static int read_chunk(char *out, size_t size, int *overflow)
{
    size_t n;
    if (size == 0) return 0;
    *overflow = 0;
    if (size > (size_t)INT_MAX || fgets(out, (int)size, stdin) == NULL) return 0;
    n = strlen(out);
    if (n == 0 || out[n - 1] != '\n') {
        *overflow = 1;
    } else out[n - 1] = '\0';
    return 1;
}

int read_line(char **line, size_t *allocated)
{
    char chunk[128];
    char *buffer;
    size_t used = 0, capacity;
    int overflow;
    if (line == NULL || allocated == NULL) return 0;
    fflush(stdout);
    buffer = *line;
    capacity = *allocated;
    for (;;) {
        size_t n;
        if (!read_chunk(chunk, sizeof chunk, &overflow)) {
            if (used > 0) {
                *line = buffer;
                *allocated = capacity;
                return 1;
            }
            return 0;
        }
        n = strlen(chunk);
        if (n == 0 && used == 0) {
            if (buffer == NULL) {
                buffer = malloc(1);
                if (buffer == NULL) {
                    *line = NULL;
                    *allocated = 0;
                    return 0;
                }
                capacity = 1;
            }
            buffer[0] = '\0';
            *line = buffer;
            *allocated = capacity;
            return 1;
        }
        if (used + n + 1 > capacity) {
            size_t next;
            char *grown;
            next = capacity ? capacity * 2 : 128;
            while (next < used + n + 1) next *= 2;
            grown = realloc(buffer, next);
            if (grown == NULL) {
                printf("\n内存不足，无法读取该行。\n");
                if (buffer != NULL) free(buffer);
                *line = NULL;
                *allocated = 0;
                return 0;
            }
            buffer = grown;
            capacity = next;
        }
        if (n == 0) break;
        memcpy(buffer + used, chunk, n);
        used += n;
        buffer[used] = '\0';
        if (!overflow) break;
    }
    *line = buffer;
    *allocated = capacity;
    return 1;
}

int text_is_safe(const char *text, int required)
{
    const unsigned char *p = (const unsigned char *)text;
    int has_chars = 0;
    while (*p != '\0') {
        if (*p < 0x20 || *p == 0x7F) return 0;
        has_chars = 1;
        ++p;
    }
    return required ? has_chars : 1;
}

int ask_text(const char *prompt, char *out, size_t size, int required)
{
    char *line = NULL;
    size_t capacity = 0;
    int ok;
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        ok = read_line(&line, &capacity);
        if (!ok) { free(line); return 0; }
        if (line[0] == '\0' && !required) {
            out[0] = '\0';
            free(line);
            return 1;
        }
        if (line[0] != '\0' && strlen(line) < size && text_is_safe(line, 1)) {
            memcpy(out, line, strlen(line) + 1);
            free(line);
            return 1;
        }
        printf("输入无效，最多 %d 字节，且不能为空或包含控制字符。\n", (int)size - 1);
    }
}

int ask_yes_no(const char *prompt)
{
    char *line = NULL;
    size_t capacity = 0;
    for (;;) {
        printf("%s (y/N)：", prompt);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        if (line[0] == 'y' || line[0] == 'Y') {
            if (line[1] == '\0') { free(line); return 1; }
        } else if (line[0] == '\0' || (line[1] == '\0' && (line[0] == 'n' || line[0] == 'N'))) {
            free(line); return 0;
        } else printf("请输入 y 或 n。\n");
    }
}

int ask_choice(const char *prompt, int low, int high)
{
    char *line = NULL;
    size_t capacity = 0;
    char extra;
    long n;
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return -1; }
        if (sscanf(line, " %ld %c", &n, &extra) == 1 && n >= low && n <= high) { free(line); return (int)n; }
        printf("请输入 %d～%d。\n", low, high);
    }
}

#define UI_KEY_UP 1001
#define UI_KEY_DOWN 1002
#define UI_KEY_ENTER 1003
#define UI_KEY_BACKSPACE 1004
#define UI_KEY_ESC 1005

#ifdef _WIN32
static WORD ui_menu_saved_attr;
static int ui_menu_style_active = 0;
static COORD ui_menu_origin;
#else
static struct termios ui_menu_saved_termios;
static int ui_menu_raw_active = 0;
#endif

static int ui_stdin_is_tty(void)
{
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}

static int ui_raw_enter(void)
{
#ifndef _WIN32
    struct termios now;
    if (tcgetattr(STDIN_FILENO, &ui_menu_saved_termios) != 0) return 0;
    now = ui_menu_saved_termios;
    now.c_lflag &= (tcflag_t)~(ICANON | ECHO | ISIG);
    now.c_cc[VMIN] = 1;
    now.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &now) != 0) return 0;
    ui_menu_raw_active = 1;
#endif
    return 1;
}

static void ui_raw_leave(void)
{
#ifndef _WIN32
    if (ui_menu_raw_active) {
        tcsetattr(STDIN_FILENO, TCSANOW, &ui_menu_saved_termios);
        ui_menu_raw_active = 0;
    }
#endif
}

static int ui_read_key(void)
{
#ifdef _WIN32
    int c = _getch();
    if (c == 0 || c == 0xE0) {
        int ext = _getch();
        if (ext == 72) return UI_KEY_UP;
        if (ext == 80) return UI_KEY_DOWN;
        return 0;
    }
    if (c == 13 || c == 10) return UI_KEY_ENTER;
    if (c == 8 || c == 127) return UI_KEY_BACKSPACE;
    if (c == 27) return UI_KEY_ESC;
    if (c == 3 || c == 4) return -1;
    if (c >= '0' && c <= '9') return c;
    return 0;
#else
    unsigned char c;
    ssize_t n;
    n = read(STDIN_FILENO, &c, 1);
    if (n <= 0) return -1;
    if (c == '\r' || c == '\n') return UI_KEY_ENTER;
    if (c == 8 || c == 127) return UI_KEY_BACKSPACE;
    if (c == 3 || c == 4) return -1;
    if (c == 27) {
        fd_set set;
        struct timeval tv;
        unsigned char seq[2];
        FD_ZERO(&set);
        FD_SET(STDIN_FILENO, &set);
        tv.tv_sec = 0;
        tv.tv_usec = 50000;
        if (select(STDIN_FILENO + 1, &set, NULL, NULL, &tv) <= 0) return UI_KEY_ESC;
        if (read(STDIN_FILENO, &seq[0], 1) != 1) return UI_KEY_ESC;
        if (seq[0] != '[' && seq[0] != 'O') return UI_KEY_ESC;
        if (select(STDIN_FILENO + 1, &set, NULL, NULL, &tv) <= 0) return UI_KEY_ESC;
        if (read(STDIN_FILENO, &seq[1], 1) != 1) return UI_KEY_ESC;
        if (seq[1] == 'A') return UI_KEY_UP;
        if (seq[1] == 'B') return UI_KEY_DOWN;
        return 0;
    }
    if (c >= '0' && c <= '9') return (int)c;
    return 0;
#endif
}

static void ui_menu_style_on(void)
{
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(h, &info)) {
        ui_menu_saved_attr = info.wAttributes;
        SetConsoleTextAttribute(h, (WORD)(BACKGROUND_BLUE | FOREGROUND_RED
                                           | FOREGROUND_GREEN | FOREGROUND_INTENSITY));
        ui_menu_style_active = 1;
    }
#else
    fputs("\033[7m", stdout);
#endif
}

static void ui_menu_style_off(void)
{
#ifdef _WIN32
    if (ui_menu_style_active) {
        SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), ui_menu_saved_attr);
        ui_menu_style_active = 0;
    }
#else
    fputs("\033[0m", stdout);
#endif
}

static void ui_menu_draw_row(const char *text, int width, int selected)
{
    if (selected) {
        ui_menu_style_on();
        fputs("│ ", stdout);
        ui_text_cell(stdout, text, width - 2);
        fputs(" │", stdout);
        ui_menu_style_off();
        fputc('\n', stdout);
    } else {
        ui_box_row(stdout, text, width);
    }
}

static void ui_menu_remember_origin(void)
{
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info))
        ui_menu_origin = info.dwCursorPosition;
#endif
}

static void ui_menu_rewind(int lines)
{
#ifdef _WIN32
    (void)lines;
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), ui_menu_origin);
#else
    printf("\033[%dA\r", lines);
#endif
}

static void ui_menu_draw(const char *title, int width, const char *rows[],
                         int row_count, int selected, const char *prompt)
{
    int i;
    ui_box_header(stdout, title, width);
    for (i = 0; i < row_count; ++i)
        ui_menu_draw_row(rows[i], width, i == selected);
    ui_box_end(stdout, width);
    fputs(prompt, stdout);
    fflush(stdout);
}

static int ui_menu_find_value(const char *rows[], int row_count, long value)
{
    int i;
    for (i = 0; i < row_count; ++i) {
        int v;
        if (sscanf(rows[i], " %d", &v) == 1 && v == value) return i;
    }
    return -1;
}

int ui_menu_select(const char *title, int width, const char *rows[],
                   int row_count, const char *prompt)
{
    int selected = 0;
    int low = INT_MAX, high = INT_MIN;
    int i;
    if (rows == NULL || row_count <= 0) return -1;
    for (i = 0; i < row_count; ++i) {
        int v;
        if (sscanf(rows[i], " %d", &v) == 1) {
            if (v < low) low = v;
            if (v > high) high = v;
        }
    }
    if (low > high) return -1;
    selected = 0;
    if (!ui_stdin_is_tty() || !ui_raw_enter()) {
        ui_box_header(stdout, title, width);
        for (i = 0; i < row_count; ++i) ui_box_row(stdout, rows[i], width);
        ui_box_end(stdout, width);
        fflush(stdout);
        return ask_choice(prompt, low, high);
    }
    {
        char digits[16];
        size_t digit_count = 0;
        int result = -1;
        int done = 0;
        digits[0] = '\0';
        ui_menu_remember_origin();
        ui_menu_draw(title, width, rows, row_count, selected, prompt);
        while (!done) {
            int key = ui_read_key();
            if (key == -1) break;
            if (key == UI_KEY_UP) {
                selected = (selected + row_count - 1) % row_count;
                digit_count = 0;
                digits[0] = '\0';
                ui_menu_rewind(row_count + 4);
                ui_menu_draw(title, width, rows, row_count, selected, prompt);
            } else if (key == UI_KEY_DOWN) {
                selected = (selected + 1) % row_count;
                digit_count = 0;
                digits[0] = '\0';
                ui_menu_rewind(row_count + 4);
                ui_menu_draw(title, width, rows, row_count, selected, prompt);
            } else if (key >= '0' && key <= '9') {
                int found;
                if (digit_count + 1 < sizeof digits) {
                    digits[digit_count++] = (char)key;
                    digits[digit_count] = '\0';
                } else {
                    digit_count = 0;
                    digits[0] = '\0';
                }
                found = ui_menu_find_value(rows, row_count, strtol(digits, NULL, 10));
                if (found >= 0) {
                    selected = found;
                    ui_menu_rewind(row_count + 4);
                    ui_menu_draw(title, width, rows, row_count, selected, prompt);
                }
            } else if (key == UI_KEY_BACKSPACE) {
                int found;
                if (digit_count > 0) --digit_count;
                digits[digit_count] = '\0';
                found = digit_count > 0 ? ui_menu_find_value(rows, row_count, strtol(digits, NULL, 10))
                                        : selected;
                if (found >= 0) selected = found;
                ui_menu_rewind(row_count + 4);
                ui_menu_draw(title, width, rows, row_count, selected, prompt);
            } else if (key == UI_KEY_ESC) {
                if (digit_count > 0) {
                    digit_count = 0;
                    digits[0] = '\0';
                    ui_menu_rewind(row_count + 4);
                    ui_menu_draw(title, width, rows, row_count, selected, prompt);
                }
            } else if (key == UI_KEY_ENTER) {
                int found = -1;
                if (digit_count > 0)
                    found = ui_menu_find_value(rows, row_count, strtol(digits, NULL, 10));
                else
                    found = selected;
                if (found >= 0 && sscanf(rows[found], " %d", &result) == 1) {
                    done = 1;
                } else {
                    fputc('\a', stdout);
                    fflush(stdout);
                    digit_count = 0;
                    digits[0] = '\0';
                    ui_menu_rewind(row_count + 4);
                    ui_menu_draw(title, width, rows, row_count, selected, prompt);
                }
            }
        }
        ui_raw_leave();
        fputc('\n', stdout);
        fflush(stdout);
        return result;
    }
}

int ask_int(const char *prompt, long low, long high, long *out)
{
    char *line = NULL;
    size_t capacity = 0;
    char extra;
    long n;
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        if (sscanf(line, " %ld %c", &n, &extra) == 1 && n >= low && n <= high) {
            free(line);
            *out = n;
            return 1;
        }
        printf("请输入 %ld～%ld 的整数。\n", low, high);
    }
}

int ask_money(const char *prompt, double *out)
{
    char *line = NULL;
    size_t capacity = 0;
    char extra;
    double n;
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        if (sscanf(line, " %lf %c", &n, &extra) == 1 && isfinite(n) && n >= 0.0
            && n <= 100000000.0 && floor(n * 100.0 + 0.5) <= 10000000000.0) {
            free(line);
            *out = n;
            return 1;
        }
        printf("请输入 0～100000000 的金额。\n");
    }
}

int ask_emp_id(const char *prompt, long *out)
{
    size_t len;
    long id;
    char *line = NULL;
    size_t capacity = 0;
    char extra;
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        len = strlen(line);
        if (len == 1 && line[0] == '0') {
            free(line);
            *out = 0;
            return 1;
        }
        if (len == EMP_ID_LENGTH && line[0] != '0'
            && sscanf(line, " %ld %c", &id, &extra) == 1
            && id >= EMP_ID_MIN && id <= EMP_ID_MAX) {
            free(line);
            *out = id;
            return 1;
        }
        printf("编号必须是 %d 位数字（首位不能为 0），输入 0 返回。\n", EMP_ID_LENGTH);
    }
}

int ask_period(const char *prompt, int *out)
{
    char *line = NULL;
    size_t capacity = 0;
    char extra;
    int year, month;
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        if (sscanf(line, " %d %c", &year, &extra) == 1 && year == 0) {
            free(line);
            *out = 0;
            return 1;
        }
        if (sscanf(line, " %d %d %c", &year, &month, &extra) == 2
            && year >= 1900 && year <= 9999 && month >= 1 && month <= 12) {
            free(line);
            *out = year * 100 + month;
            return 1;
        }
        printf("请输入年份与月份，例如 2026 12。\n");
    }
}

void print_money(double amount)
{
    printf("%.2f", amount);
}

void print_money_column(double amount, size_t width)
{
    char out[80];
    int len;
    if (width > 70) width = 70;
    len = sprintf(out, "%.2f", amount);
    if (len > 0 && (size_t)len > width) {
        memcpy(out, out + len - width, width);
        out[width] = '\0';
        len = (int)width;
    }
    printf("%*s", (int)width, out);
}

void menu_pause(void)
{
    char *line = NULL;
    size_t capacity = 0;
    printf("按回车继续...");
    fflush(stdout);
    (void)read_line(&line, &capacity);
    free(line);
}

void clrscr(void)
{
#ifndef SALARY_TESTING
    if (
#ifdef _WIN32
        _isatty(_fileno(stdout))
#else
        isatty(STDOUT_FILENO)
#endif
    ) {
#ifdef _WIN32
        if (system("cls") != 0) printf("\033[H\033[2J");
#else
        printf("\033[H\033[2J");
        fflush(stdout);
#endif
    }
#endif
}

int YesOrNo(void)
{
    return ask_yes_no("确认");
}

static void trim_eol(char *s)
{
    size_t n = strlen(s);
    if (n > 0 && s[n - 1] == '\n') s[--n] = '\0';
    if (n > 0 && s[n - 1] == '\r') s[--n] = '\0';
}

static int decode_text_field(const char *src, char *out, size_t size)
{
    size_t i = 0, used = 0;
    while (src[i] != '\0') {
        unsigned char c = (unsigned char)src[i++];
        if (c == '\\') {
            char escaped = src[i];
            if (escaped == '\0') return -1;
            ++i;
            if (escaped == '\\') c = '\\';
            else if (escaped == '=') c = '=';
            else if (escaped == 'n') c = '\n';
            else if (escaped == 'r') c = '\r';
            else return -1;
        }
        if (used + 1 >= size) return -1;
        out[used++] = (char)c;
    }
    out[used] = '\0';
    return 0;
}

static int text_decode_escapes = 1;

void set_text_format(int escaped)
{
    text_decode_escapes = escaped != 0;
}

int write_escaped_field(FILE *out, const char *key, const char *value)
{
    const unsigned char *p = (const unsigned char *)value;
    if (fputs(key, out) == EOF) return -1;
    while (*p != '\0') {
        if (*p == '\\') { if (fputs("\\\\", out) == EOF) return -1; }
        else if (*p == '=') { if (fputs("\\=", out) == EOF) return -1; }
        else if (*p == '\n') { if (fputs("\\n", out) == EOF) return -1; }
        else if (*p == '\r') { if (fputs("\\r", out) == EOF) return -1; }
        else if (*p < 0x20 || *p == 0x7F) return -1;
        else if (fputc(*p, out) == EOF) return -1;
        ++p;
    }
    return fputc('\n', out) == EOF ? -1 : 0;
}

static int read_text_field(FILE *in, const char *key, char *out, size_t size)
{
    char line[512];
    size_t klen = strlen(key);
    if (fgets(line, sizeof line, in) == NULL) return -1;
    trim_eol(line);
    if (strncmp(line, key, klen) != 0) return -1;
    if (!text_decode_escapes) {
        if (strlen(line + klen) >= size) return -1;
        memcpy(out, line + klen, strlen(line + klen) + 1);
        return 0;
    }
    if (decode_text_field(line + klen, out, size) != 0) return -1;
    if (!text_is_safe(out, 0)) return -1;
    return 0;
}

static int read_long_field(FILE *in, const char *key, long *out)
{
    char buf[128];
    char *end;
    long value;
    if (read_text_field(in, key, buf, sizeof buf) != 0) return -1;
    if (buf[0] == '\0') return -1;
    value = strtol(buf, &end, 10);
    if (*end != '\0' || end == buf) return -1;
    *out = value;
    return 0;
}

static int read_double_field(FILE *in, const char *key, double *out)
{
    char buf[128];
    char *end;
    double value;
    if (read_text_field(in, key, buf, sizeof buf) != 0) return -1;
    if (buf[0] == '\0') return -1;
    value = strtod(buf, &end);
    if (*end != '\0' || end == buf || !isfinite(value)) return -1;
    *out = value;
    return 0;
}

int read_node(FILE *in, Node **out)
{
    Node node;
    long id, deleted;
    char header[128];
    *out = NULL;
    memset(&node, 0, sizeof node);
    if (fgets(header, sizeof header, in) == NULL) return -1;
    trim_eol(header);
    if (strncmp(header, "---", 3) != 0) return -1;
    if (read_long_field(in, "编号=", &id) != 0) return -1;
    node.emp_id = id;
    if (read_text_field(in, "姓名=", node.name, sizeof node.name) != 0) return -1;
    if (read_text_field(in, "部门=", node.dept, sizeof node.dept) != 0) return -1;
    if (read_text_field(in, "职务=", node.title, sizeof node.title) != 0) return -1;
    if (read_double_field(in, "基本工资=", &node.base_pay) != 0) return -1;
    if (read_double_field(in, "岗位津贴=", &node.post_allow) != 0) return -1;
    if (read_double_field(in, "其他补贴=", &node.other_allow) != 0) return -1;
    if (read_double_field(in, "奖金=", &node.bonus) != 0) return -1;
    if (read_double_field(in, "应发=", &node.gross) != 0) return -1;
    if (read_double_field(in, "个税=", &node.tax) != 0) return -1;
    if (read_double_field(in, "公积金=", &node.house_fund) != 0) return -1;
    if (read_double_field(in, "养老=", &node.pension) != 0) return -1;
    if (read_double_field(in, "医疗=", &node.medical) != 0) return -1;
    if (read_double_field(in, "失业=", &node.unemp) != 0) return -1;
    if (read_double_field(in, "扣除合计=", &node.total_deduct) != 0) return -1;
    if (read_double_field(in, "实发=", &node.net) != 0) return -1;
    if (read_long_field(in, "已删除=", &deleted) != 0 || (deleted != 0 && deleted != 1)) return -1;
    if (read_text_field(in, "备注=", node.remark, sizeof node.remark) != 0) return -1;
    if (!valid_active(&node)) return -1;
    *out = malloc(sizeof **out);
    if (*out == NULL) return -1;
    **out = node;
    (*out)->deleted = (int)deleted;
    return 0;
}

/* ==================== 统计汇总与排序菜单 ==================== */

Input statistics(void)
{
    clrscr();
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    if (get_count() == 0) { printf("\n无记录，无法统计。\n"); menu_pause(); return (Input){0, 0, 0}; }
    for (;;) {
        int choice, active = 0;
        int buckets[5] = {0, 0, 0, 0, 0};
        long total = get_count();
        Node *p;
        static const char *rows[] = {
            " 1. 部门统计", " 2. 应发分段", " 3. 扣除合计",
            " 4. 工资排序", " 0. 返回"
        };
        clrscr();
        if (total == 0) { printf("\n无记录，无法统计。\n"); menu_pause(); return (Input){0, 0, 0}; }
        printf("\n");
        choice = ui_menu_select("统计汇总", 44, rows, 5, "请选择统计类型：");
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 0, 0};
        if (choice == 4) {
            Input sorted = sort();
            if (sorted.end_of_input || sorted.signed_out) return sorted;
            if (sorted.input_error) continue;
            menu_pause();
            continue;
        }
        for (p = head; p != NULL; p = p->next) if (!p->deleted) ++active;
        if (active == 0) { printf("没有有效的工资记录。\n"); menu_pause(); continue; }
        if (choice == 1) {
            static const int widths[4] = { 12, 6, 12, 12 };
            static const char *heads[4] = { "部门", "人数", "平均应发", "平均实发" };
            int row_count = 0;
            char (*row_data)[4][32];
            const char **cells;
            row_data = malloc((size_t)active * sizeof *row_data);
            cells = malloc((size_t)active * 4 * sizeof *cells);
            if (row_data == NULL || cells == NULL) {
                printf("内存不足，无法生成部门统计。\n");
                free(row_data);
                free(cells);
                continue;
            }
            for (p = head; p != NULL; p = p->next) {
                Node *q;
                int n = 0, seen = 0, j;
                long long sum_gross_c = 0, sum_net_c = 0;
                if (p->deleted) continue;
                for (q = head; q != p; q = q->next) if (!q->deleted && strcmp(q->dept, p->dept) == 0) seen = 1;
                if (seen) continue;
                for (q = p; q != NULL; q = q->next) {
                    if (q->deleted || strcmp(q->dept, p->dept) != 0) continue;
                    ++n;
                    sum_gross_c += money_to_cents(q->gross);
                    sum_net_c += money_to_cents(q->net);
                }
                snprintf(row_data[row_count][0], sizeof row_data[row_count][0], "%s", p->dept);
                snprintf(row_data[row_count][1], sizeof row_data[row_count][1], "%d", n);
                snprintf(row_data[row_count][2], sizeof row_data[row_count][2], "%.2f",
                         money_from_cents((sum_gross_c + n / 2) / n));
                snprintf(row_data[row_count][3], sizeof row_data[row_count][3], "%.2f",
                         money_from_cents((sum_net_c + n / 2) / n));
                for (j = 0; j < 4; ++j) cells[row_count * 4 + j] = row_data[row_count][j];
                ++row_count;
            }
            printf("\n");
            ui_browse_rows("部门统计", NULL, heads, widths, 4, cells, row_count);
            free(cells);
            free(row_data);
        } else if (choice == 2) {
            static const int widths[3] = { 24, 8, 12 };
            static const char *heads[3] = { "区间", "人数", "占比" };
            static const char *label[5] = { ">=10000", "[8000,10000)", "[6000,8000)", "[4000,6000)", "[0,4000)" };
            int i;
            for (p = head; p != NULL; p = p->next) {
                if (p->deleted) continue;
                if (p->gross >= 10000.0) ++buckets[0];
                else if (p->gross >= 8000.0) ++buckets[1];
                else if (p->gross >= 6000.0) ++buckets[2];
                else if (p->gross >= 4000.0) ++buckets[3];
                else ++buckets[4];
            }
            clrscr();
            ui_title_box(stdout, "应发分段统计", ui_table_width(widths, 3) - 2);
            ui_table_rule(stdout, "┌", "┬", "┐", widths, 3);
            ui_table_row(stdout, heads, widths, 3);
            ui_table_rule(stdout, "├", "┼", "┤", widths, 3);
            for (i = 0; i < 5; ++i) {
                char buffers[3][32];
                const char *cells[3];
                snprintf(buffers[0], sizeof buffers[0], "%s", label[i]);
                snprintf(buffers[1], sizeof buffers[1], "%d", buckets[i]);
                snprintf(buffers[2], sizeof buffers[2], "%.2f%%", 100.0 * buckets[i] / active);
                cells[0] = buffers[0];
                cells[1] = buffers[1];
                cells[2] = buffers[2];
                ui_table_row(stdout, cells, widths, 3);
            }
            ui_table_rule(stdout, "└", "┴", "┘", widths, 3);
        } else {
            static const int widths[2] = { 18, 28 };
            static const char *heads[2] = { "项目", "合计（有效记录）" };
            static const char *label[7] = { "应发", "个税", "公积金", "养老", "医疗", "失业", "总扣除" };
            long long sum[7] = {0, 0, 0, 0, 0, 0, 0};
            int i;
            for (p = head; p != NULL; p = p->next) {
                if (p->deleted) continue;
                sum[0] += money_to_cents(p->gross); sum[1] += money_to_cents(p->tax);
                sum[2] += money_to_cents(p->house_fund); sum[3] += money_to_cents(p->pension);
                sum[4] += money_to_cents(p->medical); sum[5] += money_to_cents(p->unemp);
                sum[6] += money_to_cents(p->total_deduct);
            }
            clrscr();
            ui_title_box(stdout, "扣除合计统计", ui_table_width(widths, 2) - 2);
            ui_table_rule(stdout, "┌", "┬", "┐", widths, 2);
            ui_table_row(stdout, heads, widths, 2);
            ui_table_rule(stdout, "├", "┼", "┤", widths, 2);
            for (i = 0; i < 7; ++i) {
                char buffers[2][32];
                const char *cells[2];
                snprintf(buffers[0], sizeof buffers[0], "%s", label[i]);
                snprintf(buffers[1], sizeof buffers[1], "%.2f", money_from_cents(sum[i]));
                cells[0] = buffers[0];
                cells[1] = buffers[1];
                ui_table_row(stdout, cells, widths, 2);
            }
            ui_table_rule(stdout, "└", "┴", "┘", widths, 2);
        }
        if (choice != 1) menu_pause();
    }
}

/* ==================== 汇总报表与工资条输出 ==================== */

static void view_report(FILE *out, int summary)
{
    static const int widths[11] = { 6, 10, 8, 11, 10, 10, 10, 10, 11, 11, 11 };
    static const char *heads[11] = {
        "编号", "姓名", "部门", "应发", "公积金", "养老",
        "医疗", "失业", "个税", "扣除", "实发"
    };
    Node *p;
    int active = 0;
    long long gross = 0, deductions = 0, net = 0, tax = 0;
    for (p = head; p != NULL; p = p->next) {
        if (p->deleted) continue;
        ++active;
        gross += money_to_cents(p->gross);
        deductions += money_to_cents(p->total_deduct);
        net += money_to_cents(p->net);
        tax += money_to_cents(p->tax);
    }
    ui_title_box(out, summary ? "汇总报表" : "工资条",
                 summary ? ui_table_width(widths, 11) - 2 : 78);
    fprintf(out, "月份：%04d-%02d  有效人数：%d\n", cur_month / 100, cur_month % 100, active);
    if (active == 0) { fprintf(out, "没有有效的工资记录。\n"); return; }
    if (summary) {
        fprintf(out, "应发合计 %.2f  扣除合计 %.2f  实发合计 %.2f  个税合计 %.2f\n",
                money_from_cents(gross), money_from_cents(deductions),
                money_from_cents(net), money_from_cents(tax));
        ui_table_rule(out, "┌", "┬", "┐", widths, 11);
        ui_table_row(out, heads, widths, 11);
        ui_table_rule(out, "├", "┼", "┤", widths, 11);
        for (p = head; p != NULL; p = p->next) {
            char buffers[11][32];
            const char *cells[11];
            int j;
            if (p->deleted || !valid_active(p)) continue;
            snprintf(buffers[0], sizeof buffers[0], "%06ld", p->emp_id);
            snprintf(buffers[1], sizeof buffers[1], "%s", p->name);
            snprintf(buffers[2], sizeof buffers[2], "%s", p->dept);
            snprintf(buffers[3], sizeof buffers[3], "%.2f", p->gross);
            snprintf(buffers[4], sizeof buffers[4], "%.2f", p->house_fund);
            snprintf(buffers[5], sizeof buffers[5], "%.2f", p->pension);
            snprintf(buffers[6], sizeof buffers[6], "%.2f", p->medical);
            snprintf(buffers[7], sizeof buffers[7], "%.2f", p->unemp);
            snprintf(buffers[8], sizeof buffers[8], "%.2f", p->tax);
            snprintf(buffers[9], sizeof buffers[9], "%.2f", p->total_deduct);
            snprintf(buffers[10], sizeof buffers[10], "%.2f", p->net);
            for (j = 0; j < 11; ++j) cells[j] = buffers[j];
            ui_table_row(out, cells, widths, 11);
        }
        ui_table_rule(out, "└", "┴", "┘", widths, 11);
    } else {
        for (p = head; p != NULL; p = p->next) {
            char title[64];
            char line[256];
            if (p->deleted || !valid_active(p)) continue;
            snprintf(title, sizeof title, "工资条 %04d%02d #%06ld",
                     cur_month / 100, cur_month % 100, p->emp_id);
            ui_box_header(out, title, 78);
            snprintf(line, sizeof line, "编号 %06ld  姓名 %s  部门 %s  职务 %s",
                     p->emp_id, p->name, p->dept, p->title);
            ui_box_row(out, line, 78);
            snprintf(line, sizeof line, "基本工资 %.2f  岗位津贴 %.2f  其他补贴 %.2f  奖金 %.2f",
                     p->base_pay, p->post_allow, p->other_allow, p->bonus);
            ui_box_row(out, line, 78);
            snprintf(line, sizeof line, "应发 %.2f  公积金 %.2f  养老 %.2f  医疗 %.2f",
                     p->gross, p->house_fund, p->pension, p->medical);
            ui_box_row(out, line, 78);
            snprintf(line, sizeof line, "失业 %.2f  个税 %.2f  扣除合计 %.2f  实发 %.2f",
                     p->unemp, p->tax, p->total_deduct, p->net);
            ui_box_row(out, line, 78);
            snprintf(line, sizeof line, "备注 %s", p->remark[0] ? p->remark : "无");
            ui_box_row(out, line, 78);
            ui_box_end(out, 78);
            fputc('\n', out);
        }
    }
}

void print_report(void)
{
    static const int widths[11] = { 6, 10, 8, 11, 10, 10, 10, 10, 11, 11, 11 };
    static const char *heads[11] = {
        "编号", "姓名", "部门", "应发", "公积金", "养老",
        "医疗", "失业", "个税", "扣除", "实发"
    };
    Node *p;
    int active = 0, row_count = 0, j;
    long long gross = 0, deductions = 0, net = 0, tax = 0;
    char subtitle[256];
    char (*row_data)[11][32];
    const char **cells;
    clrscr();
    for (p = head; p != NULL; p = p->next) {
        if (p->deleted) continue;
        ++active;
        gross += money_to_cents(p->gross);
        deductions += money_to_cents(p->total_deduct);
        net += money_to_cents(p->net);
        tax += money_to_cents(p->tax);
    }
    if (active == 0) {
        printf("\n");
        ui_title_box(stdout, "汇总报表", ui_table_width(widths, 11) - 2);
        printf("月份：%04d-%02d  有效人数：0\n", cur_month / 100, cur_month % 100);
        printf("没有有效的工资记录。\n");
        menu_pause();
        return;
    }
    row_data = malloc((size_t)active * sizeof *row_data);
    cells = malloc((size_t)active * 11 * sizeof *cells);
    if (row_data == NULL || cells == NULL) {
        printf("内存不足，无法生成汇总报表。\n");
        free(row_data);
        free(cells);
        menu_pause();
        return;
    }
    for (p = head; p != NULL; p = p->next) {
        if (p->deleted || !valid_active(p)) continue;
        snprintf(row_data[row_count][0], sizeof row_data[row_count][0], "%06ld", p->emp_id);
        snprintf(row_data[row_count][1], sizeof row_data[row_count][1], "%s", p->name);
        snprintf(row_data[row_count][2], sizeof row_data[row_count][2], "%s", p->dept);
        snprintf(row_data[row_count][3], sizeof row_data[row_count][3], "%.2f", p->gross);
        snprintf(row_data[row_count][4], sizeof row_data[row_count][4], "%.2f", p->house_fund);
        snprintf(row_data[row_count][5], sizeof row_data[row_count][5], "%.2f", p->pension);
        snprintf(row_data[row_count][6], sizeof row_data[row_count][6], "%.2f", p->medical);
        snprintf(row_data[row_count][7], sizeof row_data[row_count][7], "%.2f", p->unemp);
        snprintf(row_data[row_count][8], sizeof row_data[row_count][8], "%.2f", p->tax);
        snprintf(row_data[row_count][9], sizeof row_data[row_count][9], "%.2f", p->total_deduct);
        snprintf(row_data[row_count][10], sizeof row_data[row_count][10], "%.2f", p->net);
        for (j = 0; j < 11; ++j) cells[row_count * 11 + j] = row_data[row_count][j];
        ++row_count;
    }
    snprintf(subtitle, sizeof subtitle,
             "月份：%04d-%02d  有效人数：%d\n应发合计 %.2f  扣除合计 %.2f  实发合计 %.2f  个税合计 %.2f",
             cur_month / 100, cur_month % 100, active,
             money_from_cents(gross), money_from_cents(deductions),
             money_from_cents(net), money_from_cents(tax));
    printf("\n");
    ui_browse_rows("汇总报表", subtitle, heads, widths, 11, cells, row_count);
    free(cells);
    free(row_data);
}

int print_reports(const char *filename, int summary)
{
    FILE *out;
    char temporary[FILENAME_MAX];
    int ok;
    if (cur_month <= 0) return 1;
    if (filename == NULL || filename[0] == '\0') return 1;
    if (snprintf(temporary, sizeof temporary, "%s.tmp", filename) >= (int)sizeof temporary) return 1;
    out = fopen(temporary, "w");
    if (out == NULL) return 1;
    view_report(out, summary);
    if (ferror(out)) {
        fclose(out);
        remove(temporary);
        return 1;
    }
    if (fclose(out) != 0) { remove(temporary); return 1; }
    ok = rename(temporary, filename) == 0;
#ifdef _WIN32
    if (!ok) {
        remove(filename);
        ok = rename(temporary, filename) == 0;
    }
#endif
    if (!ok) remove(temporary);
    return ok ? 0 : 1;
}
