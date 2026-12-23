#include "salary.h"
#include "ui.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==================== 职工列表显示与分页 ==================== */

static const int record_widths[12] = {
    4, 6, NAME_MAX_COLS, DEPT_MAX_COLS, TITLE_MAX_COLS, 11,
    10, 10, 10, 10, 11, 4
};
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
        ui_table_title(stdout, title, record_widths, 12);
        ui_table_row(stdout, record_heads, record_widths, 12);
        ui_table_rule(stdout, "├", "┼", "┤", record_widths, 12);
        for (i = start; i < end; ++i) print_record(items[i], i + 1);
        print_record_foot();
        printf("第 %d / %d 页，共 %d 条记录\n", page, pages, total);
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
    int ok = ask_text("姓名：", p->name, sizeof p->name, 1, NAME_MAX_COLS)
          && ask_text("部门：", p->dept, sizeof p->dept, 1, DEPT_MAX_COLS)
          && ask_text("职务：", p->title, sizeof p->title, 1, TITLE_MAX_COLS)
          && ask_money("基本工资：", &p->base_pay)
          && ask_money("岗位津贴：", &p->post_allow)
          && ask_money("其他补贴：", &p->other_allow)
          && ask_money("奖金：", &p->bonus)
          && ask_text("备注（可留空）：", p->remark, sizeof p->remark, 0, 0);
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
    Node *prev;
    Node *next;
    if (p == NULL) return NULL;
    prev = p->prev;
    next = p->next;
    if (prev != NULL) {
        if (prev->next != p) return NULL;
    } else if (head != p) return NULL;
    if (next != NULL) {
        if (next->prev != p) return NULL;
    } else if (tail != p) return NULL;
    if (prev != NULL) prev->next = next;
    else head = next;
    if (next != NULL) next->prev = prev;
    else tail = prev;
    p->prev = NULL;
    p->next = NULL;
    if (count > 0) --count;
    free(p);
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
                          query, sizeof query - 1, 0, 0)) return (Input){1, 0, 0};
        } else if (chosen >= 2) {
            char bounds[2][128];
            int use_low, use_high;
            if (!ask_text("最低金额（回车不限）：", bounds[0], sizeof bounds[0], 0, 0)
                || !ask_text("最高金额（回车不限）：", bounds[1], sizeof bounds[1], 0, 0)) return (Input){1, 0, 0};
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

static int edit_text(const char *prompt, char *value, size_t size, int max_columns)
{
    char *line = NULL;
    size_t capacity = 0;
    for (;;) {
        printf("%s（当前 %s，回车不变）：", prompt, value);
        fflush(stdout);
        if (!read_line(&line, &capacity)) { free(line); return 0; }
        if (line[0] == '\0') { free(line); return 1; }
        if (strlen(line) < size && text_is_safe(line, 1)
            && (max_columns <= 0 || ui_columns(line) <= (size_t)max_columns)) {
            memcpy(value, line, strlen(line) + 1);
            free(line);
            return 1;
        }
        if (max_columns > 0)
            printf("输入过长或无效，最多占 %d 格（约 %d 个汉字或 %d 个英文字符），且不能包含控制字符。\n",
                   max_columns, max_columns / 2, max_columns);
        else
            printf("输入无效，最多 %d 字节（约 %d 个汉字），且不能包含控制字符。\n",
                   (int)size - 1, (int)(size - 1) / 3);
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
    if (!edit_text("姓名：", copy.name, sizeof copy.name, NAME_MAX_COLS)
        || !edit_text("部门：", copy.dept, sizeof copy.dept, DEPT_MAX_COLS)
        || !edit_text("职务：", copy.title, sizeof copy.title, TITLE_MAX_COLS)
        || !edit_money("基本工资：", &copy.base_pay)
        || !edit_money("岗位津贴：", &copy.post_allow)
        || !edit_money("其他补贴：", &copy.other_allow)
        || !edit_money("奖金：", &copy.bonus)
        || !edit_text("备注：", copy.remark, sizeof copy.remark, 0)) return (Input){1, 0, 0};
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

