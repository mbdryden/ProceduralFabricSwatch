@echo off
rem Build (Release) and run the knit swatch viewer with Yubeen's plied yarn on Windows.
rem   Y: plied yarn / plain tube   F: fuzz   Up/Down: pattern   P: screenshot   W: wireframe
rem Extra arguments are passed through, e.g.  run_knit_swatch.bat patterns/diamond.txt
setlocal
cd /d "%~dp0knit_swatch"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VS=%%i"
if not defined VS (echo Visual Studio C++ build tools not found. & exit /b 1)
set "TOOLSET="
if exist "%VS%\MSBuild\Microsoft\VC\v170\Platforms\x64\PlatformToolsets\v143" if not exist "%VS%\MSBuild\Microsoft\VC\v180\Platforms\x64\PlatformToolsets\v145" set "TOOLSET=/p:PlatformToolset=v143"
"%VS%\MSBuild\Current\Bin\amd64\MSBuild.exe" knit_swatch.sln /p:Configuration=Release /p:Platform=x64 %TOOLSET% /m /v:minimal /nologo || exit /b 1
x64\Release\knit_swatch.exe %*
