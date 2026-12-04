@echo off
chcp 65001 >nul
setlocal

:: Chuyen ve thu muc goc du an (noi chua CMakeLists.txt)
cd /d "%~dp0"

:: Doi cho khop voi ten trong add_executable(...) o CMakeLists.txt
set "BUILD_DIR=build"
set "APP_NAME=pfm"

:: Kiem tra CMake
where cmake >nul 2>nul
if %errorlevel% neq 0 (
    echo [LOI] Khong tim thay CMake trong PATH.
    pause
    exit /b 1
)

:: 1. Cau hinh CMake
if not exist "%BUILD_DIR%\CMakeCache.txt" (
    where mingw32-make >nul 2>nul
    if not errorlevel 1 (
        cmake -S . -B "%BUILD_DIR%" -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
    ) else (
        cmake -S . -B "%BUILD_DIR%"
    )
) else (
    cmake -S . -B "%BUILD_DIR%"
)

if %errorlevel% neq 0 (
    echo [LOI] Cau hinh CMake that bai!
    pause
    exit /b 1
)

:: 2. Bien dich du an
cmake --build "%BUILD_DIR%" --config Release --parallel
if %errorlevel% neq 0 (
    echo [LOI] Bien dich that bai!
    pause
    exit /b 1
)

:: 3. Tim va chay file thuc thi (ho tro ca MinGW va Visual Studio)
set "EXE_PATH="
if exist "%BUILD_DIR%\%APP_NAME%.exe" set "EXE_PATH=%BUILD_DIR%\%APP_NAME%.exe"
if not defined EXE_PATH if exist "%BUILD_DIR%\Release\%APP_NAME%.exe" set "EXE_PATH=%BUILD_DIR%\Release\%APP_NAME%.exe"
if not defined EXE_PATH if exist "%BUILD_DIR%\Debug\%APP_NAME%.exe" set "EXE_PATH=%BUILD_DIR%\Debug\%APP_NAME%.exe"

if not defined EXE_PATH (
    echo [LOI] Khong tim thay "%APP_NAME%.exe" trong "%BUILD_DIR%".
    echo Kiem tra lai ten target trong CMakeLists.txt.
    pause
    exit /b 1
)

echo.
"%EXE_PATH%"

echo.
pause