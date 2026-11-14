# Build and verify a player archive from one clean source revision. No publication or installation.
param([string]$Compiler)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
if(git status --porcelain){throw 'Commit source changes before packaging a release'}
$revision=(git rev-parse HEAD).Trim(); if($LASTEXITCODE){throw 'Cannot resolve source revision'}
$source=Get-Content -LiteralPath src/version.hpp -Raw
$match=[regex]::Match($source,'Version\s*=\s*"(t[1-9][0-9]*)"')
if(-not $match.Success -or $source -notmatch 'Unreleased\s*=\s*false'){throw 'Set the public version and release status before packaging'}
$releaseVersion=$match.Groups[1].Value
$staging=Join-Path $PSScriptRoot ('build/release-'+$revision.Substring(0,12))
& './build.ps1' -Tests -Compiler $Compiler -OutputDirectory $staging
if((git rev-parse HEAD).Trim() -cne $revision -or (git status --porcelain)){throw 'Source changed during the release build'}
. "$PSScriptRoot/tools/update-worker.ps1" -Mode Library
$files=Managed-Files
Test-Dll (Join-Path $staging 'FTools.dll') 'main'; Test-Dll (Join-Path $staging 'version.dll') 'loader'
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$temporary=Join-Path $staging 'player.zip'
if(Test-Path -LiteralPath $temporary){Remove-Item -LiteralPath $temporary}
$archive=[IO.Compression.ZipFile]::Open($temporary,[IO.Compression.ZipArchiveMode]::Create)
try {
    foreach($file in $files){$null=[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,(Join-Path $staging $file),$file,[IO.Compression.CompressionLevel]::Optimal)}
} finally {$archive.Dispose()}
$archive=[IO.Compression.ZipFile]::OpenRead($temporary)
try {
    if($archive.Entries.Count -ne $files.Count){throw 'Unexpected release payload'}
    foreach($file in $files) {
        $entry=$archive.GetEntry($file); if(-not $entry){throw "Missing release file: $file"}
        $stream=$entry.Open(); $sha=[Security.Cryptography.SHA256]::Create()
        try{$actual=[BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','').ToLowerInvariant()}
        finally{$sha.Dispose();$stream.Dispose()}
        if($actual -cne (Hash (Join-Path $staging $file))){throw "Archive read-back failed: $file"}
    }
} finally {$archive.Dispose()}
$null=[IO.Directory]::CreateDirectory((Join-Path $PSScriptRoot 'dist'))
$destination=Join-Path $PSScriptRoot "dist/FTools-$releaseVersion-win32.zip"
Move-Item -LiteralPath $temporary -Destination $destination -Force
node tools/prepare-update.mjs dist
if($LASTEXITCODE){throw 'Update metadata generation failed'}
& (Join-Path $staging 'FTools-release-probe.exe') 'dist/FTools-update.ini'
if($LASTEXITCODE){throw 'Generated metadata did not pass the native parser'}
[IO.File]::WriteAllText((Join-Path $staging 'source-revision.txt'),$revision+"`n")
Get-Item -LiteralPath $destination,dist/FTools-update.ini,dist/SHA256SUMS.txt | Select-Object FullName,Length
