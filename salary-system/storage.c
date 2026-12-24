#include "salary.h"
#include "ui.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    const char *value;
    (void)key;
    if (fgets(line, sizeof line, in) == NULL) return -1;
    trim_eol(line);
    value = strchr(line, '=');
    if (value == NULL || value == line) return -1;
    ++value;
    if (!text_decode_escapes) {
        if (strlen(value) >= size) return -1;
        memcpy(out, value, strlen(value) + 1);
        return 0;
    }
    if (decode_text_field(value, out, size) != 0) return -1;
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

