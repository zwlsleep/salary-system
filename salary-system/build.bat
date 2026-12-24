@echo off
setlocal
cd /d "%~dp0"
where gcc >nul 2>nul
if errorlevel 1 (
    echo GCC was not found in PATH.
    echo Install MinGW-w64 (for example MSYS2 or WinLibs) and add its bin folder to PATH,
    echo or compile with Dev-C++.
    echo If you only need to run the program, copy salary.exe built on another Windows PC.
    pause
    exit /b 1
)
set "SRCS=main.c calc.c storage.c employee.c month.c report.c ui.c menu.c"
gcc -std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic -O2 -o salary.exe %SRCS% -lm
if errorlevel 1 (
    echo Build failed. Please check that GCC/MinGW is installed and in PATH.
    pause
    exit /b 1
)
echo Build succeeded: %CD%\salary.exe
pause
