# Build a modloader release candidate from a clean source revision. No publication or installation.
param([string]$Compiler,[string]$OutputDirectory)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
if(git status --porcelain){throw 'Commit source changes before packaging a release'}
$revision=(git rev-parse HEAD).Trim(); if($LASTEXITCODE){throw 'Cannot resolve source revision'}
$source=Get-Content -LiteralPath src/version.hpp -Raw
$match=[regex]::Match($source,'Version\s*=\s*"(t[1-9][0-9]*)"')
if(-not $match.Success -or $source -notmatch 'Unreleased\s*=\s*false'){throw 'Set the public version and release status before packaging'}
$releaseVersion=$match.Groups[1].Value
if(-not $OutputDirectory){$OutputDirectory="dist/release-$releaseVersion-$($revision.Substring(0,12))"}
$destination=[IO.Path]::GetFullPath($OutputDirectory,$PSScriptRoot)
$distRoot=[IO.Path]::GetFullPath('dist',$PSScriptRoot)+[IO.Path]::DirectorySeparatorChar
if(-not $destination.StartsWith($distRoot,[StringComparison]::OrdinalIgnoreCase)){throw 'Release output must stay under dist/'}
if(Test-Path -LiteralPath $destination){throw 'Use a new empty release output directory'}
$staging=Join-Path $PSScriptRoot ('build/release-'+$revision.Substring(0,12))
node tools/check-repo.mjs
if($LASTEXITCODE){throw 'Repository hygiene check failed'}
& './build.ps1' -Tests -Compiler $Compiler -OutputDirectory $staging
if((git rev-parse HEAD).Trim() -cne $revision -or (git status --porcelain)){throw 'Source changed during the release build'}
node tools/verify-binary.mjs (Join-Path $staging 'FTools.dll')
if($LASTEXITCODE){throw 'Release DLL verification failed'}
$files=[ordered]@{
    'FTools.dll'='FTools.dll'
    'FTools-INSTALL.txt'='INSTALL.txt'
    'FTools-notices/LICENSE'='LICENSE'
    'FTools-notices/licenses/ImGui-LICENSE.txt'='licenses/ImGui-LICENSE.txt'
    'FTools-notices/licenses/MinHook-LICENSE.txt'='licenses/MinHook-LICENSE.txt'
    'FTools-notices/licenses/Manrope-OFL.txt'='licenses/Manrope-OFL.txt'
}
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$temporary=Join-Path $staging ('player-'+[guid]::NewGuid().ToString('N')+'.zip')
$archive=[IO.Compression.ZipFile]::Open($temporary,[IO.Compression.ZipArchiveMode]::Create)
try {
    foreach($file in $files.Keys){$null=[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,(Join-Path $staging $files[$file]),$file,[IO.Compression.CompressionLevel]::Optimal)}
} finally {$archive.Dispose()}
$archive=[IO.Compression.ZipFile]::OpenRead($temporary)
try {
    if($archive.Entries.Count -ne $files.Count){throw 'Unexpected release payload'}
    foreach($file in $files.Keys) {
        $entry=$archive.GetEntry($file); if(-not $entry){throw "Missing release file: $file"}
        $stream=$entry.Open(); $sha=[Security.Cryptography.SHA256]::Create()
        try{$actual=[Convert]::ToHexString($sha.ComputeHash($stream)).ToLowerInvariant()}
        finally{$sha.Dispose();$stream.Dispose()}
        if($actual -cne (Get-FileHash -LiteralPath (Join-Path $staging $files[$file]) -Algorithm SHA256).Hash.ToLowerInvariant()){throw "Archive read-back failed: $file"}
    }
} finally {$archive.Dispose()}
$null=[IO.Directory]::CreateDirectory($destination)
Move-Item -LiteralPath $temporary -Destination (Join-Path $destination "FTools-$releaseVersion-win32.zip")
Copy-Item -LiteralPath (Join-Path $staging 'FTools.dll') -Destination (Join-Path $destination "FTools-$releaseVersion.dll")
node tools/prepare-update.mjs $destination
if($LASTEXITCODE){throw 'Update metadata generation failed'}
& (Join-Path $staging 'FTools-release-probe.exe') (Join-Path $destination 'FTools-mod-update.ini')
if($LASTEXITCODE){throw 'Generated panel metadata did not pass the native parser'}
[IO.File]::WriteAllText((Join-Path $destination 'source-revision.txt'),$revision+"`n")
Copy-Item -LiteralPath "docs/releases/$releaseVersion.md" -Destination (Join-Path $destination 'RELEASE.md')
if((git rev-parse HEAD).Trim() -cne $revision -or (git status --porcelain)){throw 'Source changed during packaging'}
Get-ChildItem -LiteralPath $destination | Select-Object Name,Length
