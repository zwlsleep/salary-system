#include "salary.h"
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    {
        int picked = choose_compare_month(&other);
        if (picked == -2) return (Input){1, 0, 0};
        if (picked != 0) return (Input){0, 1, 0};
    }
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
    ui_browse_rows("跨月对比", info, NULL, heads, widths, 9, cells, row_count);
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
        if (!ask_text("打印文件名（空串取消，文件将被覆盖）：", file, sizeof file, 0, 0)) return (Input){1, 0, 0};
        if (file[0] == '\0') continue;
        if (print_reports(file, 0) == 0) printf("已写入 %s。\n", file);
        else printf("写入失败，请检查文件名与目录权限。\n");
        menu_pause();
    }
}


/* ==================== 统计汇总与排序菜单 ==================== */

Input statistics(void)
{
    clrscr();
    if (cur_month <= 0 && !ensure_history_month_open()) return (Input){0, 1, 0};
    if (get_count() == 0) { printf("\n无记录，无法统计。\n"); menu_pause(); return (Input){0, 0, 0}; }
    for (;;) {
        int choice, active = 0;
        int buckets[5] = {0, 0, 0, 0, 0};
        long total = get_count();
        Node *p;
        static const char *rows[] = {
            " 1. 部门统计", " 2. 员工统计", " 3. 应发分段",
            " 4. 扣除合计", " 5. 工资排序", " 0. 返回"
        };
        clrscr();
        if (total == 0) { printf("\n无记录，无法统计。\n"); menu_pause(); return (Input){0, 0, 0}; }
        printf("\n");
        choice = ui_menu_select("统计汇总", 44, rows, 6, "请选择统计类型：");
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 0, 0};
        if (choice == 5) {
            Input sorted = sort();
            if (sorted.end_of_input || sorted.signed_out) return sorted;
            if (sorted.input_error) continue;
            menu_pause();
            continue;
        }
        if (choice == 2) {
            print_page(head, 0);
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
            ui_browse_rows("部门统计", NULL, NULL, heads, widths, 4, cells, row_count);
            free(cells);
            free(row_data);
        } else if (choice == 3) {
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
            ui_table_title(stdout, "应发分段统计", widths, 3);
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
            ui_table_title(stdout, "扣除合计统计", widths, 2);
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
    char subtitle[128];
    char footer[256];
    for (p = head; p != NULL; p = p->next) {
        if (p->deleted) continue;
        ++active;
        gross += money_to_cents(p->gross);
        deductions += money_to_cents(p->total_deduct);
        net += money_to_cents(p->net);
        tax += money_to_cents(p->tax);
    }
    if (!summary) {
        ui_title_box(out, "工资条", 78);
        fprintf(out, "月份：%04d-%02d  有效人数：%d\n", cur_month / 100, cur_month % 100, active);
        if (active == 0) { fprintf(out, "没有有效的工资记录。\n"); return; }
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
        return;
    }
    {
        snprintf(subtitle, sizeof subtitle, "月份：%04d-%02d  有效人数：%d",
                 cur_month / 100, cur_month % 100, active);
        snprintf(footer, sizeof footer,
                 "应发合计 %.2f  扣除合计 %.2f  实发合计 %.2f  个税合计 %.2f",
                 money_from_cents(gross), money_from_cents(deductions),
                 money_from_cents(net), money_from_cents(tax));
        if (active == 0) {
            ui_title_box(out, "汇总报表", ui_table_width(widths, 11) - 2);
            fprintf(out, "%s\n没有有效的工资记录。\n", subtitle);
            return;
        }
        ui_table_title_sub(out, "汇总报表", subtitle, widths, 11);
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
        fprintf(out, "%s\n", footer);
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
    char subtitle[128];
    char footer[256];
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
    snprintf(subtitle, sizeof subtitle, "月份：%04d-%02d  有效人数：%d",
             cur_month / 100, cur_month % 100, active);
    snprintf(footer, sizeof footer,
             "应发合计 %.2f  扣除合计 %.2f  实发合计 %.2f  个税合计 %.2f",
             money_from_cents(gross), money_from_cents(deductions),
             money_from_cents(net), money_from_cents(tax));
    printf("\n");
    ui_browse_rows("汇总报表", subtitle, footer, heads, widths, 11, cells, row_count);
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
