#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
CC="${CC:-cc}"
"$CC" -std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic -O2 -o salary *.c -lm
echo "编译完成：$(pwd)/salary"
