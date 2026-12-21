/* 企业员工薪资管理系统 —— 单文件可运行版本（C11） */

#ifndef TASK1A_H
#define TASK1A_H

#include <stddef.h>

#define NAME_SIZE 20
#define DEPT_SIZE 20
#define TITLE_SIZE 20
#define REMARK_SIZE 64

#define PENSION_RATE 0.08
#define MEDICAL_RATE 0.02
#define UNEMP_RATE 0.005
#define HOUSE_FUND_RATE 0.12
#define TAX_THRESHOLD 5000.0

#define EMP_ID_LENGTH 6
#define EMP_ID_MIN 100000
#define EMP_ID_MAX 999999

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

#endif

#ifndef TASK1B_H
#define TASK1B_H

#include <stdio.h>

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
void set_list(void);
int exist(long id);
Node* remove_node(Node* p);
Input warn_exit(void);
int menu_pause(void);
void clrscr(void);
int YesOrNo(void);
void print_newline(void);
void print_money(double amount);
void print_money_column(double amount, size_t width);

void calc_salary(Node* p);
void calc_all(void);
double calc_tax(double taxable);

/* 各模块共用的输入、链表和档案接口。 */
int read_line(char **line, size_t *allocated);
int ask_yes_no(const char *prompt);
int ask_choice(const char *prompt, int low, int high);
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
int print_page(const Node *first, int show_deleted);
void print_report(void);
int print_reports(const char *filename, int summary);

#endif

#ifndef OAHELP_H
#define OAHELP_H


static size_t report_text_columns(const char *s)
{
    size_t pos = 0, used = 0;
    unsigned char c;
    while (s[pos] != '\0') {
        size_t len, columns;
        c = (unsigned char)s[pos];
        len = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4;
        columns = len <= 2 ? 1 : 2;
        used += columns;
        pos += len;
    }
    return used;
}

static void report_text_width(const char *s, size_t width, FILE *out)
{
    size_t used = report_text_columns(s);
    fputs(s, out);
    while (used++ < width) fputc(' ', out);
}

static void report_text_right(const char *s, size_t width, FILE *out)
{
    size_t used = report_text_columns(s);
    while (used++ < width) fputc(' ', out);
    fputs(s, out);
}

#endif


/* ==================== task1000.c ==================== */

#include <stdio.h>
#include <stdlib.h>

#if defined(_MSC_VER) && _MSC_VER >= 1900
#pragma execution_character_set("utf-8")
#endif

#if defined(_WIN32)
#include <windows.h>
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


/* ==================== task1001.c ==================== */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

void print_menu(void)
{
    printf("\n=== 企业员工薪资管理系统 ===");
    if (cur_month > 0) printf(" %04d%02d", cur_month / 100, cur_month % 100);
    print_newline();
    printf(" 1. 月度档案   2. 职工管理\n"
           " 3. 统计汇总   4. 帮助\n"
           " 0. 退出\n");
    fflush(stdout);
}

static Input employee_manage(void)
{
    for (;;) {
        int choice;
        Input result;
        printf("\n--- 职工管理 ---");
        if (cur_month > 0) printf("（当前 %04d%02d）", cur_month / 100, cur_month % 100);
        printf("\n 1. 录入职工\n 2. 显示列表\n 3. 查询记录\n"
               " 4. 修改记录\n 5. 删除记录\n 6. 打开或新建月份\n 0. 返回\n");
        choice = ask_choice("请选择：", 0, 6);
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 0, 0};
        if (choice == 6) {
            int st = choose_month();
            if (st == 1) return (Input){0, 0, 1};
            if (st < 0) continue;
            if (menu_pause()) return (Input){0, 1, 0};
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
        if (choice != 2 && choice != 3 && menu_pause()) return (Input){0, 1, 0};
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
    char *line = NULL;
    size_t allocated = 0;
    print_menu();
    for (;;) {
        int choice = -1;
        char extra;
        if (read_line(&line, &allocated) == 0) {
            if (line != NULL) free(line);
            return (Input){1, 0, 0};
        }
        if (line == NULL) return (Input){1, 0, 0};
        if (sscanf(line, " %d %c", &choice, &extra) != 1) {
            printf("\n请输入有效选项，或输入 0 退出。\n");
            continue;
        }
        free(line);
        return handle_choice(choice);
    }
}


/* ==================== task1010.c ==================== */
#include <math.h>

static double round_money(double amount)
{
    return floor(amount * 100.0 + 0.5) / 100.0;
}

void calc_salary(Node* p)
{
    if (p == NULL) return;
    p->gross = round_money(p->base_pay + p->post_allow + p->other_allow + p->bonus);
    p->house_fund = round_money(p->base_pay * HOUSE_FUND_RATE);
    p->pension = round_money(p->base_pay * PENSION_RATE);
    p->medical = round_money(p->base_pay * MEDICAL_RATE);
    p->unemp = round_money(p->base_pay * UNEMP_RATE);
    p->tax = calc_tax(p->gross - p->house_fund - p->pension - p->medical - p->unemp - TAX_THRESHOLD);
    p->total_deduct = round_money(p->tax + p->house_fund + p->pension + p->medical + p->unemp);
    p->net = round_money(p->gross - p->total_deduct);
}

void calc_all(void)
{
    Node *p;
    for (p = head; p != NULL; p = p->next) calc_salary(p);
}

double calc_tax(double taxable)
{
    double rate;
    double deduction;
    if (!(taxable > 0.0)) return 0.0;
    if (taxable < 3000.01) { rate = 0.03; deduction = 0.0; }
    else if (taxable < 12000.01) { rate = 0.10; deduction = 210.0; }
    else if (taxable < 25000.01) { rate = 0.20; deduction = 1410.0; }
    else if (taxable < 35000.01) { rate = 0.25; deduction = 2660.0; }
    else if (taxable < 55000.01) { rate = 0.30; deduction = 4410.0; }
    else if (taxable < 80000.01) { rate = 0.35; deduction = 7160.0; }
    else { rate = 0.45; deduction = 15160.0; }
    return round_money(taxable * rate - deduction);
}


/* ==================== task1030.c ==================== */
#include <stdlib.h>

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


/* ==================== task1031.c ==================== */
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <stdlib.h>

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
    if (strcmp(line, "SALARY_TEXT_1") != 0 || fgets(line, sizeof line, input) == NULL) {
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


/* ==================== task1032.c ==================== */
#include <stdio.h>
#include <string.h>

/* 以 UTF-8 文本格式保存，文件可直接用记事本/编辑器查看。
   返回 0 成功，非 0 失败。 */
int save_month(const char* file, Node* head)
{
    static const char magic[] = "SALARY_TEXT_1";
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
        if (fprintf(output,
                    "--- 记录 %d ---\n"
                    "编号=%06ld\n"
                    "姓名=%s\n"
                    "部门=%s\n"
                    "职务=%s\n"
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
                    "已删除=%d\n"
                    "备注=%s\n",
                    index, p->emp_id, p->name, p->dept, p->title,
                    p->base_pay, p->post_allow, p->other_allow, p->bonus,
                    p->gross, p->tax, p->house_fund, p->pension, p->medical, p->unemp,
                    p->total_deduct, p->net, p->deleted ? 1 : 0, p->remark) < 0) goto fail;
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


/* ==================== task1034.c ==================== */
#include <string.h>
#include <math.h>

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
    long total = 0;
    Node *p;
    for (p = head; p != NULL; p = p->next) ++total;
    return total;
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
        if (n == 0 || n >= NAME_SIZE) return 0;
    }
    if (!memchr(p->remark, '\0', REMARK_SIZE)
        || !isfinite(p->post_allow) || p->post_allow < 0.0
        || !isfinite(p->other_allow) || p->other_allow < 0.0
        || !isfinite(p->bonus) || p->bonus < 0.0
        || p->gross > 100000000.0 || p->net > 100000000.0) return 0;
    return 1;
}


/* ==================== task1100.c ==================== */
#include <stdio.h>
#include <string.h>

static void print_text_column(const char *text, size_t width)
{
    report_text_width(text, width, stdout);
}

void print_record(const Node *p, int index)
{
    if (p == NULL) return;
    printf("%4d  %06ld  ", index, p->emp_id);
    print_text_column(p->name, 10);
    print_text_column(p->dept, 10);
    print_text_column(p->title, 10);
    putchar(' ');
    print_money_column(p->gross, 13);
    print_money_column(p->house_fund, 13);
    print_money_column(p->pension, 13);
    print_money_column(p->medical, 13);
    print_money_column(p->unemp, 13);
    print_money_column(p->net, 13);
    printf(" %s\n", p->deleted ? "已删" : "有效");
}

void print_record_head(void)
{
    report_text_right("序号", 4, stdout);
    printf("  ");
    report_text_right("编号", 6, stdout);
    printf("  ");
    print_text_column("姓名", 10);
    print_text_column("部门", 10);
    print_text_column("职务", 10);
    putchar(' ');
    report_text_right("应发", 13, stdout);
    report_text_right("公积金", 13, stdout);
    report_text_right("养老", 13, stdout);
    report_text_right("医疗", 13, stdout);
    report_text_right("失业", 13, stdout);
    report_text_right("实发", 13, stdout);
    putchar(' ');
    print_text_column("状态", 4);
    putchar('\n');
}

int print_page(const Node *first, int show_deleted)
{
    const Node *p = first;
    int index = 0;
    int all = 0;
    if (first == NULL) { printf("无记录。\n"); return 0; }
    while (p != NULL) {
        int count_rows = 0;
        print_record_head();
        while (p != NULL && count_rows < 10) {
            if (!p->deleted || show_deleted) { print_record(p, ++index); ++count_rows; }
            p = p->next;
        }
        if (count_rows == 0 && p == NULL) { if (all++ == 0) printf("无记录。\n"); break; }
        if (p == NULL || all) break;
        if (menu_pause()) return 1;
    }
    return 0;
}

Input display(void)
{
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    for (;;) {
        int choice = ask_choice("1 有效记录  2 含已删除  0 返回：", 0, 2);
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 1, 0};
        if (print_page(head, choice == 2)) return (Input){0, 1, 0};
        if (menu_pause()) return (Input){0, 1, 0};
    }
}


/* ==================== task1200.c ==================== */
#include <stdio.h>
#include <stdlib.h>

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
    count = get_count();
    dirty = was_dirty;
    return 0;
}

Input add_record(void)
{
    long id;
    Node *p;
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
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
    print_record(p, 1);
    if (ask_yes_no("确认添加")) {
        if (commit_new(p)) return (Input){0, 0, 0};
    } else printf("已取消。\n");
    free(p);
    return (Input){0, 0, 0};
}


/* ==================== task1300.c ==================== */
#include <stdio.h>
#include <stdlib.h>

Input del_record(void)
{
    long id;
    Node *p;
    int action;
    int was_dirty;
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    if (!ask_emp_id("职工编号（0 返回）：", &id)) return (Input){1, 0, 0};
    if (id == 0) return (Input){0, 1, 0};
    p = find_by_id(head, id);
    if (p == NULL) { printf("未找到该编号。\n"); return (Input){0, 0, 0}; }
    print_record(p, 1);
    if (p->deleted) {
        printf("1 恢复  2 永久删除  0 返回。\n");
        action = ask_choice("请选择：", 0, 2);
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
            count = get_count();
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
                count = get_count();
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


/* ==================== task1310.c ==================== */
#include <stdlib.h>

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
    count = get_count();
    free(victim);
    return count == 0 ? NULL : (head != NULL ? head : tail);
}


/* ==================== task1400.c ==================== */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <ctype.h>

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
        int total = 0, printed = 0;
        printf("1 编号  2 实发区间  3 应发区间  4 姓名  5 部门  6 职务  7 备注  0 返回\n");
        chosen = ask_choice("查询方式（默认有效记录）：", 0, 7);
        if (chosen < 0) return (Input){1, 0, 0};
        if (chosen == 0) return (Input){0, 1, 0};
        if (head == NULL) {
            printf("无记录。\n");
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
                printf("最低金额无效。\n"); continue;
            }
            if (use_high && !parse_amount(bounds[1], &high)) {
                printf("最高金额无效。\n"); continue;
            }
            if (use_low && use_high && low > high) {
                printf("最低金额不能高于最高金额。\n"); continue;
            }
        }
        for (p = head; p != NULL; p = p->next) {
            if (chosen == 1 ? (p->emp_id == wanted_id && !p->deleted)
                : matches(p, field, query, low, high)) ++total;
        }
        if (total == 0) {
            printf("无符合条件的记录。\n");
            if (menu_pause()) return (Input){0, 1, 0};
            continue;
        }
        printf("共找到 %d 条。\n", total);
        for (p = head; p != NULL && printed < total; p = p->next) {
            if (!(chosen == 1 ? (p->emp_id == wanted_id && !p->deleted)
                : matches(p, field, query, low, high))) continue;
            if (printed > 0 && printed % 10 == 0 && !ask_yes_no("继续显示下一批")) break;
            if (printed % 10 == 0) print_record_head();
            print_record(p, printed + 1);
            ++printed;
        }
        if (menu_pause()) return (Input){0, 1, 0};
    }
}

Input find(void)
{
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    return query_records();
}


/* ==================== task1500.c ==================== */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

static int edit_text(const char *prompt, char *value, size_t size)
{
    char *line = NULL;
    size_t capacity = 0;
    for (;;) {
        printf("%s（当前 %s，回车不变）：", prompt, value);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        if (line[0] == '\0') { free(line); return 1; }
        if (strlen(line) < size) {
            memcpy(value, line, strlen(line) + 1);
            free(line);
            return 1;
        }
        printf("输入无效，最多 %d 字节。\n", (int)size - 1);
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
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    if (!ask_emp_id("六位职工编号（0 返回）：", &id)) return (Input){1, 0, 0};
    if (id == 0) return (Input){0, 1, 0};
    p = find_effective(head, id);
    if (p == NULL) { printf("未找到该编号的有效记录。\n"); return (Input){0, 0, 0}; }
    print_record(p, 1);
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
    print_record(&copy, 1);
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


/* ==================== task1600.c ==================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    count = get_count();
    free(items);
}

Input sort(void)
{
    int field, direction, was_dirty;
    if (get_count() == 0) { printf("\n无记录，无可排序的职工。\n"); return (Input){0, 0, 0}; }
    printf("排序键：1 编号  2 姓名  3 部门  4 应发工资  5 实发工资  0 返回\n");
    field = ask_choice("请选择排序键：", 0, 5);
    if (field < 0) return (Input){1, 0, 0};
    if (field == 0) return (Input){0, 1, 0};
    printf("方向：1 升序  2 降序\n");
    direction = ask_choice("请选择方向：", 1, 2);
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


/* ==================== task1700.c ==================== */
#include <stdio.h>

Input help(void)
{
    printf("\n=== 使用说明 ===\n"
           "1. 先打开或新建月份；档案名 sal_YYYYMM.dat。未保存的修改在切换或退出时会提示是否放弃。\n"
           "2. 输入使用回车确认，填姓名/部门/职务、原始工资及备注，金额非负；编号为六位数字。\n"
           "3. 列表默认隐藏逻辑删除，可切换显示；查询支持编号、文本及应发/实发区间。\n"
           "4. 修改确认后重算并写盘；删除区分可恢复标记和永久摘除；排序会改变并保存显示顺序。\n"
           "5. 统计只含有效记录。养老8%%、医疗2%%、失业0.5%%、公积金12%%均按基本工资取两位小数；\n"
           "   个税以当月应发扣除五险一金及5000起征点按月累进计算；不处理历史个税汇缴。\n"
           "6. 新建时保存空文件，旧档案金额不自动改用新规则。历史记录对比不计单向新增人数。\n"
           "7. 编译：在本目录执行 make，运行 ./salary；其他支持 C11 及浮点库的来源链接。\n"
           "   保留现有项目的 VS2010 兼容目标时，还需为该编译器提供独立的兼容入口实现。\n"
           "8. 工资条文件是 UTF-8 纯文本，使用指定文件名覆盖输出；文本退格不用于菜单输入。\n"
           "测试：可在测试程序的 main 中重定向 stdin/stdout 或为清单设置 SALARY_TESTING。\n");
    if (menu_pause()) return (Input){0, 1, 0};
    return (Input){0, 0, 0};
}


/* ==================== task1800-compat.c ==================== */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static void compare_money_cell(int present, double value)
{
    if (present) printf("%13.2f", value);
    else printf("%13s", "--");
}

/* 返回 0 已比较，-1 输入错误，1 无可比较记录或文件错误。 */
Input month_compare(void)
{
    int other;
    char file[64];
    Node *a, *b, *other_head = NULL, *other_tail = NULL;
    Node *scan, *early, *late;
    int i, rc;
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    if (!ask_period("对比历史年月（YYYY MM，不存在则新建，0 取消）：", &other)) return (Input){1, 0, 0};
    if (other == 0) return (Input){0, 1, 0};
    if (other == cur_month || !month_filename(other, file, sizeof file)) {
        printf("请选择另一个有效月份。\n"); return (Input){0, 0, 0};
    }
    if (!month_exists(other)) {
        if (save_month(file, NULL) != 0) {
            printf("无法新建对比月份（%s）。\n", file);
            return (Input){0, 0, 0};
        }
        other_head = NULL;
        other_tail = NULL;
    } else {
        rc = load_month(file, &other_head, &other_tail);
        if (rc != 0) {
            printf("对比档案无法读取或格式无效（%s）。\n", file);
            return (Input){0, 0, 0};
        }
    }
    printf("本月 %04d%02d 对比历史 %04d%02d，差=本月-历史；%s先显示的月份。\n", cur_month / 100, cur_month % 100,
           other / 100, other % 100, cur_month < other ? "历史" : "本月");
    {
        report_text_width("编号", 6, stdout);
        printf("  ");
        report_text_width("姓名", 10, stdout);
        putchar(' ');
        report_text_right("应发(早)", 13, stdout);
        report_text_right("应发(晚)", 13, stdout);
        report_text_right("应发差", 13, stdout);
        report_text_right("实发(早)", 13, stdout);
        report_text_right("实发(晚)", 13, stdout);
        report_text_right("实发差", 13, stdout);
        putchar('\n');
    }
    for (i = 0; i < 2; ++i) {
        scan = i == 0 ? head : other_head;
        for (a = scan; a != NULL; a = a->next) {
            if (a->deleted) continue;
            b = find_effective(i == 0 ? other_head : head, a->emp_id);
            if (b == NULL) {
                int m = i == 0 ? cur_month : other;
                int is_early = i == 0 ? cur_month < other : other < cur_month;
                printf("%06ld  ", a->emp_id);
                report_text_width(a->name, 10, stdout);
                compare_money_cell(is_early, a->gross);
                compare_money_cell(!is_early, a->gross);
                compare_money_cell(0, 0.0);
                compare_money_cell(is_early, a->net);
                compare_money_cell(!is_early, a->net);
                compare_money_cell(0, 0.0);
                printf("  仅出现在 %04d%02d\n", m / 100, m % 100);
                continue;
            }
            if (i == 1) continue;
            early = cur_month < other ? a : b;
            late = cur_month < other ? b : a;
            printf("%06ld  ", a->emp_id);
            report_text_width(a->name, 10, stdout);
            putchar(' ');
            printf("%13.2f%13.2f%13.2f%13.2f%13.2f%13.2f\n",
                   early->gross, late->gross, late->gross - early->gross,
                   early->net, late->net, late->net - early->net);
        }
    }
    free_list(other_head);
    return (Input){0, 0, 0};
}

Input report_print(void)
{
    char file[64];
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    for (;;) {
        int choice;
        printf("1 汇总报表（当前屏显示）  2 工资条写文件  0 返回\n");
        choice = ask_choice("请选择：", 0, 2);
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 0, 0};
        if (choice == 1) {
            print_report();
            if (menu_pause()) return (Input){0, 0, 0};
            continue;
        }
        if (!ask_text("打印文件名（空串取消，文件将被覆盖）：", file, sizeof file, 0)) return (Input){1, 0, 0};
        if (file[0] == '\0') continue;
        if (print_reports(file, 0) == 0) printf("已写入 %s。\n", file);
        else printf("写入失败，请检查文件名与目录权限。\n");
        if (menu_pause()) return (Input){0, 0, 0};
    }
}


/* ==================== task1800.c ==================== */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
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
    int result;
    if (!month_filename(month, file, sizeof file)) return 1;
    result = load_month(file, &first, &last);
    if (result != 0) {
        if (result == -2) printf("档案 %s 不存在或不可读。\n", file);
        else if (result == -3) printf("档案 %s 已损坏，未切换月份。\n", file);
        else printf("无法加载档案（文件或内存错误）。\n");
        return result == -2 ? 2 : 1;
    }
    free_list(head);
    head = first;
    tail = last;
    cur_month = month;
    count = get_count();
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
    n = collect_months(months, 120);
    if (n <= 0) return -1;
    printf("\n检测到已有档案月份：\n");
    for (i = 0; i < n; ++i)
        printf(" %2d. %04d 年 %02d 月\n", i + 1, months[i] / 100, months[i] % 100);
    if (cur_month > 0) printf("  0. 保留当前月份\n");
    else printf("  0. 不读取\n");
    printf(" %2d. 读取其他年月（若不存在则新建月份）\n", n + 1);
    choice = ask_choice("请选择要读取的月份：", 0, n + 1);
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
    int months[120];
    int n = collect_months(months, 120);
    int i;
    if (n <= 0) { printf("\n暂无任何月份档案。\n"); return; }
    printf("\n所有月份数据：\n");
    report_text_width("月份", 10, stdout);
    report_text_right("有效人数", 10, stdout);
    report_text_right("已删记录", 10, stdout);
    report_text_right("应发合计", 14, stdout);
    report_text_right("扣除合计", 14, stdout);
    report_text_right("实发合计", 14, stdout);
    putchar('\n');
    for (i = 0; i < n; ++i) {
        char file[64];
        char col[6][32];
        Node *mhead = NULL, *mtail = NULL, *p;
        long active = 0, deleted = 0;
        double gross = 0.0, deduct = 0.0, net = 0.0;
        snprintf(col[0], sizeof col[0], "%04d-%02d", months[i] / 100, months[i] % 100);
        report_text_width(col[0], 10, stdout);
        if (!month_filename(months[i], file, sizeof file)
            || load_month(file, &mhead, &mtail) != 0) {
            printf("读取失败\n");
            free_list(mhead);
            continue;
        }
        for (p = mhead; p != NULL; p = p->next) {
            if (p->deleted) { ++deleted; continue; }
            ++active;
            gross += p->gross;
            deduct += p->total_deduct;
            net += p->net;
        }
        snprintf(col[1], sizeof col[1], "%ld", active);
        snprintf(col[2], sizeof col[2], "%ld", deleted);
        snprintf(col[3], sizeof col[3], "%.2f", gross);
        snprintf(col[4], sizeof col[4], "%.2f", deduct);
        snprintf(col[5], sizeof col[5], "%.2f", net);
        report_text_right(col[1], 10, stdout);
        report_text_right(col[2], 10, stdout);
        report_text_right(col[3], 14, stdout);
        report_text_right(col[4], 14, stdout);
        report_text_right(col[5], 14, stdout);
        putchar('\n');
        free_list(mhead);
    }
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
    int pick = read_history_month();
    if (pick == -2) return (Input){1, 0, 0};
    if (pick == 1) return (Input){0, 0, 1};
    for (;;) {
        int choice;
        Input result;
        printf("\n--- 月度档案 ---");
        if (cur_month > 0) printf("（当前 %04d%02d）", cur_month / 100, cur_month % 100);
        printf("\n 1. 列出所有月份数据\n"
               " 2. 跨月对比   3. 汇总报表 / 工资条   4. 保存本月\n"
               " 0. 返回\n");
        choice = ask_choice("请选择：", 0, 4);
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
        if (choice != 3 && menu_pause()) return (Input){0, 1, 0};
    }
}

/* ==================== task1900.c ==================== */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>

#ifndef SALARY_TESTING
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
#endif

void print_newline(void)
{
    printf("\n");
}

Input warn_exit(void)
{
    char line[16];
    printf("\n存在未保存的更改，是否放弃修改并退出？(y/N)：");
    fflush(stdout);
    if (fgets(line, sizeof line, stdin) == NULL) return (Input){1, 0, 0};
    if (line[0] == 'y' || line[0] == 'Y') return (Input){0, 0, 1};
    printf("取消退出；可用“月度档案 → 保存本月”。\n");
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
        if (line[0] != '\0' && strlen(line) < size) {
            memcpy(out, line, strlen(line) + 1);
            free(line);
            return 1;
        }
        printf("输入无效，最多 %d 字节，且不能为空。\n", (int)size - 1);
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

int menu_pause(void)
{
    char *line = NULL;
    size_t capacity = 0;
    int back = 0;
    printf("按回车继续（输入 0 返回）...");
    fflush(stdout);
    if (read_line(&line, &capacity) && line != NULL
        && line[0] == '0' && line[1] == '\0') back = 1;
    free(line);
    return back;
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
    ) printf("\033[H\033[2J");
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

static int read_text_field(FILE *in, const char *key, char *out, size_t size)
{
    char line[512];
    size_t klen = strlen(key);
    if (fgets(line, sizeof line, in) == NULL) return -1;
    trim_eol(line);
    if (strncmp(line, key, klen) != 0) return -1;
    if (strlen(line + klen) >= size) return -1;
    memcpy(out, line + klen, strlen(line + klen) + 1);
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


/* ==================== task2100.c ==================== */
#include <stdio.h>
#include <string.h>

Input statistics(void)
{
    if (cur_month <= 0 && !ensure_month_open()) return (Input){0, 1, 0};
    if (get_count() == 0) { printf("\n无记录，无法统计。\n"); if (menu_pause()) return (Input){0, 1, 0}; return (Input){0, 0, 0}; }
    for (;;) {
        int choice, active = 0;
        int buckets[5] = {0, 0, 0, 0, 0};
        long total = get_count();
        Node *p;
        if (total == 0) { printf("\n无记录，无法统计。\n"); if (menu_pause()) return (Input){0, 1, 0}; return (Input){0, 0, 0}; }
        printf("1 部门统计  2 应发分段  3 扣除合计  4 工资排序  0 返回\n");
        choice = ask_choice("请选择统计类型：", 0, 4);
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 0, 0};
        if (choice == 4) {
            Input sorted = sort();
            if (sorted.end_of_input || sorted.signed_out) return sorted;
            if (sorted.input_error) continue;
            if (menu_pause()) return (Input){0, 1, 0};
            continue;
        }
        for (p = head; p != NULL; p = p->next) if (!p->deleted) ++active;
        if (active == 0) { printf("没有有效的工资记录。\n"); if (menu_pause()) return (Input){0, 1, 0}; continue; }
        if (choice == 1) {
            report_text_width("部门", 14, stdout);
            report_text_right("人数", 8, stdout);
            report_text_right("平均应发", 14, stdout);
            report_text_right("平均实发", 14, stdout);
            putchar('\n');
            for (p = head; p != NULL; p = p->next) {
                Node *q;
                int n = 0, seen = 0;
                double sum_gross = 0.0, sum_net = 0.0;
                if (p->deleted) continue;
                for (q = head; q != p; q = q->next) if (!q->deleted && strcmp(q->dept, p->dept) == 0) seen = 1;
                if (seen) continue;
                for (q = p; q != NULL; q = q->next) {
                    if (q->deleted || strcmp(q->dept, p->dept) != 0) continue;
                    ++n;
                    sum_gross += q->gross;
                    sum_net += q->net;
                }
                report_text_width(p->dept, 14, stdout);
                printf("%8d%14.2f%14.2f\n", n, sum_gross / n, sum_net / n);
            }
        } else if (choice == 2) {
            for (p = head; p != NULL; p = p->next) {
                if (p->deleted) continue;
                if (p->gross >= 10000.0) ++buckets[0];
                else if (p->gross >= 8000.0) ++buckets[1];
                else if (p->gross >= 6000.0) ++buckets[2];
                else if (p->gross >= 4000.0) ++buckets[3];
                else ++buckets[4];
            }
            {
                static const char *label[5] = { ">=10000", "[8000,10000)", "[6000,8000)", "[4000,6000)", "[0,4000)" };
                int i;
                report_text_width("区间", 24, stdout);
                report_text_right("人数", 8, stdout);
                report_text_right("占比", 12, stdout);
                putchar('\n');
                for (i = 0; i < 5; ++i) {
                    char pct[32];
                    printf("%-24s%8d", label[i], buckets[i]);
                    snprintf(pct, sizeof pct, "%.2f%%", 100.0 * buckets[i] / active);
                    report_text_right(pct, 12, stdout);
                    putchar('\n');
                }
            }
        } else {
            {
                double sum[7] = {0, 0, 0, 0, 0, 0, 0};
                static const char *label[7] = { "应发", "个税", "公积金", "养老", "医疗", "失业", "总扣除" };
                int i;
                for (p = head; p != NULL; p = p->next) {
                    if (p->deleted) continue;
                    sum[0] += p->gross; sum[1] += p->tax; sum[2] += p->house_fund; sum[3] += p->pension;
                    sum[4] += p->medical; sum[5] += p->unemp; sum[6] += p->total_deduct;
                }
                report_text_width("项目", 12, stdout);
                report_text_right("合计（有效记录）", 18, stdout);
                putchar('\n');
                for (i = 0; i < 7; ++i) {
                    report_text_width(label[i], 12, stdout);
                    printf("%18.2f\n", sum[i]);
                }
            }
        }
        if (menu_pause()) return (Input){0, 1, 0};
    }
}


/* ==================== task2200.c ==================== */
#include <stdio.h>
#include <string.h>

static void view_report(FILE *out, int summary)
{
    Node *p;
    int active = 0;
    double gross = 0, deductions = 0, net = 0, tax = 0;
    for (p = head; p != NULL; p = p->next) {
        if (p->deleted) continue;
        ++active;
        gross += p->gross;
        deductions += p->total_deduct;
        net += p->net;
        tax += p->tax;
    }
    fprintf(out, "月份：%04d-%02d  有效人数：%d\n", cur_month / 100, cur_month % 100, active);
    if (active == 0) { fprintf(out, "没有有效的工资记录。\n"); return; }
    if (summary) {
        fprintf(out, "应发合计 %.2f  扣除合计 %.2f  实发合计 %.2f  个税合计 %.2f\n", gross, deductions, net, tax);
        report_text_width("编号", 6, out);
        fputs("  ", out);
        report_text_width("姓名", 10, out);
        report_text_width("部门", 10, out);
        report_text_right("应发", 12, out);
        report_text_right("公积金", 12, out);
        report_text_right("养老", 12, out);
        report_text_right("医疗", 12, out);
        report_text_right("失业", 12, out);
        report_text_right("个税", 12, out);
        report_text_right("扣除", 12, out);
        report_text_right("实发", 12, out);
        fputc('\n', out);
        for (p = head; p != NULL; p = p->next) {
            if (p->deleted || !valid_active(p)) continue;
            fprintf(out, "%06ld  ", p->emp_id);
            report_text_width(p->name, 10, out);
            report_text_width(p->dept, 10, out);
            fprintf(out, "%12.2f%12.2f%12.2f%12.2f%12.2f%12.2f%12.2f%12.2f\n",
                    p->gross, p->house_fund, p->pension, p->medical, p->unemp,
                    p->tax, p->total_deduct, p->net);
        }
    } else {
        for (p = head; p != NULL; p = p->next) {
            if (p->deleted || !valid_active(p)) continue;
            fprintf(out, "\n------ 工资条 %04d%02d ------\n编号 %06ld  姓名 %s  部门 %s  职务 %s\n"
                    "基本 %.2f，岗位津贴 %.2f，其他补贴 %.2f，奖金 %.2f，应发 %.2f\n"
                    "公积金 %.2f，养老 %.2f，医疗 %.2f，失业 %.2f，个税 %.2f，扣除合计 %.2f，实发 %.2f\n备注 %s\n",
                    cur_month / 100, cur_month % 100, p->emp_id, p->name, p->dept, p->title,
                    p->base_pay, p->post_allow, p->other_allow, p->bonus, p->gross,
                    p->house_fund, p->pension, p->medical, p->unemp, p->tax, p->total_deduct, p->net,
                    p->remark[0] ? p->remark : "无");
        }
    }
}

void print_report(void)
{
    view_report(stdout, 1);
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
