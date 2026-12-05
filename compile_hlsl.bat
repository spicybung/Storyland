@echo off
setlocal
set "BUILD_DIR=%~1"
if not defined BUILD_DIR set "BUILD_DIR=%~dp0build-msvc"
set "OUTPUT_DIR=%~2"
if not defined OUTPUT_DIR set "OUTPUT_DIR=%~dp0src\shaders\directx9"

if not exist "%BUILD_DIR%\CMakeCache.txt" (
    echo Configure Storyland with build_msvc.bat first, or pass the build directory as argument 1.
    exit /b 1
)
where cmake.exe >nul 2>nul
if errorlevel 1 (
    echo CMake was not found on PATH.
    exit /b 1
)

cmake --build "%BUILD_DIR%" --config Release --target storyland_compile_hlsl
if errorlevel 1 exit /b 1
set "COMPILER=%BUILD_DIR%\Release\storyland_compile_hlsl.exe"
if not exist "%COMPILER%" set "COMPILER=%BUILD_DIR%\storyland_compile_hlsl.exe"
if not exist "%COMPILER%" (
    echo Shader compiler executable was not produced in the build directory.
    exit /b 1
)
"%COMPILER%" "%OUTPUT_DIR%"
exit /b %ERRORLEVEL%
