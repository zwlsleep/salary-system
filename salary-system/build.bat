@echo off
setlocal
cd /d "%~dp0"
where gcc >nul 2>nul
if errorlevel 1 (
    echo GCC was not found in PATH.
    echo Install MinGW-w64 (for example MSYS2 or WinLibs) and add its bin folder to PATH,
    echo or compile with Dev-C++.
    echo If you only need to run the program, copy salary.exe or salary-web.exe built on another Windows PC.
    pause
    exit /b 1
)
if /i "%~1"=="web" goto build_web
set "SRCS=main.c calc.c storage.c employee.c month.c report.c ui.c menu.c"
set "OUT=salary.exe"
set "EXTRA="
set "RUNLINE=salary.exe"
goto compile
:build_web
set "SRCS=web_main.c calc.c storage.c employee.c month.c report.c ui.c menu.c"
set "OUT=salary-web.exe"
set "EXTRA=-lws2_32"
set "RUNLINE=salary-web.exe  (then open http://127.0.0.1:8080)"
:compile
gcc -std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic -O2 -o "%OUT%" %SRCS% %EXTRA% -lm
if errorlevel 1 (
    echo Build failed. Please check that GCC/MinGW is installed and in PATH.
    pause
    exit /b 1
)
echo Build succeeded: %CD%\%OUT%
echo Run: %RUNLINE%
pause
