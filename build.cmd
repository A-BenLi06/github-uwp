@echo off
setlocal
cd /d "%~dp0"
set "arch=%~1"
if "%arch%"=="" set "arch=x64"
set "tools="
if "%arch%"=="arm" set "tools=x64_arm"
if "%arch%"=="x86" set "tools=x86"
if "%arch%"=="x64" set "tools=x64"
if not defined tools exit /b 2
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
set "armroot=%CD%\build\arm-tools\VC\Tools\MSVC\14.40.33807"
if "%arch%"=="arm" if exist "%armroot%\bin\Hostx64\arm\cl.exe" goto localarm
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" %tools% uwp || exit /b 1
goto configured
:localarm
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" x64 uwp -vcvars_ver=14.40 || exit /b 1
set "PATH=%armroot%\bin\Hostx64\arm;%PATH%"
set "LIB=%armroot%\lib\arm\store;%armroot%\lib\arm;%WindowsSdkDir%Lib\%WindowsSDKVersion%um\arm;%UniversalCRTSdkDir%Lib\%UCRTVersion%\ucrt\arm"
:configured
set "out=build\%arch%"
if not exist "%out%\App\Assets" mkdir "%out%\App\Assets"
set "flags=/nologo /std:c++20 /utf-8 /EHsc /bigobj /MD /DWINAPI_FAMILY=WINAPI_FAMILY_APP /D_WIN32_WINNT=0x0A00 /DNTDDI_VERSION=0x0A000003 /DNOMINMAX /Fp%out%\app.pch"
powershell -NoProfile -Command "$cache=Get-Item '%out%\app.pch' -ErrorAction SilentlyContinue; if ('%2' -eq 'rebuild' -or !$cache -or !(Test-Path '%out%\pch.obj') -or (Get-Item pch.cpp,pch.h | Where-Object LastWriteTime -gt $cache.LastWriteTime)) {exit 1}"
if errorlevel 1 (
  cl %flags% /c /Ycpch.h pch.cpp /Fo%out%\pch.obj || exit /b 1
)
if "%2"=="pch" exit /b 0
cl /nologo /TC /c /O2 /MD /utf-8 /DMD4C_USE_UTF16 /DWINAPI_FAMILY=WINAPI_FAMILY_APP /Fo%out%\md4c.obj vendor\md4c\md4c.c || exit /b 1
call yaml.cmd %out% || exit /b 1
copy /y vendor\libyaml\LICENSE "%out%\App\LibYAML-LICENSE.txt" >nul
cl %flags% /Yupch.h main.cpp %out%\yaml-*.obj %out%\pch.obj %out%\md4c.obj /Fo%out%\main.obj /Fe%out%\App\Branch.exe /link /appcontainer /subsystem:windows,10.00 windowsapp.lib || exit /b 1
copy /y vendor\md4c\LICENSE.md "%out%\App\MD4C-LICENSE.txt" >nul
copy /y Assets\*.png "%out%\App\Assets\" >nul
powershell -NoProfile -Command "(Get-Content AppxManifest.xml -Raw -Encoding UTF8).Replace('ARCH_TOKEN','%arch%') | Set-Content '%out%\App\AppxManifest.xml' -Encoding UTF8"
makeappx pack /o /d "%out%\App" /p "%out%\Branch.appx"
