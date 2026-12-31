#Requires -Version 7
# Local development only. Creates a fresh signer, never changes system trust.
using namespace System.Security.Cryptography
using namespace System.Security.Cryptography.X509Certificates
$ErrorActionPreference='Stop'
$base=Join-Path $PSScriptRoot 'build\arm'
$dist=Join-Path $base 'Mobile'
$kits=[Environment]::GetFolderPath('ProgramFilesX86')
$tool=Get-ChildItem "$kits\Windows Kits\10\bin\*\x64\signtool.exe" | Sort-Object FullName -Descending | Select-Object -First 1
if(!$tool){throw 'Windows SDK SignTool missing'}
& "$PSScriptRoot\verify.ps1" arm
New-Item $dist -ItemType Directory -Force | Out-Null
$name='Microsoft.VCLibs.arm.14.00.appx'
$crt=Get-Item "$PSScriptRoot\build\arm-tools\crt\$name","$kits\Microsoft SDKs\Windows Kits\10\ExtensionSDKs\Microsoft.VCLibs\14.0\Appx\Retail\ARM\$name" -ErrorAction SilentlyContinue | Select-Object -First 1
if(!$crt){throw 'Missing ARM UWP VCLibs framework'}
Copy-Item -LiteralPath $crt.FullName -Destination $dist -Force
$package=Join-Path $dist 'Branch-arm.appx'
Copy-Item -LiteralPath "$base\Branch.appx" -Destination $package -Force
$key=[RSA]::Create(2048)
$pfx=Join-Path $base "$([Guid]::NewGuid()).pfx"
try {
    $req=[CertificateRequest]::new('CN=BranchDev',$key,[HashAlgorithmName]::SHA256,[RSASignaturePadding]::Pkcs1)
    $usage=[OidCollection]::new()
    [void]$usage.Add([Oid]::new('1.3.6.1.5.5.7.3.3'))
    $req.CertificateExtensions.Add([X509EnhancedKeyUsageExtension]::new($usage,$true))
    $req.CertificateExtensions.Add([X509BasicConstraintsExtension]::new($false,$false,0,$true))
    $req.CertificateExtensions.Add([X509KeyUsageExtension]::new('DigitalSignature',$true))
    $now=[DateTimeOffset]::UtcNow
    $cert=$req.CreateSelfSigned($now.AddDays(-1),$now.AddYears(1))
    $pass=[Guid]::NewGuid().ToString()
    [IO.File]::WriteAllBytes($pfx,$cert.Export('Pfx',$pass))
    [IO.File]::WriteAllBytes("$dist\BranchDev.cer",$cert.Export('Cert'))
    & $tool.FullName sign /fd SHA256 /f $pfx /p $pass $package
    if($LASTEXITCODE){throw 'SignTool failed'}
    $signature=Get-AuthenticodeSignature -LiteralPath $package
    if($signature.SignerCertificate.Thumbprint -ne $cert.Thumbprint -or $signature.Status -eq 'HashMismatch'){throw 'Signature mismatch'}
    Write-Output "Signer $($cert.Thumbprint) - $($signature.Status)"
    Compress-Archive -LiteralPath $package,"$dist\BranchDev.cer","$dist\$name" -DestinationPath "$base\Branch-Mobile-ARM32.zip" -Force
} finally {
    if(Test-Path -LiteralPath $pfx){Remove-Item -LiteralPath $pfx}
    $key.Dispose()
    if($cert){$cert.Dispose()}
}
