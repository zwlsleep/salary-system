#define _POSIX_C_SOURCE 200809L

#include "salary.h"
#include "ui.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
typedef SOCKET socket_handle;
#define INVALID_SOCKET_HANDLE INVALID_SOCKET
#define close_socket closesocket
#else
#include <arpa/inet.h>
#include <limits.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
typedef int socket_handle;
#define INVALID_SOCKET_HANDLE (-1)
#define close_socket close
#endif

#ifndef FILENAME_MAX
#define FILENAME_MAX 4096
#endif

#define MAX_HEADER_BYTES 65536
#define MAX_BODY_BYTES (1024 * 1024)
#define MAX_MONTHS 200

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} StrBuf;

static void sb_init(StrBuf *sb)
{
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
}

static void sb_free(StrBuf *sb)
{
    free(sb->data);
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
}

static int sb_reserve(StrBuf *sb, size_t extra)
{
    size_t needed = sb->len + extra + 1;
    size_t cap;
    char *next;
    if (needed <= sb->cap) return 1;
    cap = sb->cap == 0 ? 4096 : sb->cap;
    while (cap < needed) {
        if (cap > (size_t)-1 / 2) return 0;
        cap *= 2;
    }
    next = realloc(sb->data, cap);
    if (next == NULL) return 0;
    sb->data = next;
    sb->cap = cap;
    return 1;
}

static void sb_putc(StrBuf *sb, char c)
{
    if (!sb_reserve(sb, 1)) return;
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
}

static void sb_append(StrBuf *sb, const char *text)
{
    size_t n = strlen(text);
    if (!sb_reserve(sb, n)) return;
    memcpy(sb->data + sb->len, text, n + 1);
    sb->len += n;
}

static void sb_appendf(StrBuf *sb, const char *format, ...)
{
    va_list args, copy;
    int need;
    va_start(args, format);
    va_copy(copy, args);
    need = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (need < 0) {
        va_end(args);
        return;
    }
    if (!sb_reserve(sb, (size_t)need)) {
        va_end(args);
        return;
    }
    vsnprintf(sb->data + sb->len, sb->cap - sb->len, format, args);
    va_end(args);
    sb->len += (size_t)need;
}

static void sb_json_string(StrBuf *sb, const char *text)
{
    const unsigned char *p = (const unsigned char *)(text != NULL ? text : "");
    sb_putc(sb, '"');
    while (*p != '\0') {
        switch (*p) {
        case '"': sb_append(sb, "\\\""); break;
        case '\\': sb_append(sb, "\\\\"); break;
        case '\b': sb_append(sb, "\\b"); break;
        case '\f': sb_append(sb, "\\f"); break;
        case '\n': sb_append(sb, "\\n"); break;
        case '\r': sb_append(sb, "\\r"); break;
        case '\t': sb_append(sb, "\\t"); break;
        default:
            if (*p < 0x20) sb_appendf(sb, "\\u%04x", (unsigned int)*p);
            else sb_putc(sb, (char)*p);
            break;
        }
        ++p;
    }
    sb_putc(sb, '"');
}

static void sb_money(StrBuf *sb, double value)
{
    if (!isfinite(value) || fabs(value) < 0.005) value = 0.0;
    sb_appendf(sb, "%.2f", value);
}

static void sb_money_or_null(StrBuf *sb, int present, double value)
{
    if (present) sb_money(sb, value);
    else sb_append(sb, "null");
}

/* ==================== 基础输入校验 ==================== */

static int parse_money_value(const char *text, double *out)
{
    char *end = NULL;
    double value;
    if (text == NULL) return 0;
    while (isspace((unsigned char)*text)) ++text;
    if (*text == '\0') return 0;
    value = strtod(text, &end);
    if (end == text) return 0;
    while (end != NULL && isspace((unsigned char)*end)) ++end;
    if (end == NULL || *end != '\0') return 0;
    if (!isfinite(value) || value < 0.0 || value > 100000000.0) return 0;
    if (floor(value * 100.0 + 0.5) > 10000000000.0) return 0;
    *out = value;
    return 1;
}

static int copy_text_field(const char *text, char *out, size_t size, int required,
                           int max_columns, const char *label, char *error, size_t error_size)
{
    size_t len = strlen(text);
    if (required && len == 0) {
        snprintf(error, error_size, "%s不能为空。", label);
        return 0;
    }
    if (len >= size) {
        snprintf(error, error_size, "%s过长，最多 %d 字节（约 %d 个汉字）。",
                 label, (int)size - 1, (int)(size - 1) / 3);
        return 0;
    }
    if (!text_is_safe(text, required)) {
        snprintf(error, error_size, "%s包含无效字符。", label);
        return 0;
    }
    if (max_columns > 0 && ui_columns(text) > (size_t)max_columns) {
        snprintf(error, error_size, "%s最多占 %d 格（约 %d 个汉字或 %d 个英文字符）。",
                 label, max_columns, max_columns / 2, max_columns);
        return 0;
    }
    memcpy(out, text, len + 1);
    return 1;
}

/* ==================== 极简 JSON 请求解析 ==================== */

static int json_get_scalar(const char *json, const char *key, char *out, size_t out_size, int *found)
{
    const char *p;
    int depth = 0;
    size_t key_len = strlen(key);
    if (found != NULL) *found = 0;
    if (out != NULL && out_size > 0) out[0] = '\0';
    if (json == NULL) return 1;
    p = json;
    while (*p != '\0') {
        if (*p == '"') {
            const char *start = ++p;
            const char *end;
            while (*p != '\0' && *p != '"') {
                if (*p == '\\' && p[1] != '\0') p += 2;
                else ++p;
            }
            end = p;
            if (*p == '"') ++p;
            if (depth == 1 && (size_t)(end - start) == key_len
                && memcmp(start, key, key_len) == 0) {
                while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
                if (*p == ':') {
                    ++p;
                    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
                    if (found != NULL) *found = 1;
                    if (*p == '"') {
                        size_t pos = 0;
                        ++p;
                        while (*p != '\0' && *p != '"') {
                            unsigned char ch = (unsigned char)*p;
                            if (*p == '\\') {
                                ++p;
                                switch (*p) {
                                case '"': ch = '"'; break;
                                case '\\': ch = '\\'; break;
                                case '/': ch = '/'; break;
                                case 'b': ch = '\b'; break;
                                case 'f': ch = '\f'; break;
                                case 'n': ch = '\n'; break;
                                case 'r': ch = '\r'; break;
                                case 't': ch = '\t'; break;
                                default: ch = (unsigned char)*p; break;
                                }
                                ++p;
                            } else {
                                ++p;
                            }
                            if (ch != '\0') {
                                if (out != NULL && out_size > 0 && pos + 1 < out_size) out[pos++] = (char)ch;
                                else if (out != NULL && out_size > 0) return 0;
                                else if (ch != '\0') return 0;
                            }
                        }
                        if (*p == '"') ++p;
                        if (out != NULL && out_size > 0) out[pos] = '\0';
                        return 1;
                    }
                    if (*p != '{' && *p != '[') {
                        size_t pos = 0;
                        while (*p != '\0' && *p != ',' && *p != '}' && *p != ']'
                               && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
                            if (out != NULL && out_size > 0 && pos + 1 < out_size) out[pos++] = *p;
                            else if (out != NULL && out_size > 0) return 0;
                            ++p;
                        }
                        if (out != NULL && out_size > 0) out[pos] = '\0';
                    }
                    return 1;
                }
            }
            continue;
        }
        if (*p == '{' || *p == '[') ++depth;
        else if (*p == '}' || *p == ']') --depth;
        ++p;
    }
    return 1;
}

static int query_param_value(const char *query, const char *key, char *out, size_t out_size);

static void send_response(socket_handle fd, int status, const char *reason,
                          const char *content_type, const char *body, size_t len,
                          const char *extra_headers)
{
    char header[1024];
    int n = snprintf(header, sizeof header,
                     "HTTP/1.1 %d %s\r\n"
                     "Content-Type: %s\r\n"
                     "Content-Length: %zu\r\n"
                     "Connection: close\r\n"
                     "Cache-Control: no-store\r\n"
                     "X-Content-Type-Options: nosniff\r\n"
                     "%s\r\n",
                     status, reason, content_type, len,
                     extra_headers != NULL ? extra_headers : "");
    const char *p = header;
    size_t remaining;
    if (n < 0) return;
    remaining = (size_t)n;
    while (remaining > 0) {
#ifdef _WIN32
        int sent = send(fd, p, (int)remaining, 0);
#else
        ssize_t sent = send(fd, p, remaining, 0);
#endif
        if (sent <= 0) return;
        p += sent;
        remaining -= (size_t)sent;
    }
    p = body;
    remaining = len;
    while (remaining > 0) {
#ifdef _WIN32
        int sent = send(fd, p, (int)remaining, 0);
#else
        ssize_t sent = send(fd, p, remaining, 0);
#endif
        if (sent <= 0) return;
        p += sent;
        remaining -= (size_t)sent;
    }
}

static void send_json_buffer(socket_handle fd, int status, const char *reason, StrBuf *sb)
{
    send_response(fd, status, reason, "application/json; charset=utf-8",
                  sb->data != NULL ? sb->data : "{}", sb->len, NULL);
}

static void send_json_error(socket_handle fd, int status, const char *reason, const char *message)
{
    StrBuf sb;
    sb_init(&sb);
    sb_append(&sb, "{\"error\":");
    sb_json_string(&sb, message);
    sb_append(&sb, "}");
    send_json_buffer(fd, status, reason, &sb);
    sb_free(&sb);
}

static int send_file(socket_handle fd, const char *name, const char *content_type)
{
    char path[FILENAME_MAX];
    char probe[FILENAME_MAX];
    FILE *file;
    long size;
    char *data;
    int found = 0;
    if (snprintf(path, sizeof path, "web/%s", name) < (int)sizeof path) {
        file = fopen(path, "rb");
        if (file != NULL) {
            fclose(file);
            found = 1;
        }
    }
    if (!found) {
        char exe[PATH_MAX];
        int got = 0;
#ifdef _WIN32
        DWORD n = GetModuleFileNameA(NULL, exe, (DWORD)sizeof exe);
        if (n > 0 && n < sizeof exe) got = 1;
#elif defined(__APPLE__)
        uint32_t sz = (uint32_t)sizeof exe;
        if (_NSGetExecutablePath(exe, &sz) == 0) got = 1;
#else
        ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
        if (n > 0 && n < (ssize_t)sizeof exe) { exe[n] = '\0'; got = 1; }
#endif
        if (got) {
            char *slash = strrchr(exe, '/');
#ifdef _WIN32
            char *backslash = strrchr(exe, '\\');
            if (backslash != NULL && (slash == NULL || backslash > slash)) slash = backslash;
#endif
            if (slash != NULL) {
                *slash = '\0';
                if (snprintf(probe, sizeof probe, "%s/web/%s", exe, name) < (int)sizeof probe) {
                    file = fopen(probe, "rb");
                    if (file != NULL) {
                        fclose(file);
                        snprintf(path, sizeof path, "%s", probe);
                        found = 1;
                    }
                }
            }
        }
    }
    if (!found) {
        send_json_error(fd, 404, "Not Found", "找不到前端资源，请确认 web 目录与程序位于同一目录。");
        return 0;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        send_json_error(fd, 500, "Internal Server Error", "无法读取前端资源。");
        return 0;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        send_json_error(fd, 500, "Internal Server Error", "无法读取前端资源。");
        return 0;
    }
    size = ftell(file);
    if (size < 0) {
        fclose(file);
        send_json_error(fd, 500, "Internal Server Error", "无法读取前端资源。");
        return 0;
    }
    rewind(file);
    data = malloc((size_t)size + 1);
    if (data == NULL) {
        fclose(file);
        send_json_error(fd, 500, "Internal Server Error", "内存不足。");
        return 0;
    }
    if (size > 0 && fread(data, 1, (size_t)size, file) != (size_t)size) {
        free(data);
        fclose(file);
        send_json_error(fd, 500, "Internal Server Error", "读取前端资源失败。");
        return 0;
    }
    fclose(file);
    data[size] = '\0';
    send_response(fd, 200, "OK", content_type, data, (size_t)size, NULL);
    free(data);
    return 1;
}

/* ==================== 月份档案与状态输出 ==================== */

static int server_open_month(int ym)
{
    char file[64];
    if (ym <= 0 || !month_filename(ym, file, sizeof file)) return 0;
    if (!month_exists(ym)) return 0;
    if (cur_month == ym) return 1;
    if (dirty && cur_month > 0 && save_current() != 0) return 0;
    if (open_period(ym) != 0) return 0;
    return 1;
}

static void append_record_json(StrBuf *sb, const Node *p)
{
    sb_appendf(sb, "{\"emp_id\":%ld,\"id\":\"%06ld\",\"name\":", p->emp_id, p->emp_id);
    sb_json_string(sb, p->name);
    sb_append(sb, ",\"dept\":");
    sb_json_string(sb, p->dept);
    sb_append(sb, ",\"title\":");
    sb_json_string(sb, p->title);
    sb_append(sb, ",\"base_pay\":");
    sb_money(sb, p->base_pay);
    sb_append(sb, ",\"post_allow\":");
    sb_money(sb, p->post_allow);
    sb_append(sb, ",\"other_allow\":");
    sb_money(sb, p->other_allow);
    sb_append(sb, ",\"bonus\":");
    sb_money(sb, p->bonus);
    sb_append(sb, ",\"gross\":");
    sb_money(sb, p->gross);
    sb_append(sb, ",\"house_fund\":");
    sb_money(sb, p->house_fund);
    sb_append(sb, ",\"pension\":");
    sb_money(sb, p->pension);
    sb_append(sb, ",\"medical\":");
    sb_money(sb, p->medical);
    sb_append(sb, ",\"unemp\":");
    sb_money(sb, p->unemp);
    sb_append(sb, ",\"tax\":");
    sb_money(sb, p->tax);
    sb_append(sb, ",\"total_deduct\":");
    sb_money(sb, p->total_deduct);
    sb_append(sb, ",\"net\":");
    sb_money(sb, p->net);
    sb_appendf(sb, ",\"deleted\":%s,\"remark\":", p->deleted ? "true" : "false");
    sb_json_string(sb, p->remark);
    sb_putc(sb, '}');
}

static void build_state_json(StrBuf *sb)
{
    int months[MAX_MONTHS];
    int month_count = list_month_archives(months, MAX_MONTHS);
    int i;
    long active = 0;
    long long gross_sum = 0, deduct_sum = 0, net_sum = 0, tax_sum = 0;
    long long salary_sums[7] = { 0, 0, 0, 0, 0, 0, 0 };
    int buckets[5] = { 0, 0, 0, 0, 0 };
    Node *p;
    int first;

    for (p = head; p != NULL; p = p->next) {
        if (p->deleted) continue;
        ++active;
        gross_sum += money_to_cents(p->gross);
        deduct_sum += money_to_cents(p->total_deduct);
        net_sum += money_to_cents(p->net);
        tax_sum += money_to_cents(p->tax);
        salary_sums[0] += money_to_cents(p->gross);
        salary_sums[1] += money_to_cents(p->tax);
        salary_sums[2] += money_to_cents(p->house_fund);
        salary_sums[3] += money_to_cents(p->pension);
        salary_sums[4] += money_to_cents(p->medical);
        salary_sums[5] += money_to_cents(p->unemp);
        salary_sums[6] += money_to_cents(p->total_deduct);
        if (p->gross >= 10000.0) ++buckets[0];
        else if (p->gross >= 8000.0) ++buckets[1];
        else if (p->gross >= 6000.0) ++buckets[2];
        else if (p->gross >= 4000.0) ++buckets[3];
        else ++buckets[4];
    }

    sb_append(sb, "{\"month\":");
    sb_appendf(sb, "%d", cur_month > 0 ? cur_month : 0);
    sb_append(sb, ",\"months\":[");
    for (i = 0; i < month_count; ++i) {
        if (i > 0) sb_putc(sb, ',');
        sb_appendf(sb, "%d", months[i]);
    }
    sb_append(sb, "],\"dirty\":");
    sb_append(sb, dirty ? "true" : "false");
    sb_append(sb, ",\"records\":[");
    first = 1;
    for (p = head; p != NULL; p = p->next) {
        if (!first) sb_putc(sb, ',');
        first = 0;
        append_record_json(sb, p);
    }
    sb_appendf(sb, "],\"stats\":{\"active\":%ld,\"gross\":", active);
    sb_money(sb, money_from_cents(gross_sum));
    sb_append(sb, ",\"deduct\":");
    sb_money(sb, money_from_cents(deduct_sum));
    sb_append(sb, ",\"net\":");
    sb_money(sb, money_from_cents(net_sum));
    sb_append(sb, ",\"tax\":");
    sb_money(sb, money_from_cents(tax_sum));
    sb_append(sb, ",\"departments\":[");
    first = 1;
    for (p = head; p != NULL; p = p->next) {
        Node *q;
        int n = 0, seen = 0;
        long long dg = 0, dn = 0;
        if (p->deleted) continue;
        for (q = head; q != p; q = q->next) {
            if (!q->deleted && strcmp(q->dept, p->dept) == 0) { seen = 1; break; }
        }
        if (seen) continue;
        for (q = p; q != NULL; q = q->next) {
            if (q->deleted || strcmp(q->dept, p->dept) != 0) continue;
            ++n;
            dg += money_to_cents(q->gross);
            dn += money_to_cents(q->net);
        }
        if (n <= 0) continue;
        if (!first) sb_putc(sb, ',');
        first = 0;
        sb_append(sb, "{\"dept\":");
        sb_json_string(sb, p->dept);
        sb_appendf(sb, ",\"count\":%d,\"avg_gross\":", n);
        sb_money(sb, money_from_cents((dg + n / 2) / n));
        sb_append(sb, ",\"avg_net\":");
        sb_money(sb, money_from_cents((dn + n / 2) / n));
        sb_putc(sb, '}');
    }
    sb_append(sb, "],\"deductions\":[");
    {
        static const char *labels[7] = {
            "应发", "个税", "公积金", "养老", "医疗", "失业", "总扣除"
        };
        for (i = 0; i < 7; ++i) {
            if (i > 0) sb_putc(sb, ',');
            sb_append(sb, "{\"label\":");
            sb_json_string(sb, labels[i]);
            sb_append(sb, ",\"amount\":");
            sb_money(sb, money_from_cents(salary_sums[i]));
            sb_putc(sb, '}');
        }
    }
    sb_append(sb, "],\"buckets\":[");
    {
        static const char *labels[5] = {
            ">= 10000", "[8000, 10000)", "[6000, 8000)", "[4000, 6000)", "[0, 4000)"
        };
        for (i = 0; i < 5; ++i) {
            char percent[32];
            snprintf(percent, sizeof percent, "%.2f",
                     active > 0 ? 100.0 * buckets[i] / active : 0.0);
            if (i > 0) sb_putc(sb, ',');
            sb_append(sb, "{\"label\":");
            sb_json_string(sb, labels[i]);
            sb_appendf(sb, ",\"count\":%d,\"percent\":%s}", buckets[i], percent);
        }
    }
    sb_append(sb, "]}}");
}

static void send_state(socket_handle fd)
{
    StrBuf sb;
    sb_init(&sb);
    build_state_json(&sb);
    send_json_buffer(fd, 200, "OK", &sb);
    sb_free(&sb);
}

/* ==================== 业务接口：月份 ==================== */

static void handle_state_get(socket_handle fd, const char *query)
{
    char value[32];
    if (query_param_value(query, "month", value, sizeof value)) {
        char *end = NULL;
        long ym = strtol(value, &end, 10);
        if (end == value || *end != '\0' || ym <= 0 || ym > 999912) {
            send_json_error(fd, 400, "Bad Request", "月份参数无效。");
            return;
        }
        if (!server_open_month((int)ym)) {
            send_json_error(fd, 404, "Not Found", "该月份档案不存在或无法读取。");
            return;
        }
    }
    send_state(fd);
}

static void handle_month_create(socket_handle fd, const char *body)
{
    char year_text[32], month_text[32];
    int year_found = 0, month_found = 0;
    char *end = NULL;
    long year, month;
    int ym;
    char file[64];
    json_get_scalar(body, "year", year_text, sizeof year_text, &year_found);
    json_get_scalar(body, "month", month_text, sizeof month_text, &month_found);
    if (!year_found || !month_found) {
        send_json_error(fd, 400, "Bad Request", "请填写年份和月份。");
        return;
    }
    year = strtol(year_text, &end, 10);
    if (end == year_text || *end != '\0' || year < 1900 || year > 9999) {
        send_json_error(fd, 400, "Bad Request", "年份必须在 1900～9999 之间。");
        return;
    }
    month = strtol(month_text, &end, 10);
    if (end == month_text || *end != '\0' || month < 1 || month > 12) {
        send_json_error(fd, 400, "Bad Request", "月份必须在 1～12 之间。");
        return;
    }
    ym = (int)year * 100 + (int)month;
    if (!month_filename(ym, file, sizeof file)) {
        send_json_error(fd, 400, "Bad Request", "月份无效。");
        return;
    }
    if (!month_exists(ym)) {
        if (save_month(file, NULL) != 0) {
            send_json_error(fd, 500, "Internal Server Error", "无法新建月份档案，请检查目录写入权限。");
            return;
        }
    }
    if (cur_month != ym) {
        if (dirty && cur_month > 0 && save_current() != 0) {
            send_json_error(fd, 500, "Internal Server Error", "保存当前月份失败，未切换档案。");
            return;
        }
        if (open_period(ym) != 0) {
            send_json_error(fd, 500, "Internal Server Error", "无法打开该月份档案。");
            return;
        }
    }
    send_state(fd);
}

/* ==================== 业务接口：职工记录 ==================== */

static int extract_money_field(const char *body, const char *key, double *out,
                               const char *label, char *error, size_t error_size)
{
    char raw[160];
    int found = 0;
    if (!json_get_scalar(body, key, raw, sizeof raw, &found)) {
        snprintf(error, error_size, "%s数值过长。", label);
        return 0;
    }
    if (!found || !parse_money_value(raw, out)) {
        snprintf(error, error_size, "%s无效，请输入 0～100000000 的金额。", label);
        return 0;
    }
    return 1;
}

static int extract_text_field(const char *body, const char *key, char *out, size_t out_size,
                              int required, int max_columns, const char *label,
                              char *error, size_t error_size)
{
    char raw[512];
    int found = 0;
    if (!json_get_scalar(body, key, raw, sizeof raw, &found)) {
        snprintf(error, error_size, "%s过长。", label);
        return 0;
    }
    if (!found) raw[0] = '\0';
    return copy_text_field(raw, out, out_size, required, max_columns, label, error, error_size);
}

static int apply_record_fields(const char *body, Node *target, int creating,
                               char *error, size_t error_size)
{
    if (creating) {
        char id_text[64];
        int found = 0;
        size_t len, i;
        long id;
        if (!json_get_scalar(body, "emp_id", id_text, sizeof id_text, &found) || !found) {
            snprintf(error, error_size, "请填写六位职工编号。");
            return 0;
        }
        len = strlen(id_text);
        if (len != EMP_ID_LENGTH || id_text[0] == '0') {
            snprintf(error, error_size, "编号必须是 6 位数字（首位不能为 0）。");
            return 0;
        }
        for (i = 0; i < len; ++i) {
            if (!isdigit((unsigned char)id_text[i])) {
                snprintf(error, error_size, "编号必须是 6 位数字（首位不能为 0）。");
                return 0;
            }
        }
        id = strtol(id_text, NULL, 10);
        if (id < EMP_ID_MIN || id > EMP_ID_MAX) {
            snprintf(error, error_size, "编号必须在 100000～999999 之间。");
            return 0;
        }
        if (find_by_id(head, id) != NULL) {
            snprintf(error, error_size, "编号 %06ld 已存在，请更换编号。", id);
            return 0;
        }
        target->emp_id = id;
    }
    if (!extract_text_field(body, "name", target->name, sizeof target->name, 1,
                            NAME_MAX_COLS, "姓名", error, error_size)) return 0;
    if (!extract_text_field(body, "dept", target->dept, sizeof target->dept, 1,
                            DEPT_MAX_COLS, "部门", error, error_size)) return 0;
    if (!extract_text_field(body, "title", target->title, sizeof target->title, 1,
                            TITLE_MAX_COLS, "职务", error, error_size)) return 0;
    if (!extract_text_field(body, "remark", target->remark, sizeof target->remark, 0,
                            0, "备注", error, error_size)) return 0;
    if (!extract_money_field(body, "base_pay", &target->base_pay, "基本工资", error, error_size))
        return 0;
    if (!extract_money_field(body, "post_allow", &target->post_allow, "岗位津贴", error, error_size))
        return 0;
    if (!extract_money_field(body, "other_allow", &target->other_allow, "其他补贴", error, error_size))
        return 0;
    if (!extract_money_field(body, "bonus", &target->bonus, "奖金", error, error_size))
        return 0;
    calc_salary(target);
    if (!valid_active(target) || target->gross > 100000000.0 || target->net > 100000000.0) {
        snprintf(error, error_size, "应发或实发金额超出系统范围（最多 100000000 元）。");
        return 0;
    }
    return 1;
}

static void handle_record_create(socket_handle fd, const char *body)
{
    char error[256];
    Node *node;
    int was_dirty;
    if (cur_month <= 0) {
        send_json_error(fd, 400, "Bad Request", "请先打开或新建一个月份档案。");
        return;
    }
    node = calloc(1, sizeof *node);
    if (node == NULL) {
        send_json_error(fd, 500, "Internal Server Error", "内存不足。");
        return;
    }
    if (!apply_record_fields(body, node, 1, error, sizeof error)) {
        free(node);
        send_json_error(fd, 400, "Bad Request", error);
        return;
    }
    was_dirty = dirty;
    if (!append_node(node)) {
        free(node);
        send_json_error(fd, 400, "Bad Request", "编号重复或记录无效，未添加。");
        return;
    }
    dirty = 1;
    if (save_current() != 0) {
        if (node->prev != NULL) node->prev->next = NULL;
        else head = NULL;
        tail = node->prev;
        node->prev = node->next = NULL;
        if (count > 0) --count;
        dirty = was_dirty;
        free(node);
        send_json_error(fd, 500, "Internal Server Error", "保存失败，新增记录已撤销。");
        return;
    }
    send_state(fd);
}

static void handle_record_update(socket_handle fd, long id, const char *body)
{
    char error[256];
    Node *p = find_effective(head, id);
    Node copy, original;
    int was_dirty;
    if (cur_month <= 0) {
        send_json_error(fd, 400, "Bad Request", "请先打开或新建一个月份档案。");
        return;
    }
    if (p == NULL) {
        send_json_error(fd, 404, "Not Found", "未找到该编号的有效记录。");
        return;
    }
    original = *p;
    copy = *p;
    copy.prev = p->prev;
    copy.next = p->next;
    if (!apply_record_fields(body, &copy, 0, error, sizeof error)) {
        send_json_error(fd, 400, "Bad Request", error);
        return;
    }
    was_dirty = dirty;
    *p = copy;
    dirty = 1;
    if (save_current() != 0) {
        *p = original;
        dirty = was_dirty;
        send_json_error(fd, 500, "Internal Server Error", "保存失败，修改已撤销。");
        return;
    }
    send_state(fd);
}

static void handle_record_delete_logical(socket_handle fd, long id)
{
    Node *p = find_by_id(head, id);
    int was_dirty;
    if (cur_month <= 0) {
        send_json_error(fd, 400, "Bad Request", "请先打开或新建一个月份档案。");
        return;
    }
    if (p == NULL) {
        send_json_error(fd, 404, "Not Found", "未找到该编号的职工记录。");
        return;
    }
    if (p->deleted) {
        send_json_error(fd, 400, "Bad Request", "该记录已经处于逻辑删除状态。");
        return;
    }
    was_dirty = dirty;
    p->deleted = 1;
    dirty = 1;
    if (save_current() != 0) {
        p->deleted = 0;
        dirty = was_dirty;
        send_json_error(fd, 500, "Internal Server Error", "保存失败，删除已撤销。");
        return;
    }
    send_state(fd);
}

static void handle_record_restore(socket_handle fd, long id)
{
    Node *p = find_by_id(head, id);
    int was_dirty;
    if (cur_month <= 0) {
        send_json_error(fd, 400, "Bad Request", "请先打开或新建一个月份档案。");
        return;
    }
    if (p == NULL) {
        send_json_error(fd, 404, "Not Found", "未找到该编号的职工记录。");
        return;
    }
    if (!p->deleted) {
        send_json_error(fd, 400, "Bad Request", "该记录没有被逻辑删除。");
        return;
    }
    was_dirty = dirty;
    p->deleted = 0;
    dirty = 1;
    if (save_current() != 0) {
        p->deleted = 1;
        dirty = was_dirty;
        send_json_error(fd, 500, "Internal Server Error", "保存失败，恢复已撤销。");
        return;
    }
    send_state(fd);
}

static void handle_record_delete_permanent(socket_handle fd, long id)
{
    Node *p = find_by_id(head, id);
    Node *prev, *next;
    int was_dirty;
    if (cur_month <= 0) {
        send_json_error(fd, 400, "Bad Request", "请先打开或新建一个月份档案。");
        return;
    }
    if (p == NULL) {
        send_json_error(fd, 404, "Not Found", "未找到该编号的职工记录。");
        return;
    }
    if (!p->deleted) {
        send_json_error(fd, 400, "Bad Request", "请先逻辑删除记录，再执行永久删除。");
        return;
    }
    prev = p->prev;
    next = p->next;
    if (prev != NULL) prev->next = next;
    else head = next;
    if (next != NULL) next->prev = prev;
    else tail = prev;
    if (count > 0) --count;
    was_dirty = dirty;
    dirty = 1;
    if (save_current() != 0) {
        p->prev = prev;
        p->next = next;
        if (prev != NULL) prev->next = p;
        else head = p;
        if (next != NULL) next->prev = p;
        else tail = p;
        ++count;
        dirty = was_dirty;
        send_json_error(fd, 500, "Internal Server Error", "保存失败，永久删除已撤销。");
        return;
    }
    p->prev = p->next = NULL;
    free(p);
    send_state(fd);
}

static void handle_sort(socket_handle fd, const char *body)
{
    char field_text[32], desc_text[32];
    int field_found = 0, desc_found = 0;
    long field_value;
    char *end = NULL;
    int descending, was_dirty;
    long n, i;
    Node **order = NULL;
    Node *p;
    if (cur_month <= 0) {
        send_json_error(fd, 400, "Bad Request", "请先打开或新建一个月份档案。");
        return;
    }
    n = get_count();
    if (n == 0) {
        send_json_error(fd, 400, "Bad Request", "当前月份没有可排序的记录。");
        return;
    }
    json_get_scalar(body, "field", field_text, sizeof field_text, &field_found);
    json_get_scalar(body, "descending", desc_text, sizeof desc_text, &desc_found);
    if (!field_found) {
        send_json_error(fd, 400, "Bad Request", "缺少排序字段。");
        return;
    }
    field_value = strtol(field_text, &end, 10);
    if (end == field_text || *end != '\0' || field_value < 1 || field_value > 5) {
        send_json_error(fd, 400, "Bad Request", "排序字段无效。");
        return;
    }
    if (!desc_found) descending = 0;
    else if (strcmp(desc_text, "true") == 0 || strcmp(desc_text, "1") == 0) descending = 1;
    else if (strcmp(desc_text, "false") == 0 || strcmp(desc_text, "0") == 0) descending = 0;
    else {
        send_json_error(fd, 400, "Bad Request", "排序方向无效。");
        return;
    }
    order = malloc((size_t)n * sizeof *order);
    if (order == NULL) {
        send_json_error(fd, 500, "Internal Server Error", "内存不足，无法排序。");
        return;
    }
    i = 0;
    for (p = head; p != NULL && i < n; p = p->next) order[i++] = p;
    was_dirty = dirty;
    sort_nodes((int)field_value, descending);
    dirty = 1;
    if (save_current() != 0) {
        head = order[0];
        tail = order[n - 1];
        for (i = 0; i < n; ++i) {
            order[i]->prev = i > 0 ? order[i - 1] : NULL;
            order[i]->next = i + 1 < n ? order[i + 1] : NULL;
        }
        dirty = was_dirty;
        free(order);
        send_json_error(fd, 500, "Internal Server Error", "保存失败，排序顺序已恢复。");
        return;
    }
    free(order);
    send_state(fd);
}

static void handle_save(socket_handle fd)
{
    if (cur_month <= 0) {
        send_json_error(fd, 400, "Bad Request", "请先打开或新建一个月份档案。");
        return;
    }
    if (save_current() != 0) {
        send_json_error(fd, 500, "Internal Server Error", "保存失败，请检查目录写入权限或磁盘空间。");
        return;
    }
    send_state(fd);
}

/* ==================== 业务接口：跨月对比 ==================== */

static void append_compare_row_json(StrBuf *sb, int *first, const Node *a,
                                    const Node *early, const Node *late,
                                    int earlier_present, int later_present, int only_month)
{
    int both = early != NULL && late != NULL;
    if (!*first) sb_putc(sb, ',');
    *first = 0;
    sb_appendf(sb, "{\"emp_id\":%ld,\"id\":\"%06ld\",\"name\":", a->emp_id, a->emp_id);
    sb_json_string(sb, a->name);
    sb_append(sb, ",\"early_gross\":");
    sb_money_or_null(sb, earlier_present, earlier_present && early != NULL ? early->gross : 0.0);
    sb_append(sb, ",\"late_gross\":");
    sb_money_or_null(sb, later_present, later_present && late != NULL ? late->gross : 0.0);
    sb_append(sb, ",\"gross_diff\":");
    sb_money_or_null(sb, both, both ? money_from_cents(
        money_to_cents(late->gross) - money_to_cents(early->gross)) : 0.0);
    sb_append(sb, ",\"early_net\":");
    sb_money_or_null(sb, earlier_present, earlier_present && early != NULL ? early->net : 0.0);
    sb_append(sb, ",\"late_net\":");
    sb_money_or_null(sb, later_present, later_present && late != NULL ? late->net : 0.0);
    sb_append(sb, ",\"net_diff\":");
    sb_money_or_null(sb, both, both ? money_from_cents(
        money_to_cents(late->net) - money_to_cents(early->net)) : 0.0);
    sb_appendf(sb, ",\"only_month\":%d}", only_month);
}

static void handle_compare(socket_handle fd, const char *query)
{
    char value[32];
    char *end = NULL;
    long other;
    char file[64];
    Node *other_head = NULL, *other_tail = NULL;
    Node *scan, *a, *b;
    int i, rows = 0, first = 1;
    StrBuf sb;
    if (cur_month <= 0) {
        send_json_error(fd, 400, "Bad Request", "请先打开一个月份档案。");
        return;
    }
    if (!query_param_value(query, "other", value, sizeof value)) {
        send_json_error(fd, 400, "Bad Request", "请选择要对比的月份。");
        return;
    }
    other = strtol(value, &end, 10);
    if (end == value || *end != '\0' || other <= 0 || other > 999912) {
        send_json_error(fd, 400, "Bad Request", "对比月份参数无效。");
        return;
    }
    if ((int)other == cur_month) {
        send_json_error(fd, 400, "Bad Request", "不能选择当前月份进行对比。");
        return;
    }
    if (!month_filename((int)other, file, sizeof file) || !month_exists((int)other)) {
        send_json_error(fd, 404, "Not Found", "对比月份档案不存在。");
        return;
    }
    if (load_month(file, &other_head, &other_tail) != 0) {
        send_json_error(fd, 500, "Internal Server Error", "对比档案无法读取或格式无效。");
        free_list(other_head);
        return;
    }
    (void)other_tail;
    sb_init(&sb);
    sb_append(&sb, "{\"current\":");
    sb_appendf(&sb, "%d,\"other\":%ld,\"early\":", cur_month, other);
    sb_appendf(&sb, "%d,\"late\":%d,\"rows\":[", cur_month < (int)other ? cur_month : (int)other,
               cur_month < (int)other ? (int)other : cur_month);
    for (i = 0; i < 2; ++i) {
        scan = i == 0 ? head : other_head;
        for (a = scan; a != NULL; a = a->next) {
            int early_is_current;
            Node *early, *late;
            int early_present, late_present, only_month = 0;
            if (a->deleted) continue;
            b = find_effective(i == 0 ? other_head : head, a->emp_id);
            if (b == NULL) {
                int m = i == 0 ? cur_month : (int)other;
                early_is_current = i == 0 ? cur_month < (int)other : (int)other < cur_month;
                early = early_is_current ? a : NULL;
                late = early_is_current ? NULL : a;
                early_present = early_is_current;
                late_present = !early_is_current;
                only_month = m;
                append_compare_row_json(&sb, &first, a, early, late,
                                        early_present, late_present, only_month);
                ++rows;
                continue;
            }
            if (i == 1) continue;
            early_is_current = cur_month < (int)other;
            early = early_is_current ? a : b;
            late = early_is_current ? b : a;
            append_compare_row_json(&sb, &first, a, early, late, 1, 1, 0);
            ++rows;
        }
    }
    free_list(other_head);
    sb_append(&sb, "],\"summary\":");
    {
        char summary[256];
        if (rows == 0) {
            snprintf(summary, sizeof summary,
                     "没有可对比的有效记录；较早月份在左，差值 = 较晚月份 - 较早月份。");
        } else {
            snprintf(summary, sizeof summary,
                     "本月 %04d-%02d 对比 %04d-%02d，共 %d 条；较早月份在左，差值 = 较晚 - 较早。",
                     cur_month / 100, cur_month % 100, (int)other / 100, (int)other % 100, rows);
        }
        sb_json_string(&sb, summary);
    }
    sb_putc(&sb, '}');
    send_json_buffer(fd, 200, "OK", &sb);
    sb_free(&sb);
}

/* ==================== 业务接口：导出报表 ==================== */

static void handle_export(socket_handle fd, const char *query)
{
    char type[32];
    int summary = 1;
    char base[64];
    char temp[96];
    char filename[96];
    char disposition[192];
    FILE *file;
    long size;
    char *data;
    if (cur_month <= 0) {
        send_json_error(fd, 400, "Bad Request", "请先打开一个月份档案。");
        return;
    }
    if (query_param_value(query, "type", type, sizeof type)) {
        if (strcmp(type, "payslip") == 0) summary = 0;
        else if (strcmp(type, "summary") != 0) {
            send_json_error(fd, 400, "Bad Request", "导出类型无效。");
            return;
        }
    }
    if (!month_filename(cur_month, base, sizeof base)) {
        send_json_error(fd, 500, "Internal Server Error", "无法确定月份档案路径。");
        return;
    }
    if (snprintf(temp, sizeof temp, "%s.export", base) >= (int)sizeof temp) {
        send_json_error(fd, 500, "Internal Server Error", "临时文件路径过长。");
        return;
    }
    if (print_reports(temp, summary) != 0) {
        send_json_error(fd, 500, "Internal Server Error", "生成报表失败，请检查目录写入权限。");
        return;
    }
    file = fopen(temp, "rb");
    if (file == NULL) {
        remove(temp);
        send_json_error(fd, 500, "Internal Server Error", "无法读取导出的报表。");
        return;
    }
    if (fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < 0) {
        fclose(file);
        remove(temp);
        send_json_error(fd, 500, "Internal Server Error", "无法读取导出的报表。");
        return;
    }
    rewind(file);
    data = malloc((size_t)size + 1);
    if (data == NULL) {
        fclose(file);
        remove(temp);
        send_json_error(fd, 500, "Internal Server Error", "内存不足。");
        return;
    }
    if (size > 0 && fread(data, 1, (size_t)size, file) != (size_t)size) {
        free(data);
        fclose(file);
        remove(temp);
        send_json_error(fd, 500, "Internal Server Error", "读取导出的报表失败。");
        return;
    }
    fclose(file);
    remove(temp);
    data[size] = '\0';
    snprintf(filename, sizeof filename, "salary_%04d%02d_%s.txt",
             cur_month / 100, cur_month % 100, summary ? "report" : "payslip");
    snprintf(disposition, sizeof disposition,
             "Content-Disposition: attachment; filename=\"%s\"\r\n", filename);
    send_response(fd, 200, "OK", "text/plain; charset=utf-8", data, (size_t)size, disposition);
    free(data);
}

/* ==================== HTTP 请求解析与路由 ==================== */

static int query_param_value(const char *query, const char *key, char *out, size_t out_size)
{
    size_t key_len = strlen(key);
    const char *p = query;
    if (out == NULL || out_size == 0) return 0;
    out[0] = '\0';
    if (p == NULL) return 0;
    while (*p != '\0') {
        const char *end = strchr(p, '&');
        size_t seg_len = end != NULL ? (size_t)(end - p) : strlen(p);
        if (seg_len > key_len && strncmp(p, key, key_len) == 0 && p[key_len] == '=') {
            size_t pos = 0, i = key_len + 1;
            while (i < seg_len) {
                char ch = p[i++];
                if (ch == '+') ch = ' ';
                else if (ch == '%' && i + 1 < seg_len
                         && isxdigit((unsigned char)p[i]) && isxdigit((unsigned char)p[i + 1])) {
                    char hex[3] = { p[i], p[i + 1], '\0' };
                    ch = (char)strtol(hex, NULL, 16);
                    i += 2;
                }
                if (pos + 1 < out_size) out[pos++] = ch;
                else return 0;
            }
            out[pos] = '\0';
            return 1;
        }
        p = end != NULL ? end + 1 : NULL;
    }
    return 0;
}

static int starts_with_ci(const char *text, const char *prefix)
{
    while (*prefix != '\0') {
        if (tolower((unsigned char)*text) != tolower((unsigned char)*prefix)) return 0;
        ++text;
        ++prefix;
    }
    return 1;
}

static long header_content_length(const char *head)
{
    const char *line = strstr(head, "\r\n");
    if (line == NULL) return 0;
    line += 2;
    while (*line != '\0') {
        const char *eol = strstr(line, "\r\n");
        if (eol == NULL) break;
        if (starts_with_ci(line, "Content-Length:")) {
            return strtol(line + 15, NULL, 10);
        }
        line = eol + 2;
    }
    return 0;
}

static size_t find_header_end(const char *data, size_t len)
{
    size_t i;
    for (i = 3; i < len; ++i) {
        if (data[i - 3] == '\r' && data[i - 2] == '\n'
            && data[i - 1] == '\r' && data[i] == '\n') return i + 1;
    }
    return 0;
}

static void handle_api(socket_handle fd, const char *method, const char *path,
                       const char *query, const char *body)
{
    long id;
    int consumed = 0;
    if (strcmp(path, "/api/state") == 0) {
        if (strcmp(method, "GET") != 0) {
            send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
            return;
        }
        handle_state_get(fd, query);
        return;
    }
    if (strcmp(path, "/api/months") == 0) {
        if (strcmp(method, "POST") != 0) {
            send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
            return;
        }
        handle_month_create(fd, body);
        return;
    }
    if (strcmp(path, "/api/records") == 0) {
        if (strcmp(method, "POST") != 0) {
            send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
            return;
        }
        handle_record_create(fd, body);
        return;
    }
    if (strcmp(path, "/api/sort") == 0) {
        if (strcmp(method, "POST") != 0) {
            send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
            return;
        }
        handle_sort(fd, body);
        return;
    }
    if (strcmp(path, "/api/save") == 0) {
        if (strcmp(method, "POST") != 0) {
            send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
            return;
        }
        handle_save(fd);
        return;
    }
    if (strcmp(path, "/api/compare") == 0) {
        if (strcmp(method, "GET") != 0) {
            send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
            return;
        }
        handle_compare(fd, query);
        return;
    }
    if (strcmp(path, "/api/export") == 0) {
        if (strcmp(method, "GET") != 0) {
            send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
            return;
        }
        handle_export(fd, query);
        return;
    }
    if (sscanf(path, "/api/records/%ld%n", &id, &consumed) == 1) {
        const char *rest = path + consumed;
        if (*rest == '\0') {
            if (strcmp(method, "PUT") == 0 || strcmp(method, "PATCH") == 0) {
                handle_record_update(fd, id, body);
                return;
            }
            if (strcmp(method, "DELETE") == 0) {
                handle_record_delete_permanent(fd, id);
                return;
            }
            send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
            return;
        }
        if (strcmp(rest, "/delete") == 0) {
            if (strcmp(method, "POST") != 0) {
                send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
                return;
            }
            handle_record_delete_logical(fd, id);
            return;
        }
        if (strcmp(rest, "/restore") == 0) {
            if (strcmp(method, "POST") != 0) {
                send_json_error(fd, 405, "Method Not Allowed", "请求方法不支持。");
                return;
            }
            handle_record_restore(fd, id);
            return;
        }
    }
    send_json_error(fd, 404, "Not Found", "接口不存在。");
}

static void handle_client(socket_handle client)
{
    char *buf = NULL;
    size_t cap = MAX_HEADER_BYTES;
    size_t len = 0;
    size_t header_end = 0;
    long content_length = 0;
    size_t total;
    char *head = NULL;
    char method[16], target[2048], path[2048], query[2048];
    char *question;
    const char *body;

    buf = malloc(cap + 1);
    if (buf == NULL) {
        close_socket(client);
        return;
    }
    while (len < cap) {
#ifdef _WIN32
        int got = recv(client, buf + len, (int)(cap - len), 0);
#else
        ssize_t got = recv(client, buf + len, cap - len, 0);
#endif
        if (got <= 0) break;
        len += (size_t)got;
        header_end = find_header_end(buf, len);
        if (header_end > 0) break;
    }
    if (header_end == 0) {
        send_json_error(client, 400, "Bad Request", "请求格式无效。");
        free(buf);
        close_socket(client);
        return;
    }
    head = malloc(header_end + 1);
    if (head == NULL) {
        send_json_error(client, 500, "Internal Server Error", "内存不足。");
        free(buf);
        close_socket(client);
        return;
    }
    memcpy(head, buf, header_end);
    head[header_end] = '\0';
    if (sscanf(head, "%15s %2047s", method, target) != 2) {
        send_json_error(client, 400, "Bad Request", "请求行无效。");
        goto done;
    }
    content_length = header_content_length(head);
    if (content_length < 0 || content_length > MAX_BODY_BYTES) {
        send_json_error(client, 413, "Payload Too Large", "请求内容过大。");
        goto done;
    }
    total = header_end + (size_t)content_length;
    if (total + 1 > cap) {
        char *grown = realloc(buf, total + 1);
        if (grown == NULL) {
            send_json_error(client, 500, "Internal Server Error", "内存不足。");
            goto done;
        }
        buf = grown;
        cap = total + 1;
    }
    while (len < total) {
#ifdef _WIN32
        int got = recv(client, buf + len, (int)(total - len), 0);
#else
        ssize_t got = recv(client, buf + len, total - len, 0);
#endif
        if (got <= 0) break;
        len += (size_t)got;
    }
    if (len < total) {
        send_json_error(client, 400, "Bad Request", "请求内容不完整。");
        goto done;
    }
    buf[total] = '\0';
    body = buf + header_end;

    question = strchr(target, '?');
    if (question != NULL) {
        size_t path_len = (size_t)(question - target);
        if (path_len >= sizeof path) path_len = sizeof path - 1;
        memcpy(path, target, path_len);
        path[path_len] = '\0';
        snprintf(query, sizeof query, "%s", question + 1);
    } else {
        snprintf(path, sizeof path, "%s", target);
        query[0] = '\0';
    }

    if (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0) {
        send_file(client, "index.html", "text/html; charset=utf-8");
    } else if (strcmp(path, "/styles.css") == 0) {
        send_file(client, "styles.css", "text/css; charset=utf-8");
    } else if (strcmp(path, "/app.js") == 0) {
        send_file(client, "app.js", "application/javascript; charset=utf-8");
    } else if (strcmp(path, "/favicon.ico") == 0) {
        send_response(client, 204, "No Content", "image/x-icon", "", 0, NULL);
    } else if (strcmp(path, "/api/state") == 0 || strncmp(path, "/api/", 5) == 0) {
        if (strcmp(method, "GET") != 0 && strcmp(method, "POST") != 0
            && strcmp(method, "PUT") != 0 && strcmp(method, "PATCH") != 0
            && strcmp(method, "DELETE") != 0) {
            send_json_error(client, 405, "Method Not Allowed", "请求方法不支持。");
        } else {
            handle_api(client, method, path, query, body);
        }
    } else {
        send_json_error(client, 404, "Not Found", "页面不存在。");
    }

done:
    free(head);
    free(buf);
    close_socket(client);
}

static void open_browser(int port)
{
    char command[256];
    const char *skip = getenv("SALARY_NO_BROWSER");
    if (skip != NULL && skip[0] != '\0' && strcmp(skip, "0") != 0) return;
#ifdef _WIN32
    snprintf(command, sizeof command,
             "start \"\" \"http://127.0.0.1:%d\" >nul 2>nul", port);
#elif defined(__APPLE__)
    snprintf(command, sizeof command,
             "open \"http://127.0.0.1:%d\" >/dev/null 2>&1 &", port);
#else
    snprintf(command, sizeof command,
             "xdg-open \"http://127.0.0.1:%d\" >/dev/null 2>&1 &", port);
#endif
    if (system(command) == -1) { /* 浏览器打开失败不影响服务 */ }
}

int main(int argc, char **argv)
{
    int port = 8080;
    int months[120];
    int n;
    socket_handle server;
    int yes = 1;
    struct sockaddr_in address;

    if (argc > 1) {
        if (sscanf(argv[1], "%d", &port) != 1 || port < 1 || port > 65535) {
            fprintf(stderr, "端口无效：%s（有效范围 1～65535）\n", argv[1]);
            return 1;
        }
    }
#ifdef _WIN32
    {
        WSADATA data;
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            fprintf(stderr, "Winsock 初始化失败。\n");
            return 1;
        }
    }
#else
    signal(SIGPIPE, SIG_IGN);
#endif

    init_data_dir();
    n = list_month_archives(months, 120);
    if (n > 0) (void)open_period(months[n - 1]);

    server = socket(AF_INET, SOCK_STREAM, 0);
    if (server == INVALID_SOCKET_HANDLE) {
        fprintf(stderr, "无法创建监听套接字。\n");
        return 1;
    }
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, (const char *)&yes, (socklen_t)sizeof yes);
    memset(&address, 0, sizeof address);
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(0x7f000001UL);
    address.sin_port = htons((unsigned short)port);
    if (bind(server, (struct sockaddr *)&address, sizeof address) != 0) {
        fprintf(stderr, "无法监听端口 %d：%s\n", port, strerror(errno));
        close_socket(server);
        return 1;
    }
    if (listen(server, 16) != 0) {
        fprintf(stderr, "listen 失败：%s\n", strerror(errno));
        close_socket(server);
        return 1;
    }
    printf("企业员工薪资管理系统 Web 版已启动。\n");
    printf("请用浏览器访问：http://127.0.0.1:%d\n", port);
    printf("按 Ctrl+C 停止服务。\n");
    fflush(stdout);
    open_browser(port);

    for (;;) {
        struct sockaddr_in client_address;
        socklen_t client_len = (socklen_t)sizeof client_address;
        socket_handle client;
#ifdef _WIN32
        int client_len_int = client_len;
        client = accept(server, (struct sockaddr *)&client_address, &client_len_int);
#else
        client = accept(server, (struct sockaddr *)&client_address, &client_len);
#endif
        if (client == INVALID_SOCKET_HANDLE) {
#ifndef _WIN32
            if (errno == EINTR) continue;
#endif
            break;
        }
        handle_client(client);
    }
    close_socket(server);
#ifdef _WIN32
    WSACleanup();
#endif
    free_list(head);
    head = tail = NULL;
    return 0;
}
