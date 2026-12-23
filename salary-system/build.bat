@echo off
setlocal
cd /d "%~dp0"
set SRCS=
for %%f in (*.c) do (
    if not defined SRCS (
        set "SRCS=%%f"
    ) else (
        call set "SRCS=%%SRCS%% %%f"
    )
)
gcc -std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic -O2 -o salary.exe %SRCS% -lm
if errorlevel 1 (
    echo 编译失败，请检查 GCC/MinGW 是否已安装并加入 PATH。
    pause
    exit /b 1
)
echo 编译完成：%CD%\salary.exe
pause
