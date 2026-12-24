#include "ui.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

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

size_t ui_columns(const char *text)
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

void ui_text_cell(FILE *out, const char *text, int width)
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

void ui_table_title_sub(FILE *out, const char *title, const char *subtitle,
                        const int *widths, int cols)
{
    int width = ui_table_width(widths, cols);
    const char *p;
    char line_buf[512];
    fputs("┌", out);
    ui_repeat(out, "─", width - 2);
    fputs("┐\n", out);
    ui_box_title_row(out, title, width - 2);
    if (subtitle != NULL && subtitle[0] != '\0') {
        p = subtitle;
        while (*p != '\0') {
            size_t len = strcspn(p, "\n");
            if (len >= sizeof line_buf) len = sizeof line_buf - 1;
            memcpy(line_buf, p, len);
            line_buf[len] = '\0';
            ui_box_row(out, line_buf, width - 2);
            p += len;
            if (*p == '\n') ++p;
        }
    }
    ui_table_rule(out, "├", "┬", "┤", widths, cols);
}

void ui_table_title(FILE *out, const char *title, const int *widths, int cols)
{
    ui_table_title_sub(out, title, NULL, widths, cols);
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

int ui_browse_rows(const char *title, const char *subtitle, const char *footer,
                   const char *heads[], const int *widths, int cols,
                   const char *cells[], int row_count)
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
        ui_table_title_sub(stdout, title, subtitle, widths, cols);
        ui_table_row(stdout, heads, widths, cols);
        ui_table_rule(stdout, "├", "┼", "┤", widths, cols);
        for (i = start; i < end; ++i)
            ui_table_row(stdout, cells + (size_t)i * (size_t)cols, widths, cols);
        ui_table_rule(stdout, "└", "┴", "┘", widths, cols);
        if (footer != NULL && footer[0] != '\0') printf("%s\n", footer);
        printf("第 %d / %d 页，共 %d 条记录\n", page, pages, row_count);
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
        printf("操作：n-下一页  p-上一页  按0返回：");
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
        printf("请输入 n、p 或 0。\n");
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

int ask_text(const char *prompt, char *out, size_t size, int required, int max_columns)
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
        if (line[0] != '\0' && strlen(line) < size && text_is_safe(line, 1)
            && (max_columns <= 0 || ui_columns(line) <= (size_t)max_columns)) {
            memcpy(out, line, strlen(line) + 1);
            free(line);
            return 1;
        }
        if (max_columns > 0)
            printf("输入过长或无效，最多占 %d 格（约 %d 个汉字或 %d 个英文字符），且不能为空或包含控制字符。\n",
                   max_columns, max_columns / 2, max_columns);
        else
            printf("输入无效，最多 %d 字节（约 %d 个汉字），且不能为空或包含控制字符。\n",
                   (int)size - 1, (int)(size - 1) / 3);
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
        fflush(stdout);
        if (system("cls") != 0) {
            printf("\033[H\033[2J");
            fflush(stdout);
        }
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

