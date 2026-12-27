@echo off
setlocal
set "VS="
if not defined OUTPUT set OUTPUT=LiquidLight.scr
cd /d "%~dp0"
for /f "usebackq delims=" %%v in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%v"
if not defined VS (
 echo Install Visual Studio C++ x64 build tools and a Windows SDK.
 exit /b 1
)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist obj mkdir obj
for %%s in (VS DropVS PS DropPS FlakeVS FlakePS) do (
 set "profile=ps_5_0"
 if "%%s"=="VS" set "profile=vs_5_0"
 if "%%s"=="FlakeVS" set "profile=vs_5_0"
 if "%%s"=="DropVS" set "profile=vs_5_0"
 call :shader %%s || exit /b 1
)
if not defined SKIPSHADERS fxc /nologo /O3 /D HIGH_INK=1 /T ps_5_0 /E PS /Vn codeDeep /Fh obj\deep.h src\liquid.hlsl || exit /b 1
for %%s in (TransportCS LightingCS RayCS MomentumCS DivergenceCS JacobiCS ProjectCS) do (
 if not defined SKIPSHADERS fxc /nologo /O3 /T cs_5_0 /E %%s /Vn code%%s /Fh obj\%%s.h src\smoke.hlsl || exit /b 1
)
if not defined SKIPSHADERS (
 fxc /nologo /O3 /D GUIDED=1 /T ps_5_0 /E PS /Vn codeGuidedPS /Fh obj\guidedPS.h src\liquid.hlsl || exit /b 1
 fxc /nologo /O3 /D GUIDED=1 /D HIGH_INK=1 /T ps_5_0 /E PS /Vn codeGuidedDeep /Fh obj\guidedDeep.h src\liquid.hlsl || exit /b 1
 for %%s in (Momentum Transport) do (
  fxc /nologo /O3 /D GUIDED=1 /T cs_5_0 /E %%sCS /Vn codeCurl%%s /Fh obj\curl%%s.h src\smoke.hlsl || exit /b 1
 )
)
if not defined SKIPFIELDS rc /nologo /fo obj\fields.res src\resources.rc || exit /b 1
cl /nologo /O2 /EHsc /std:c++17 /MT /W4 /DUNICODE /D_UNICODE /Iobj src\main.cpp obj\fields.res /Foobj\main.obj /Fe:"%OUTPUT%" /link /Brepro /MANIFEST:EMBED /SUBSYSTEM:WINDOWS d3d11.lib dxgi.lib user32.lib gdi32.lib comctl32.lib shell32.lib advapi32.lib dwmapi.lib
exit /b %errorlevel%
:shader
if defined SKIPSHADERS if exist obj\%1.h exit /b 0
fxc /nologo /O3 /T %profile% /E %1 /Vn code%1 /Fh obj\%1.h src\liquid.hlsl
exit /b %errorlevel%
