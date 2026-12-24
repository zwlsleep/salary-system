#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
CC="${CC:-cc}"
CFLAGS="-std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic -O2"
LIBS="calc.c storage.c employee.c month.c report.c ui.c menu.c"
if [ "${1:-}" = "web" ]; then
    EXTRA_LIBS=""
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*) EXTRA_LIBS="-lws2_32" ;;
    esac
    "$CC" $CFLAGS -o salary-web web_main.c $LIBS $EXTRA_LIBS -lm
    echo "编译完成：$(pwd)/salary-web"
    echo "运行：./salary-web（默认 http://127.0.0.1:8080）"
    exit 0
fi
"$CC" $CFLAGS -o salary main.c $LIBS -lm
echo "编译完成：$(pwd)/salary"
