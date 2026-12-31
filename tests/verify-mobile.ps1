#Requires -Version 7
# Check the self-signed developer bundle without adding its certificate to any store.
$ErrorActionPreference='Stop'
$zip=[IO.Compression.ZipFile]::OpenRead("$PSScriptRoot\..\build\arm\Branch-Mobile-ARM32.zip")
function Read-EntryBytes($archive,$name){
    $stream=$archive.GetEntry($name).Open()
    $buffer=[IO.MemoryStream]::new()
    try{$stream.CopyTo($buffer);return ,$buffer.ToArray()}finally{$stream.Dispose();$buffer.Dispose()}
}
try{
    $signed=[IO.MemoryStream]::new((Read-EntryBytes $zip 'Branch-arm.appx'))
    $pkg=[IO.Compression.ZipArchive]::new($signed,[IO.Compression.ZipArchiveMode]::Read)
    $p7=Read-EntryBytes $pkg 'AppxSignature.p7x'
    $cms=[Security.Cryptography.Pkcs.SignedCms]::new()
    $cms.Decode([byte[]]($p7[4..($p7.Length-1)]))
    $cms.CheckSignature($true)
    $cert=Read-EntryBytes $zip 'BranchDev.cer'
    if([Convert]::ToBase64String($cert) -ne [Convert]::ToBase64String($cms.SignerInfos[0].Certificate.RawData)){throw 'Signer mismatch'}
    $blockBytes=Read-EntryBytes $pkg 'AppxBlockMap.xml'
    $sha=[Security.Cryptography.SHA256]::Create()
    $signedData=[Convert]::ToHexString($cms.ContentInfo.Content)
    $blockHash=[Convert]::ToHexString($sha.ComputeHash($blockBytes))
    if(!$signedData.Contains("4158424D$blockHash")){throw 'Block map signature mismatch'}
    $map=[xml][Text.Encoding]::UTF8.GetString($blockBytes)
    foreach($item in $map.BlockMap.File){
        $bytes=Read-EntryBytes $pkg ($item.Name.Replace('\','/'))
        if($bytes.Length -ne [int]$item.Size){throw $item.Name}
        $offset=0
        foreach($block in $item.Block){
            $count=[math]::Min(65536,$bytes.Length-$offset)
            if([Convert]::ToBase64String($sha.ComputeHash($bytes,$offset,$count)) -cne $block.Hash){throw $item.Name}
            $offset+=$count
        }
        if($offset -ne $bytes.Length){throw 'Incomplete block map'}
    }
    $manifest=[xml][Text.Encoding]::UTF8.GetString((Read-EntryBytes $pkg 'AppxManifest.xml')).TrimStart([char]0xfeff)
    if($manifest.Package.Identity.ProcessorArchitecture -ne 'arm' -or $manifest.Package.Dependencies.TargetDeviceFamily.MinVersion -ne '10.0.15063.0'){throw 'Target mismatch'}
    Write-Output "ARM32 $($manifest.Package.Identity.Version) CMS signature, signer, block map and content OK (trust not evaluated)"
}finally{
    if($pkg){$pkg.Dispose()}
    if($signed){$signed.Dispose()}
    $zip.Dispose()
}
