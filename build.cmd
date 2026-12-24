@echo off
setlocal
cd /d "%~dp0"

for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath') do set "VS=%%i"
if not defined VS set "VS=%ProgramFiles%\Microsoft Visual Studio\18\Community"
call "%VS%\Common7\Tools\VsDevCmd.bat" -arch=%1 -host_arch=x64 || exit /b 1
set "opt=/nologo /utf-8 /std:c++17 /EHsc /O2 /MT"
cl %opt% test.cpp /Fe:test-%1.exe || exit /b 1
test-%1.exe || exit /b 1
rc /nologo app.rc || exit /b 1
if exist app.cpp cl %opt% app.cpp app.res user32.lib gdi32.lib comdlg32.lib /Fe:SeedDesk-%1.exe /link /subsystem:windows


