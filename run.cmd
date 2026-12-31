@echo off
setlocal
cd /d "%~dp0"
set "arch=%~1"
if "%arch%"=="" set "arch=x64"
if not exist "build\%arch%\App\Branch.exe" call build.cmd %arch% || exit /b 1
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $path=(Resolve-Path 'build\%arch%\App\AppxManifest.xml').Path; $version=([xml](Get-Content $path -Raw -Encoding UTF8)).Package.Identity.Version; $pkg=Get-AppxPackage Branch.GitClient.UWP; if(!$pkg -or $pkg.InstallLocation -ne (Split-Path $path) -or $pkg.Version -ne $version){Add-AppxPackage -Register $path; $pkg=Get-AppxPackage Branch.GitClient.UWP}; Start-Process explorer.exe ('shell:AppsFolder\'+$pkg.PackageFamilyName+'!App')"
