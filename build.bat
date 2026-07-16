@echo off
REM JO-Radvora 直接编译脚本（无需 CMake）
REM 使用 VS2026 Developer Command Prompt 或 vcvarsall.bat 后执行本脚本

REM 检测 cl.exe
where cl >nul 2>nul
if errorlevel 1 (
    echo [ERROR] cl.exe not found. Please run this from "Developer Command Prompt for VS"
    echo         or run: "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat" x64
    pause
    exit /b 1
)

REM raylib 路径：优先读环境变量 RAYLIB_DIR，未设置则回退到工作区内置 third_party\raylib
if defined RAYLIB_DIR (
    set RAYLIB_INC=%RAYLIB_DIR%\include
    set RAYLIB_LIB=%RAYLIB_DIR%\lib\raylib.lib
) else (
    set RAYLIB_INC=third_party\raylib\include
    set RAYLIB_LIB=third_party\raylib\lib\raylib.lib
)

REM 编译参数
set INCLUDES=/I"src" /I"%RAYLIB_INC%"
set LIBS="%RAYLIB_LIB%" winmm.lib gdi32.lib opengl32.lib user32.lib shell32.lib
set SOURCES=src\main.cpp src\core\GameLoop.cpp src\core\GameState.cpp src\math\SinTable.cpp src\physics\Collision.cpp
set OUT=build\JO-Radvora.exe

REM 创建输出目录
if not exist build mkdir build

echo Compiling JO-Radvora...
cl /std:c++17 /EHsc /O2 /W3 /fp:strict /utf-8 %INCLUDES% %SOURCES% /Fe:%OUT% /link %LIBS%

if errorlevel 1 (
    echo [FAILED] Compilation failed.
    pause
    exit /b 1
)

echo.
echo [SUCCESS] Build complete: %OUT%
echo Run: build\JO-Radvora.exe
pause
