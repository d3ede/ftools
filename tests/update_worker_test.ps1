param([Parameter(Mandatory)][string]$Binaries,[string]$Destination='build/update-worker-tests',[string]$Controller)
$ErrorActionPreference='Stop'
. "$PSScriptRoot/../tools/update-worker.ps1" -Mode Library
function Assert([bool]$Condition,[string]$Message) { if(-not $Condition){throw $Message} }
function Reject([scriptblock]$Action,[string]$Message) { $rejected=$false; try { & $Action } catch { $rejected=$true }; Assert $rejected $Message }
$inputDirectory=[IO.Path]::GetFullPath($Binaries)
$testDirectory=[IO.Path]::GetFullPath($Destination)
if(-not $testDirectory.StartsWith(([IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../build'))+[IO.Path]::DirectorySeparatorChar),[StringComparison]::OrdinalIgnoreCase)){throw 'Tests must stay under build'}
$case=Join-Path $testDirectory ([Guid]::NewGuid().ToString('N'))
$installation=Join-Path $case 'installation'; $payload=Join-Path $case 'payload'
$null=[IO.Directory]::CreateDirectory($installation); $null=[IO.Directory]::CreateDirectory($payload)
foreach($name in Managed-Files) {
    $source=Join-Path $inputDirectory $name
    if(-not [IO.File]::Exists($source) -and $name -in @('INSTALL.txt','LICENSE')){$source=Join-Path $PSScriptRoot ('../'+$name)}
    foreach($folder in @($installation,$payload)) {
        $target=Join-Path $folder $name; $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)); [IO.File]::Copy($source,$target,$true)
    }
}
# Valid PE images with distinct, harmless overlay bytes model a new build.
foreach($name in @('FTools.dll','version.dll')) {
    $file=[IO.File]::Open((Join-Path $payload $name),[IO.FileMode]::Append); try{$file.WriteByte(42)}finally{$file.Dispose()}
}
[IO.File]::WriteAllText((Join-Path $installation 'settings.ini'),'language=ru')
[IO.File]::WriteAllText((Join-Path $installation 'history.tsv'),'history sentinel')
[IO.File]::WriteAllText((Join-Path $installation 'active-42.tsv'),'checkpoint sentinel')
[IO.File]::WriteAllText((Join-Path $installation 'd3d9.dll'),'other tool sentinel')
[IO.File]::WriteAllText((Join-Path $installation 'FENB.ini'),'configuration sentinel')
$preserve=@('settings.ini','history.tsv','active-42.tsv','d3d9.dll','FENB.ini')
$sentinels=@{}; foreach($name in $preserve){$sentinels[$name]=Hash (Join-Path $installation $name)}
$old=@{}; foreach($name in Managed-Files){$old[$name]=Hash (Join-Path $installation $name)}
Set-Context $installation
Test-Dll (Join-Path $payload 'FTools.dll') 'main'; Test-Dll (Join-Path $payload 'version.dll') 'loader'
Reject { Test-Dll (Join-Path $payload 'version.dll') 'main' } 'Loader accepted as main DLL'
Reject { Test-Dll (Join-Path $payload 'FTools.dll') 'loader' } 'Main DLL accepted as loader'
Assert ((Version-Number 't10') -gt (Version-Number 't2')) 'Numeric version order'
foreach($value in @('t0','t01','t1a','t4294967296')){Reject {Version-Number $value} 'Invalid version accepted'}
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=Join-Path $case 'release.zip'
function Make-Archive([string]$Path,[string[]]$Names) {
    $zip=[IO.Compression.ZipFile]::Open($Path,[IO.Compression.ZipArchiveMode]::Create)
    try { foreach($name in $Names){$source=if($name -eq '../outside.txt'){Join-Path $payload 'LICENSE'}else{Join-Path $payload $name}; $null=[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$source,$name)} }
    finally{$zip.Dispose()}
}
Make-Archive $archive (Managed-Files)
$size=(Get-Item -LiteralPath $archive).Length; $sha=Hash $archive
Reject {Extract-Payload $archive ($size+1) $sha} 'Wrong size accepted'
Reject {Extract-Payload $archive $size ('a'*64)} 'Wrong hash accepted'
foreach($kind in @('extra','duplicate','traversal','missing')) {
    $bad=Join-Path $case ($kind+'.zip'); $names=Managed-Files
    if($kind -eq 'extra'){$names+=@('LICENSE')}
    if($kind -eq 'duplicate'){$names[2]='LICENSE'}
    if($kind -eq 'traversal'){$names[2]='../outside.txt'}
    if($kind -eq 'missing'){$names=$names[0..5]}
    Make-Archive $bad $names
    Reject {Extract-Payload $bad (Get-Item -LiteralPath $bad).Length (Hash $bad)} 'Unsafe archive accepted'
}
Extract-Payload $archive $size $sha
$script:Version='t2'; Install-Payload
foreach($name in Managed-Files){Assert ((Hash (Join-Path $installation $name)) -eq (Hash (Join-Path $payload $name))) 'Incomplete installation'}
$null=Read-Snapshot (Join-Path $script:Work 'rollback')
Restore-Rollback
foreach($name in Managed-Files){Assert ((Hash (Join-Path $installation $name)) -eq $old[$name]) 'Rollback did not restore both DLLs and notices'}
# A failure after the first replacement restores the original pair and documents.
$replaceBody=(Get-Item Function:Replace-Checked).ScriptBlock; $script:replacements=0
function Replace-Checked([string]$Source,[string]$Target,[string]$Expected) {
    $script:replacements++
    if($script:replacements -eq 2){throw 'Injected replacement failure'}
    & $replaceBody $Source $Target $Expected
}
Reject {Install-Payload} 'Injected failure did not propagate'
foreach($name in Managed-Files){Assert ((Hash (Join-Path $installation $name)) -eq $old[$name]) 'Automatic restoration failed'}
Set-Item Function:Replace-Checked $replaceBody
Assert (-not [IO.File]::Exists((Join-Path $script:Work 'transaction.json'))) 'Restored transaction journal remains'
# Interrupted transaction recovery uses the existing snapshot rather than backing up a mixed pair.
Save-Rollback
[IO.File]::Copy((Join-Path $payload 'FTools.dll'),(Join-Path $installation 'FTools.dll'),$true)
Write-Atomic (Join-Path $script:Work 'transaction.json') '{"schema":1,"version":"t2"}'
Restore-Rollback
foreach($name in Managed-Files){Assert ((Hash (Join-Path $installation $name)) -eq $old[$name]) 'Interrupted transaction recovery failed'}
foreach($name in $preserve){Assert ((Hash (Join-Path $installation $name)) -eq $sentinels[$name]) 'User data or another tool changed'}
# A broken rollback is rejected before touching the current installation.
$backup=Join-Path $script:Work 'rollback/FTools.dll'; [IO.File]::AppendAllText($backup,'damage')
Reject {Restore-Rollback} 'Damaged rollback accepted'
Assert ((Hash (Join-Path $installation 'FTools.dll')) -eq $old['FTools.dll']) 'Invalid backup changed installation'
Assert (@(Get-ChildItem -LiteralPath $script:Work -Directory -Filter 'rollback*').Count -eq 1) 'More than one backup generation retained'
# Status belongs to one controller and can carry only the validated operation ID.
$script:Operation='123-456'; Write-State 'Ready' 't2'
Assert (([IO.File]::ReadAllText((Join-Path $script:Work 'state.txt'))) -eq "Ready`nt2`n123-456`n") 'Status protocol changed'
if($Controller) {
    # The path exercises literal quoting, spaces and Unicode in EncodedCommand.
    $childRoot=Join-Path $case ("controller ' "+[char]0x442+[char]0x435+[char]0x441+[char]0x442)
    $null=[IO.Directory]::CreateDirectory($childRoot)
    foreach($name in Managed-Files) {
        $target=Join-Path $childRoot $name; $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target))
        [IO.File]::Copy((Join-Path $inputDirectory $name),$target,$true)
    }
    Set-Context $childRoot; Save-Rollback
    $modified=[IO.File]::Open((Join-Path $childRoot 'FTools.dll'),[IO.FileMode]::Append); $modified.WriteByte(42); $modified.Dispose()
    $start=[Diagnostics.ProcessStartInfo]::new([IO.Path]::GetFullPath($Controller))
    $start.UseShellExecute=$false; $start.CreateNoWindow=$true; $start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
    # ProcessStartInfo.ArgumentList is unavailable in Windows PowerShell 5.1.
    $start.Arguments='"'+$childRoot+'"'
    $child=[Diagnostics.Process]::Start($start)
    if(-not $child.WaitForExit(20000)){$child.Kill();throw 'Controller test timed out'}
    Assert ($child.ExitCode -eq 0) ('Controller failed: '+$child.ExitCode)
    $clock=[Diagnostics.Stopwatch]::StartNew(); $restored=$false
    while($clock.Elapsed.TotalSeconds -lt 15) {
        $state=Join-Path $script:Work 'state.txt'
        if((Read-State).StartsWith("Restored`n")){$restored=$true;break}
        Start-Sleep -Milliseconds 50
    }
    Assert $restored 'Real worker did not restore after owner exit'
    Assert ((Hash (Join-Path $childRoot 'FTools.dll')) -eq (Hash (Join-Path $inputDirectory 'FTools.dll'))) 'Controller rollback checksum mismatch'
}
Write-Output 'Update archive validation, DLL roles, pair replacement, automatic rollback, interrupted recovery and user-data preservation passed'
