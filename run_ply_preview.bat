@echo off
rem Build and run Yubeen's ply / swatch preview (ply_preview.cpp) on Windows.
rem Uses the Visual Studio C++ build tools and the GLFW bundled in knit_swatch\include + knit_swatch\lib.
rem Extra arguments are passed through, e.g.  run_ply_preview.bat --check
setlocal
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VS=%%i"
if not defined VS (echo Visual Studio C++ build tools not found. & exit /b 1)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist build\ply_preview mkdir build\ply_preview
cl /nologo /std:c++17 /EHsc /O2 /MD /utf-8 /I knit_swatch\include ply_preview.cpp ^
   /Fo:build\ply_preview\ /Fe:build\ply_preview\ply_preview.exe ^
   /link /LIBPATH:knit_swatch\lib glfw3.lib opengl32.lib gdi32.lib user32.lib shell32.lib >build\ply_preview\build.log
if errorlevel 1 (type build\ply_preview\build.log & exit /b 1)
build\ply_preview\ply_preview.exe %*
