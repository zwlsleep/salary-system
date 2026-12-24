#include "salary.h"
#include "ui.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

/* ==================== 月度档案、历史月份读取与月份数据汇总 ==================== */

static char data_dir[FILENAME_MAX] = "";

static int archive_path(const char *name, char *out, size_t size)
{
    if (data_dir[0] == '\0') {
        if (strlen(name) >= size) return 0;
        memcpy(out, name, strlen(name) + 1);
        return 1;
    }
    return snprintf(out, size, "%s%s", data_dir, name) < (int)size;
}

int month_filename(int month, char *out, size_t size)
{
    int y = month / 100;
    int m = month % 100;
    char name[32];
    if (month <= 0 || y < 1900 || y > 9999 || m < 1 || m > 12
        || snprintf(name, sizeof name, "sal_%04d%02d.dat", y, m) >= (int)sizeof name) return 0;
    return archive_path(name, out, size);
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

static int read_history_month(int allow_create);

int ensure_month_open(void)
{
    if (cur_month > 0) return 1;
    (void)read_history_month(1);
    return cur_month > 0;
}

int ensure_history_month_open(void)
{
    if (cur_month > 0) return 1;
    (void)read_history_month(0);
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
    if (ym <= 0 || ym / 100 < 1900 || ym / 100 > 9999
        || ym % 100 < 1 || ym % 100 > 12) return 0;
    snprintf(expected, sizeof expected, "sal_%04d%02d.dat", ym / 100, ym % 100);
    return strcmp(expected, name) == 0 ? ym : 0;
}

static int dir_has_archive(const char *dir)
{
#ifdef _WIN32
    char pattern[FILENAME_MAX + 16];
    WIN32_FIND_DATAA data;
    HANDLE handle;
    if (snprintf(pattern, sizeof pattern, "%ssal_*.dat", dir) >= (int)sizeof pattern) return 0;
    handle = FindFirstFileA(pattern, &data);
    if (handle == INVALID_HANDLE_VALUE) return 0;
    do {
        if (parse_archive_name(data.cFileName) > 0) {
            FindClose(handle);
            return 1;
        }
    } while (FindNextFileA(handle, &data));
    FindClose(handle);
    return 0;
#else
    DIR *dirp = opendir(dir[0] == '\0' ? "." : dir);
    struct dirent *entry;
    int found = 0;
    if (dirp == NULL) return 0;
    while ((entry = readdir(dirp)) != NULL) {
        if (parse_archive_name(entry->d_name) > 0) {
            found = 1;
            break;
        }
    }
    closedir(dirp);
    return found;
#endif
}

static int get_exe_dir(char *out, size_t size)
{
#ifdef _WIN32
    char buf[FILENAME_MAX];
    DWORD n = GetModuleFileNameA(NULL, buf, (DWORD)sizeof buf);
    size_t i;
    if (n == 0 || n >= sizeof buf) return 0;
    i = n;
    while (i > 0 && buf[i - 1] != '\\' && buf[i - 1] != '/') --i;
    if (i == 0 || i >= size) return 0;
    memcpy(out, buf, i);
    out[i] = '\0';
    return 1;
#else
    char buf[PATH_MAX];
    char resolved[PATH_MAX];
    size_t i;
#ifdef __APPLE__
    uint32_t cap = (uint32_t)sizeof buf;
    if (_NSGetExecutablePath(buf, &cap) != 0) return 0;
    if (realpath(buf, resolved) == NULL) return 0;
#elif defined(__linux__)
    {
        ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
        if (n <= 0 || (size_t)n >= sizeof buf) return 0;
        buf[n] = '\0';
        if (realpath(buf, resolved) == NULL) return 0;
    }
#else
    (void)buf;
    (void)resolved;
    return 0;
#endif
    i = strlen(resolved);
    while (i > 0 && resolved[i - 1] != '/') --i;
    if (i == 0 || i >= size) return 0;
    memcpy(out, resolved, i);
    out[i] = '\0';
    return 1;
#endif
}

static int get_current_dir(char *out, size_t size)
{
#ifdef _WIN32
    DWORD n = GetCurrentDirectoryA((DWORD)size, out);
    return n > 0 && n < (DWORD)size;
#else
    return getcwd(out, size) != NULL;
#endif
}

static int same_directory(const char *a, const char *b)
{
    size_t na = strlen(a), nb = strlen(b);
#ifdef _WIN32
    size_t k;
#endif
    while (na > 1 && (a[na - 1] == '/' || a[na - 1] == '\\')) --na;
    while (nb > 1 && (b[nb - 1] == '/' || b[nb - 1] == '\\')) --nb;
    if (na != nb) return 0;
#ifdef _WIN32
    for (k = 0; k < na; ++k) {
        char ca = a[k], cb = b[k];
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
        if (ca != cb) return 0;
    }
    return 1;
#else
    return memcmp(a, b, na) == 0;
#endif
}

void init_data_dir(void)
{
    char exe_dir[FILENAME_MAX];
    char cwd[FILENAME_MAX];
    data_dir[0] = '\0';
    if (dir_has_archive("")) return;
    if (!get_exe_dir(exe_dir, sizeof exe_dir)) return;
    if (get_current_dir(cwd, sizeof cwd) && same_directory(exe_dir, cwd)) return;
    if (!dir_has_archive(exe_dir)) return;
    if (snprintf(data_dir, sizeof data_dir, "%s", exe_dir) >= (int)sizeof data_dir)
        data_dir[0] = '\0';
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
    char pattern[FILENAME_MAX + 16];
    if (snprintf(pattern, sizeof pattern, "%ssal_*.dat", data_dir) >= (int)sizeof pattern) return 0;
    handle = FindFirstFileA(pattern, &data);
    if (handle == INVALID_HANDLE_VALUE) return 0;
    do {
        add_month(months, &n, limit, parse_archive_name(data.cFileName));
    } while (FindNextFileA(handle, &data));
    FindClose(handle);
#else
    DIR *dir;
    struct dirent *entry;
    dir = opendir(data_dir[0] == '\0' ? "." : data_dir);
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

int list_month_archives(int *months, int limit)
{
    if (months == NULL || limit <= 0) return 0;
    return collect_months(months, limit);
}

/* 0 已选择, -1 取消, -2 EOF */
static int pick_history_month(int allow_create, int exclude_current,
                              const char *title, const char *prompt,
                              const char *period_prompt, const char *empty_msg,
                              int *out_ym)
{
    int months[120];
    int n, choice, i, ym, row_count, w;
    char row_data[122][64];
    const char *rows[122];
    const char *zero_label;
    n = collect_months(months, 120);
    if (exclude_current && cur_month > 0) {
        for (i = 0, w = 0; i < n; ++i)
            if (months[i] != cur_month) months[w++] = months[i];
        n = w;
    }
    if (n <= 0 && !allow_create) {
        printf("\n暂无历史月份档案。\n");
        menu_pause();
        return -1;
    }
    if (n > 0) {
        for (i = 0; i < n; ++i) {
            snprintf(row_data[i], sizeof row_data[i], " %2d. %04d 年 %02d 月", i + 1,
                     months[i] / 100, months[i] % 100);
            rows[i] = row_data[i];
        }
    } else {
        printf("%s", empty_msg);
    }
    if (!allow_create) zero_label = "  0. 返回";
    else if (exclude_current) zero_label = "  0. 取消";
    else if (cur_month > 0) zero_label = "  0. 保留当前月份";
    else zero_label = "  0. 不读取";
    row_count = n;
    if (allow_create) {
        snprintf(row_data[row_count], sizeof row_data[row_count],
                 " %2d. 新建月份", n + 1);
        rows[row_count] = row_data[row_count];
        ++row_count;
    }
    snprintf(row_data[row_count], sizeof row_data[row_count], "%s", zero_label);
    rows[row_count] = row_data[row_count];
    ++row_count;
    choice = ui_menu_select(title, 52, rows, row_count, prompt);
    if (choice < 0) return -2;
    if (choice == 0) return -1;
    if (allow_create && choice == n + 1) {
        for (;;) {
            if (!ask_period(period_prompt, &ym)) return -2;
            if (ym == 0) return -1;
            if (exclude_current && ym == cur_month) {
                printf("不能选择当前月份。\n");
                continue;
            }
            *out_ym = ym;
            return 0;
        }
    }
    *out_ym = months[choice - 1];
    return 0;
}

/* 0 已读取, 1 退出, -1 取消/保留, -2 EOF */
static int read_history_month(int allow_create)
{
    int ym;
    int pick = pick_history_month(allow_create, 0, "选择月份",
                                  "请选择要读取的月份：",
                                  "要新建的年月（YYYY MM，0 取消）：",
                                  "\n暂未检测到已有档案月份。\n", &ym);
    if (pick != 0) return pick;
    return switch_month(ym);
}

int choose_compare_month(int *ym)
{
    return pick_history_month(1, 1, "选择对比月份",
                              "请选择要对比的月份：",
                              "要对比的年月（YYYY MM，0 取消）：",
                              "\n暂未检测到其他已有档案月份。\n", ym);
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
    ui_browse_rows("所有月份数据", NULL, NULL, heads, widths, 6, cells, n);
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
    pick = read_history_month(1);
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

