@echo off
setlocal EnableDelayedExpansion

chcp 65001 >nul

rem Build TestHost + FateInjectorTestDLL for ARMv7 using the same llvm-mingw toolchain.
rem Read the compiler path from the main build scripts' configuration.

set "ROOT_DIR=%~dp0.."
if "%ROOT_DIR:~-1%"=="\" set "ROOT_DIR=%ROOT_DIR:~0,-1%"

set "CFG_FILE=%ROOT_DIR%\scripts\llvm-path.txt"
set "READ_CFG=%CFG_FILE%"
if not exist "%READ_CFG%" set "READ_CFG=%ROOT_DIR%\llvm-path.txt"
if not defined LLVM_MINGW_ROOT if exist "%READ_CFG%" (
    rem Read single-line file without keeping trailing CR/LF.
    for /f "usebackq delims=" %%A in ("%READ_CFG%") do (
        set "LLVM_MINGW_ROOT=%%A"
    )
    set "LLVM_MINGW_ROOT=!LLVM_MINGW_ROOT:"=!"
)

if not defined LLVM_MINGW_ROOT (
    set /p "LLVM_MINGW_ROOT=Enter LLVM-MINGW root (e.g. C:\llvm-mingw): "
    set "LLVM_MINGW_ROOT=!LLVM_MINGW_ROOT:"=!"
    echo !LLVM_MINGW_ROOT!>"%CFG_FILE%"
)

set "TOOLCHAIN_FILE=%ROOT_DIR%\cmake\toolchains\armv7-windows-mingw.cmake"
set "BUILD_DIR=%~dp0build-arm32"
set "TOOLCHAIN_FILE=%TOOLCHAIN_FILE:"=%"
set "BUILD_DIR=%BUILD_DIR:"=%"

rem Normalize paths to avoid stray trailing characters/quotes from cmd parsing.
for %%A in ("%~dp0.") do set "SRC_DIR=%%~fA"
for %%A in ("%BUILD_DIR%.") do set "BUILD_DIR=%%~fA"

where ninja >nul 2>nul
if errorlevel 1 (
    echo [ERROR] Ninja not found in PATH.
    exit /b 1
)

rem Validate toolchain contents (don't crash: re-prompt if wrong).
:ENSURE_TOOLCHAIN
set "CLANG_C_EXE=%LLVM_MINGW_ROOT%\bin\armv7-w64-mingw32-clang.exe"
set "CLANG_CXX_EXE=%LLVM_MINGW_ROOT%\bin\armv7-w64-mingw32-clang++.exe"
set "WINDRES_EXE=%LLVM_MINGW_ROOT%\bin\armv7-w64-mingw32-windres.exe"

if exist "%CLANG_C_EXE%" if exist "%CLANG_CXX_EXE%" if exist "%WINDRES_EXE%" (
    goto TOOLCHAIN_OK
)

echo [ERROR] Invalid LLVM-MINGW root.
echo         Need:
echo           "%CLANG_C_EXE%"
echo           "%CLANG_CXX_EXE%"
echo           "%WINDRES_EXE%"
echo.

set "LLVM_MINGW_ROOT="
set /p "LLVM_MINGW_ROOT=Enter correct LLVM-MINGW root (e.g. C:\llvm-mingw): "
set "LLVM_MINGW_ROOT=!LLVM_MINGW_ROOT:"=!"
echo !LLVM_MINGW_ROOT!>"%CFG_FILE%"
goto ENSURE_TOOLCHAIN

:TOOLCHAIN_OK

echo LLVM-MINGW root: "%LLVM_MINGW_ROOT%"
echo Test build dir: "%BUILD_DIR%"

rem Use single-line cmake invocation to avoid cmd line-continuation issues.
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
cmake -G "Ninja" -S "%SRC_DIR%" -B "%BUILD_DIR%" -DCMAKE_TOOLCHAIN_FILE="%TOOLCHAIN_FILE%" -DLLVM_MINGW_ROOT="%LLVM_MINGW_ROOT%" -DCMAKE_BUILD_TYPE=Release

if errorlevel 1 (
    echo [ERROR] CMake configure failed.
    exit /b 1
)

cmake --build "%BUILD_DIR%" --parallel 1
if errorlevel 1 (
    echo [ERROR] Build failed.
    exit /b 1
)

rem Copy artifacts into Test folder with ARM32 suffix.
if exist "%BUILD_DIR%\out\TestHost.exe" copy /Y "%BUILD_DIR%\out\TestHost.exe" "%~dp0TestHost_ARM32.exe" >nul

set "DLL_SRC="
if exist "%BUILD_DIR%\out\FateInjectorTestDLL.dll" set "DLL_SRC=%BUILD_DIR%\out\FateInjectorTestDLL.dll"
if "%DLL_SRC%"=="" if exist "%BUILD_DIR%\out\libFateInjectorTestDLL.dll" set "DLL_SRC=%BUILD_DIR%\out\libFateInjectorTestDLL.dll"
if "%DLL_SRC%"=="" (
    for %%F in ("%BUILD_DIR%\out\*.dll") do set "DLL_SRC=%%~fF"
)
if not "%DLL_SRC%"=="" copy /Y "%DLL_SRC%" "%~dp0FateInjectorTestDLL_ARM32.dll" >nul

echo [OK] Built:
echo   %~dp0TestHost_ARM32.exe
echo   %~dp0FateInjectorTestDLL_ARM32.dll

endlocal

