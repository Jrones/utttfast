@echo off
cd /d "%~dp0"
if not exist bin\uttt.exe (
    echo No uttt.exe yet, run .\build first
    exit /b 1
)

bin\uttt.exe %*
set code=%errorlevel%
if %code%==0 exit /b 0

echo.
if %code%==-1073741819 (
    echo [CRASH] access violation: bad index or pointer
) else if %code%==-1073741571 (
    echo [CRASH] stack overflow: runaway recursion or huge local array
) else if %code%==-1073741676 (
    echo [CRASH] integer divide by zero
) else if %code%==-1073740940 (
    echo [CRASH] heap corruption: wrote past allocated memory
) else if %code% lss 0 (
    echo [CRASH] code %code%
) else (
    echo [exit] code %code%
)
exit /b %code%