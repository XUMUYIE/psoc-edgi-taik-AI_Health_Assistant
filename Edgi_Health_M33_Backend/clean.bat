@echo off
setlocal

set "ROOT=%~dp0"

echo Cleaning generated files under:
echo %ROOT%
echo.

call :remove_dir "build"
call :remove_dir "Debug"
call :remove_dir "__pycache__"

call :remove_file ".sconsign.dblite"
call :remove_file "rt-thread.elf"
call :remove_file "rtthread.hex"
call :remove_file "rtthread.map"
call :remove_file "rtconfig.pyc"

echo.
echo Clean finished.
exit /b 0

:remove_dir
if exist "%ROOT%%~1" (
    echo [DIR ] %~1
    rmdir /s /q "%ROOT%%~1"
)
exit /b 0

:remove_file
if exist "%ROOT%%~1" (
    echo [FILE] %~1
    del /q "%ROOT%%~1"
)
exit /b 0
