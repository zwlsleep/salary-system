@echo off
setlocal
cd /d "%~dp0"
title Salary Management Web

if not exist "web\index.html" (
    echo [ERROR] web\index.html not found.
    echo Keep this file in the same folder as the web folder.
    pause
    exit /b 1
)

if exist "salary-web.exe" goto run

where gcc >nul 2>nul
if errorlevel 1 goto no_compiler

echo Building salary-web.exe ...
gcc -std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic -O2 -o salary-web.exe web_main.c calc.c storage.c employee.c month.c report.c ui.c menu.c -lws2_32 -lm
if errorlevel 1 (
    echo Build failed. Please check GCC/MinGW installation.
    pause
    exit /b 1
)
goto run

:no_compiler
echo salary-web.exe not found and GCC is not available.
echo Install MinGW-w64 (MSYS2 or WinLibs) and add its bin folder to PATH,
echo or copy salary-web.exe and the web folder from a PC where it was built.
pause
exit /b 1

:run
echo Starting salary management web version...
echo Open http://127.0.0.1:8080 in your browser.
echo Close this window or press Ctrl+C to stop.
salary-web.exe %*
if errorlevel 1 (
    echo Server exited with an error. If port 8080 is busy, run: salary-web.exe 8081
    pause
)
