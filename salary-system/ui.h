#ifndef SALARY_UI_H
#define SALARY_UI_H

#include "salary.h"

/* 控制台表格与框线 */
size_t ui_columns(const char *text);
void ui_text_cell(FILE *out, const char *text, int width);
void ui_title_box(FILE *out, const char *title, int width);
void ui_box_header(FILE *out, const char *title, int width);
void ui_box_row(FILE *out, const char *text, int width);
void ui_box_end(FILE *out, int width);
int ui_table_width(const int *widths, int cols);
void ui_table_rule(FILE *out, const char *left, const char *middle,
                   const char *right, const int *widths, int count);
void ui_table_title(FILE *out, const char *title, const int *widths, int cols);
void ui_table_title_sub(FILE *out, const char *title, const char *subtitle,
                        const int *widths, int cols);
void ui_table_row(FILE *out, const char *cells[], const int *widths, int count);
int ask_page_nav(void);
int ui_browse_rows(const char *title, const char *subtitle, const char *footer,
                   const char *heads[], const int *widths, int cols,
                   const char *cells[], int row_count);

/* 控制台输入与交互 */
int read_line(char **line, size_t *allocated);
int text_is_safe(const char *text, int required);
int ask_text(const char *prompt, char *out, size_t size, int required, int max_columns);
int ask_yes_no(const char *prompt);
int ask_choice(const char *prompt, int low, int high);
int ask_int(const char *prompt, long low, long high, long *out);
int ask_money(const char *prompt, double *out);
int ask_emp_id(const char *prompt, long *out);
int ask_period(const char *prompt, int *out);
int ui_menu_select(const char *title, int width, const char *rows[], int row_count,
                   const char *prompt);
Input warn_exit(void);
void menu_pause(void);
void clrscr(void);
int YesOrNo(void);
void print_newline(void);
void print_money(double amount);
void print_money_column(double amount, size_t width);

#endif
