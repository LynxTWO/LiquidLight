@echo off
setlocal
cd /d "%~dp0.."
if not exist obj\fields.res (
  echo Run build.cmd in the project root first.
  exit /b 1
)
for /f "usebackq delims=" %%v in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%v"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
fxc /nologo /O3 /Gis /T cs_5_0 /E main /Vn checkSize /Fh obj\size_count.h tests\size_count.hlsl || exit /b 1
for %%s in (frame_tail transition_test hdr_probe size_matrix run_volume contacts) do (
  cl /nologo /O2 /EHsc /std:c++17 /MT /W4 /DUNICODE /D_UNICODE /Iobj tests\%%s.cpp obj\fields.res /Foobj\%%s.obj /Fe:obj\%%s.exe /link d3d11.lib dxgi.lib user32.lib gdi32.lib comctl32.lib shell32.lib advapi32.lib || exit /b 1
)
exit /b 0
