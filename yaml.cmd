@echo off
setlocal
for %%f in (api reader scanner parser) do (
  cl /nologo /TC /c /O2 /MD /utf-8 /D_CRT_SECURE_NO_WARNINGS /DYAML_DECLARE_STATIC /DYAML_VERSION_STRING=\"0.2.5\" /DYAML_VERSION_MAJOR=0 /DYAML_VERSION_MINOR=2 /DYAML_VERSION_PATCH=5 /Ivendor\libyaml vendor\libyaml\%%f.c /Fo%1\yaml-%%f.obj || exit /b 1
)
