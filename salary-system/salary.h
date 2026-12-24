#ifndef SALARY_H
#define SALARY_H

#include <stddef.h>
#include <stdio.h>

#if defined(_MSC_VER) && _MSC_VER >= 1900
#pragma execution_character_set("utf-8")
#endif

#define NAME_SIZE 20
#define DEPT_SIZE 20
#define TITLE_SIZE 20
#define REMARK_SIZE 64
#define NAME_MAX_COLS 10
#define DEPT_MAX_COLS 8
#define TITLE_MAX_COLS 8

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

/* 主菜单与业务入口 */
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

/* 工资、个税与五险一金 */
void calc_salary(Node* p);
void calc_all(void);
double calc_tax(double taxable);
long long money_to_cents(double amount);
double money_from_cents(long long cents);

/* 全局链表、记录校验与档案读写 */
int load_month(const char* file, Node** out_head, Node** out_tail);
int save_month(const char* file, Node* head);
Node* find_by_id(Node* head, long id);
long get_count(void);
void set_text_format(int escaped);
int write_escaped_field(FILE *out, const char *key, const char *value);
void set_list(void);
int exist(long id);
Node* remove_node(Node* p);
void free_list(Node *first);
void rebuild_links(Node *first);
void link_tail(Node *node);
int append_node(Node *node);
void recalc_if_active(void);
int valid_active(const Node *p);
Node *find_effective(Node *first, long id);
int read_node(FILE *in, Node **out);

/* 月度档案与历史月份 */
int month_filename(int month, char *out, size_t size);
int month_exists(int month);
void init_data_dir(void);
int open_period(int month);
int save_current(void);
int signed_out_with_changes(void);
int ensure_month_open(void);
int ensure_history_month_open(void);
int list_month_archives(int *months, int limit);
int choose_compare_month(int *ym);
int choose_month(void);

/* 职工记录显示、查询、修改与排序 */
void sort_nodes(int field, int descending);
void print_record(const Node *p, int index);
void print_record_head(void);
void print_record_foot(void);
void print_single_record(const Node *p);
int ui_record_table_width(void);
int print_page(const Node *first, int show_deleted);
int browse_records(Node **items, int total, const char *title);
void print_report(void);
int print_reports(const char *filename, int summary);

#endif
