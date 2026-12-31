param([ValidateSet("x64","x86","arm")][string]$Arch="x64")
$ErrorActionPreference="Stop"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$package=[IO.Compression.ZipFile]::OpenRead("$PSScriptRoot\build\$Arch\Branch.appx")
try {
    foreach ($name in "Branch.exe","LibYAML-LICENSE.txt","AppxManifest.xml","Assets/Icon.png","Assets/Tile.png","Assets/Splash.png","Assets/Store.png"){
        if (!$package.GetEntry($name)) {throw "Missing $name"}
    }
    $stream=$package.GetEntry("AppxManifest.xml").Open()
    $xml=New-Object System.Xml.XmlDocument
    $xml.Load($stream)
    $stream.Dispose()
    $target=$xml.Package.Dependencies.TargetDeviceFamily
    if ($target.Name -ne "Windows.Universal" -or $target.MinVersion -ne "10.0.15063.0" -or $target.MaxVersionTested -ne "10.0.16299.0"){throw "Unexpected Windows version"}
    if ($xml.Package.Identity.ProcessorArchitecture -ne $Arch){throw "Wrong architecture"}
    if ($xml.Package.Applications.Application.Extensions.Extension.Protocol.Name -ne "branch-github"){throw "Missing protocol"}
    if ("privateNetworkClientServer" -notin $xml.Package.Capabilities.Capability.Name){throw "Missing intranet capability"}
    $reader=[IO.BinaryReader]::new($package.GetEntry("Branch.exe").Open())
    $bytes=$reader.ReadBytes(4096)
    $reader.Dispose()
    $pe=[BitConverter]::ToInt32($bytes,60)
    $machine=@{x64=0x8664;x86=0x14c;arm=0x1c4}
    if ([BitConverter]::ToUInt16($bytes,$pe+4) -ne $machine[$Arch]){throw "Wrong executable architecture"}
    if (!([BitConverter]::ToUInt16($bytes,$pe+94) -band 0x1000)){throw "Missing AppContainer flag"}
    Write-Output "$Arch package verified. Windows.Universal 15063 / 16299, AppContainer."
} finally {
    $package.Dispose()
}
