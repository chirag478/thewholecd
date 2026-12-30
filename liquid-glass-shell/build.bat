@echo off
rem Build with Visual Studio 2019 or later. Run from an "x64 Native Tools Command Prompt".
setlocal
cd /d "%~dp0"
if not exist build mkdir build
rc /nologo /I res /fo build\app.res res\app.rc || exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /utf-8 /W3 /MT /DUNICODE /D_UNICODE /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Fobuild\ /Febuild\LiquidGlassShell.exe ^
  src\*.cpp build\app.res /link /SUBSYSTEM:WINDOWS /MANIFEST:NO ^
  d3d11.lib dxgi.lib d2d1.lib dwrite.lib dcomp.lib d3dcompiler.lib windowscodecs.lib dwmapi.lib shell32.lib shlwapi.lib propsys.lib ^
  ole32.lib oleaut32.lib uuid.lib wbemuuid.lib wininet.lib version.lib winmm.lib gdi32.lib user32.lib advapi32.lib || exit /b 1
echo Built build\LiquidGlassShell.exe
