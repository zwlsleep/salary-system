#include "ui.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <conio.h>
#include <io.h>
#else
#include <termios.h>
#include <unistd.h>
#include <sys/select.h>
#include <signal.h>
#endif

#define UI_KEY_UP 1001
#define UI_KEY_DOWN 1002
#define UI_KEY_ENTER 1003
#define UI_KEY_BACKSPACE 1004
#define UI_KEY_ESC 1005

#ifdef _WIN32
static WORD ui_menu_saved_attr;
static int ui_menu_style_active = 0;
static COORD ui_menu_origin;
static int ui_menu_origin_ok = 0;
#else
static struct termios ui_menu_saved_termios;
static int ui_menu_raw_active = 0;
#endif

static void ui_raw_leave(void);
static void ui_menu_cursor_visible(int visible);
static void ui_menu_style_off(void);
static void ui_terminal_cleanup(void);
static int ui_terminal_cleanup_installed = 0;

#ifndef _WIN32
static void ui_terminal_signal(int sig)
{
    if (ui_menu_raw_active) {
        tcsetattr(STDIN_FILENO, TCSANOW, &ui_menu_saved_termios);
        ui_menu_raw_active = 0;
    }
    {
        const char show[] = "\033[?25h";
        ssize_t written = write(STDOUT_FILENO, show, sizeof show - 1);
        (void)written;
    }
    _exit(128 + sig);
}
#endif

static void ui_terminal_install(void)
{
    if (ui_terminal_cleanup_installed) return;
    atexit(ui_terminal_cleanup);
#ifndef _WIN32
    signal(SIGINT, ui_terminal_signal);
    signal(SIGTERM, ui_terminal_signal);
    signal(SIGHUP, ui_terminal_signal);
#endif
    ui_terminal_cleanup_installed = 1;
}

static void ui_terminal_cleanup(void)
{
#ifdef _WIN32
    ui_menu_style_off();
    ui_menu_cursor_visible(1);
#else
    if (ui_menu_raw_active) {
        tcsetattr(STDIN_FILENO, TCSANOW, &ui_menu_saved_termios);
        ui_menu_raw_active = 0;
    }
    fputs("\033[?25h", stdout);
    fflush(stdout);
#endif
}

static int ui_stdin_is_tty(void)
{
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}

static int ui_stdout_is_tty(void)
{
#ifdef _WIN32
    DWORD mode;
    if (_isatty(_fileno(stdout)) == 0) return 0;
    return GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) != 0;
#else
    return isatty(STDOUT_FILENO) != 0;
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
    ui_terminal_install();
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
    fflush(stdout);
    if (GetConsoleScreenBufferInfo(h, &info)) {
        ui_menu_saved_attr = info.wAttributes;
        SetConsoleTextAttribute(h, (WORD)(BACKGROUND_BLUE | FOREGROUND_RED
                                           | FOREGROUND_GREEN | FOREGROUND_BLUE
                                           | FOREGROUND_INTENSITY));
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
        fflush(stdout);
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
        fputs("│ ", stdout);
        ui_menu_style_on();
        ui_text_cell(stdout, text, width - 2);
        ui_menu_style_off();
        fputs(" │\n", stdout);
    } else {
        ui_box_row(stdout, text, width);
    }
}

static void ui_menu_remember_origin(void)
{
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO info;
    fflush(stdout);
    ui_menu_origin_ok = 0;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) {
        ui_menu_origin = info.dwCursorPosition;
        ui_menu_origin_ok = 1;
    }
#else
    fflush(stdout);
    fputs("\0337", stdout);
#endif
}

static void ui_menu_cursor_visible(int visible)
{
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO info;
    if (GetConsoleCursorInfo(h, &info)) {
        info.bVisible = visible ? TRUE : FALSE;
        SetConsoleCursorInfo(h, &info);
    }
#else
    fputs(visible ? "\033[?25h" : "\033[?25l", stdout);
#endif
}

static void ui_menu_goto_row(int row)
{
#ifdef _WIN32
    COORD pos;
    if (!ui_menu_origin_ok) return;
    fflush(stdout);
    pos.X = ui_menu_origin.X;
    pos.Y = (SHORT)(ui_menu_origin.Y + row);
    if (!SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), pos))
        ui_menu_origin_ok = 0;
#else
    fflush(stdout);
    fputs("\0338", stdout);
    if (row > 0) printf("\033[%dB", row);
    fputc('\r', stdout);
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

static void ui_menu_redraw_item(const char *text, int width, int selected, int index)
{
    ui_menu_goto_row(3 + index);
    ui_menu_draw_row(text, width, selected);
    fflush(stdout);
}

static void ui_menu_change_selection(const char *rows[], int width, int row_count,
                                     int old_selected, int new_selected)
{
    if (old_selected != new_selected) {
        ui_menu_redraw_item(rows[old_selected], width, 0, old_selected);
        ui_menu_redraw_item(rows[new_selected], width, 1, new_selected);
    }
    ui_menu_goto_row(row_count + 4);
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
    int single_digit_only = 1;
    int i;
    if (rows == NULL || row_count <= 0) return -1;
    for (i = 0; i < row_count; ++i) {
        int v;
        if (sscanf(rows[i], " %d", &v) == 1) {
            if (v < low) low = v;
            if (v > high) high = v;
            if (v > 9) single_digit_only = 0;
        }
    }
    if (low > high) return -1;
    selected = 0;
    if (!ui_stdin_is_tty() || !ui_stdout_is_tty() || !ui_raw_enter()) {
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
#ifdef _WIN32
        if (!ui_menu_origin_ok) {
            ui_raw_leave();
            ui_box_header(stdout, title, width);
            for (i = 0; i < row_count; ++i) ui_box_row(stdout, rows[i], width);
            ui_box_end(stdout, width);
            fflush(stdout);
            return ask_choice(prompt, low, high);
        }
#endif
        ui_menu_cursor_visible(0);
        ui_menu_draw(title, width, rows, row_count, selected, prompt);
        while (!done) {
            int key = ui_read_key();
            if (key == -1) break;
            if (key == UI_KEY_UP) {
                int old_selected = selected;
                selected = (selected + row_count - 1) % row_count;
                digit_count = 0;
                digits[0] = '\0';
                ui_menu_change_selection(rows, width, row_count, old_selected, selected);
            } else if (key == UI_KEY_DOWN) {
                int old_selected = selected;
                selected = (selected + 1) % row_count;
                digit_count = 0;
                digits[0] = '\0';
                ui_menu_change_selection(rows, width, row_count, old_selected, selected);
            } else if (key >= '0' && key <= '9') {
                int found = -1;
                int old_selected = selected;
                int d = key - '0';
                if (single_digit_only) {
                    digits[0] = (char)key;
                    digits[1] = '\0';
                    digit_count = 1;
                    found = ui_menu_find_value(rows, row_count, d);
                    digit_count = 0;
                    digits[0] = '\0';
                    if (found >= 0) {
                        selected = found;
                        ui_menu_change_selection(rows, width, row_count, old_selected, selected);
                    } else {
                        fputc('\a', stdout);
                        fflush(stdout);
                    }
                } else {
                    if (digit_count > 0 && digits[0] == '0') {
                        digit_count = 0;
                        digits[0] = '\0';
                    }
                    if (digit_count + 1 < sizeof digits) {
                        digits[digit_count++] = (char)key;
                        digits[digit_count] = '\0';
                    } else {
                        digit_count = 0;
                        digits[0] = '\0';
                        digits[digit_count++] = (char)key;
                        digits[digit_count] = '\0';
                    }
                    found = ui_menu_find_value(rows, row_count, strtol(digits, NULL, 10));
                    if (found < 0 && digit_count > 1) {
                        digits[0] = (char)key;
                        digits[1] = '\0';
                        digit_count = 1;
                        found = ui_menu_find_value(rows, row_count, d);
                    }
                    if (found >= 0) {
                        selected = found;
                        ui_menu_change_selection(rows, width, row_count, old_selected, selected);
                    } else {
                        fputc('\a', stdout);
                        fflush(stdout);
                        digit_count = 0;
                        digits[0] = '\0';
                    }
                }
            } else if (key == UI_KEY_BACKSPACE) {
                int found;
                int old_selected = selected;
                if (digit_count > 0) --digit_count;
                digits[digit_count] = '\0';
                found = digit_count > 0 ? ui_menu_find_value(rows, row_count, strtol(digits, NULL, 10))
                                        : selected;
                if (found >= 0) selected = found;
                ui_menu_change_selection(rows, width, row_count, old_selected, selected);
            } else if (key == UI_KEY_ESC) {
                if (digit_count > 0) {
                    digit_count = 0;
                    digits[0] = '\0';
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
                }
            }
        }
        ui_menu_cursor_visible(1);
        ui_raw_leave();
        fputc('\n', stdout);
        fflush(stdout);
        return result;
    }
}

