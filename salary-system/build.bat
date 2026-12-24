@echo off
setlocal
cd /d "%~dp0"
set "SRCS=main.c calc.c storage.c employee.c month.c report.c ui.c menu.c"
gcc -std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic -O2 -o salary.exe %SRCS% -lm
if errorlevel 1 (
    echo Build failed. Please check that GCC/MinGW is installed and in PATH.
    pause
    exit /b 1
)
echo Build succeeded: %CD%\salary.exe
pause
