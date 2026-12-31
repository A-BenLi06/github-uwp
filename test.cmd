@echo off
setlocal
cd /d "%~dp0"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" x64 || exit /b 1
if not exist build\tests mkdir build\tests
cl /nologo /utf-8 /MD /TC /c /DMD4C_USE_UTF16 vendor\md4c\md4c.c /Fobuild\tests\md4c.obj || exit /b 1
cl /nologo /utf-8 /MD /EHsc /DNOMINMAX /std:c++20 tests\p0.cpp build\tests\md4c.obj /Fobuild\tests\p0.obj /Febuild\tests\p0.exe || exit /b 1
build\tests\p0.exe || exit /b 1
cl /nologo /utf-8 /MD /EHsc /DNOMINMAX /std:c++20 tests\p1.cpp /Fobuild\tests\p1.obj /Febuild\tests\p1.exe || exit /b 1
build\tests\p1.exe || exit /b 1
cl /nologo /utf-8 /MD /EHsc /DNOMINMAX /std:c++20 tests\p2.cpp /Fobuild\tests\p2.obj /Febuild\tests\p2.exe || exit /b 1
build\tests\p2.exe || exit /b 1
call yaml.cmd build\tests || exit /b 1
cl /nologo /utf-8 /MD /EHsc /DNOMINMAX /std:c++20 tests\p3.cpp build\tests\yaml-*.obj /Fobuild\tests\p3.obj /Febuild\tests\p3.exe || exit /b 1
build\tests\p3.exe || exit /b 1
cl /nologo /utf-8 /MD /EHsc /DNOMINMAX /std:c++20 tests\p4.cpp /Fobuild\tests\p4.obj /Febuild\tests\p4.exe || exit /b 1
build\tests\p4.exe
