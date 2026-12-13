# Embedded local worker. Never execute scripts obtained from a release archive.
param(
    [ValidateSet('Library','Install','Rollback','Recover')][string]$Mode='Library',
    [string]$Root, [string]$Version, [string]$CurrentVersion, [long]$Bytes,
    [string]$Sha256, [int]$OwnerId=0, [long]$OwnerStart=0,
    [string]$Operation='manual', [switch]$Quiet,
    [string]$InstalledMessage='FTools has been updated. You can launch the game now.',
    [string]$RestoredMessage='The previous FTools version has been restored. You can launch the game now.',
    [string]$FailureMessage='FTools could not be updated. Close the game and follow the README recovery instructions.'
)
$ErrorActionPreference='Stop'
function Managed-Files { return @('FTools.dll','version.dll','INSTALL.txt','LICENSE','licenses/ImGui-LICENSE.txt','licenses/MinHook-LICENSE.txt','licenses/Manrope-OFL.txt') }
function Version-Number([string]$Value) {
    if($Value -cnotmatch '^t[1-9][0-9]*$'){throw 'Invalid public version'}
    return [uint32]::Parse($Value.Substring(1),[Globalization.CultureInfo]::InvariantCulture)
}
function Hash([string]$Path) {
    $file=[IO.File]::OpenRead($Path); $sha=[Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($sha.ComputeHash($file)).Replace('-','').ToLowerInvariant() }
    finally {$sha.Dispose();$file.Dispose()}
}
function Safe-Directory([string]$Path) {
    $resolved=[IO.Path]::GetFullPath($Path)
    if($resolved -ne $script:Work -and -not $resolved.StartsWith($script:Work+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'Path outside update directory'}
    if(Test-Path -LiteralPath $resolved) {
        if((Get-Item -LiteralPath $resolved -Force).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Reparse directory is not supported'}
        foreach($entry in Get-ChildItem -LiteralPath $resolved -Recurse -Force) {
            if($entry.Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Reparse entry is not supported'}
        }
    }
    return $resolved
}
function Set-Context([string]$Directory) {
    $script:Root=[IO.Path]::GetFullPath($Directory).TrimEnd('\','/')
    if(-not [IO.Directory]::Exists($script:Root)){throw 'Missing installation directory'}
    if((Get-Item -LiteralPath $script:Root -Force).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Reparse installation root is not supported'}
    $script:Work=Join-Path $script:Root 'FTools-update'
    foreach($name in @((Managed-Files))+@('licenses')) {
        $target=Join-Path $script:Root $name
        if((Test-Path -LiteralPath $target) -and ((Get-Item -LiteralPath $target -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Reparse target is not supported'}
    }
    $null=Safe-Directory $script:Work
    $null=[IO.Directory]::CreateDirectory($script:Work)
    $next=Join-Path $script:Work 'rollback-next'; $previous=Join-Path $script:Work 'rollback'
    if(-not [IO.Directory]::Exists($previous) -and [IO.File]::Exists((Join-Path $next 'snapshot.json'))) {
        $null=Read-Snapshot $next; [IO.Directory]::Move($next,$previous)
    }
}
function Write-Atomic([string]$Path,[string]$Text) {
    $temp=$Path+'.ftools-tmp'
    [IO.File]::WriteAllText($temp,$Text,[Text.UTF8Encoding]::new($false))
    for($attempt=0;$attempt -lt 20;$attempt++) {
        try {
            if([IO.File]::Exists($Path)){[IO.File]::Replace($temp,$Path,[NullString]::Value)}else{[IO.File]::Move($temp,$Path)}
            return
        } catch [IO.IOException] {
            if($attempt -eq 19){throw}
            Start-Sleep -Milliseconds 25
        }
    }
}
function Write-State([string]$State,[string]$Release='') { Write-Atomic (Join-Path $script:Work 'state.txt') ($State+"`n"+$Release+"`n"+$Operation+"`n") }
function Read-State {
    try {
        $file=[IO.File]::Open((Join-Path $script:Work 'state.txt'),[IO.FileMode]::Open,[IO.FileAccess]::Read,([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete))
        try { $buffer=New-Object byte[] 128; $count=$file.Read($buffer,0,$buffer.Length); return [Text.Encoding]::UTF8.GetString($buffer,0,$count) }
        finally {$file.Dispose()}
    } catch [IO.IOException] { return '' }
}
function Fetch([string]$Url,[string]$Destination,[long]$Limit) {
    [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
    $clock=[Diagnostics.Stopwatch]::StartNew()
    for($redirect=0;$redirect -le 5;$redirect++) {
        $uri=[Uri]$Url
        if($uri.Scheme -cne 'https' -or -not $uri.IsDefaultPort -or $uri.UserInfo -or $uri.Fragment -or
            $uri.Host -cnotin @('github.com','release-assets.githubusercontent.com','objects.githubusercontent.com')){throw 'Untrusted download URL'}
        if($uri.Host -ceq 'github.com' -and -not $uri.AbsolutePath.StartsWith('/d3ede/ftools/releases/')){throw 'Unexpected repository'}
        $request=[Net.HttpWebRequest]::Create($uri); $request.UserAgent='FTools-Updater/1'
        $request.AllowAutoRedirect=$false; $request.Timeout=10000; $request.ReadWriteTimeout=10000
        $response=$request.GetResponse()
        try {
            if([int]$response.StatusCode -in @(301,302,303,307,308)) {
                $Url=([Uri]::new($uri,$response.Headers['Location'])).AbsoluteUri; continue
            }
            if([int]$response.StatusCode -ne 200 -or $response.ContentLength -gt $Limit){throw 'Invalid download response'}
            $source=$response.GetResponseStream(); $output=[IO.File]::Open($Destination,[IO.FileMode]::Create,[IO.FileAccess]::Write,[IO.FileShare]::None)
            try {
                $buffer=New-Object byte[] 65536; [long]$total=0
                while(($count=$source.Read($buffer,0,$buffer.Length)) -gt 0) {
                    $total+=$count
                    if($total -gt $Limit -or $clock.Elapsed.TotalSeconds -gt 120){throw 'Download limit exceeded'}
                    $output.Write($buffer,0,$count)
                }
                $output.Flush($true)
            } finally { $output.Dispose(); $source.Dispose() }
            return
        } finally { $response.Dispose() }
    }
    throw 'Too many redirects'
}
function Test-Dll([string]$Path,[string]$Role) {
    $data=[IO.File]::ReadAllBytes($Path)
    if($data.Length -lt 256 -or $data.Length -gt 16777216 -or [BitConverter]::ToUInt16($data,0) -ne 0x5a4d){throw 'Invalid DLL'}
    $pe=[BitConverter]::ToInt32($data,60)
    if($pe -lt 64 -or $pe -gt $data.Length-248 -or [BitConverter]::ToUInt32($data,$pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($data,$pe+4) -ne 0x14c -or [BitConverter]::ToUInt16($data,$pe+24) -ne 0x10b -or
        -not ([BitConverter]::ToUInt16($data,$pe+22) -band 0x2000)){throw 'Expected x86 DLL'}
    $sections=$pe+24+[BitConverter]::ToUInt16($data,$pe+20); $count=[BitConverter]::ToUInt16($data,$pe+6)
    if($count -gt 96 -or $sections+$count*40 -gt $data.Length){throw 'Invalid PE sections'}
    function Rva-Offset([uint32]$Rva) {
        for($i=0;$i -lt $count;$i++) {
            $s=$sections+40*$i; $start=[BitConverter]::ToUInt32($data,$s+12); $size=[BitConverter]::ToUInt32($data,$s+16)
            if($Rva -ge $start -and [long]$Rva -lt [long]$start+$size) {
                $offset=[long]$Rva-$start+[BitConverter]::ToUInt32($data,$s+20)
                if($offset -lt 0 -or $offset -ge $data.Length){throw 'Invalid PE offset'}
                return [int]$offset
            }
        }
        throw 'Invalid PE RVA'
    }
    $exports=Rva-Offset ([BitConverter]::ToUInt32($data,$pe+24+96))
    if($exports -gt $data.Length-40){throw 'Invalid export directory'}
    $namesCount=[BitConverter]::ToUInt32($data,$exports+24)
    if($namesCount -gt 128){throw 'Too many exports'}
    $namesTable=Rva-Offset ([BitConverter]::ToUInt32($data,$exports+32))
    if($namesTable+$namesCount*4 -gt $data.Length){throw 'Invalid names table'}
    $names=@(for($i=0;$i -lt $namesCount;$i++) {
        $offset=Rva-Offset ([BitConverter]::ToUInt32($data,$namesTable+4*$i)); $end=$offset
        while($end -lt $data.Length -and $data[$end] -ne 0 -and $end-$offset -le 128){$end++}
        if($end -ge $data.Length -or $end-$offset -gt 128){throw 'Invalid export name'}
        [Text.Encoding]::ASCII.GetString($data,$offset,$end-$offset)
    })
    if($Role -eq 'main') {
        $expected=@('FTools_Initialize','FTools_Render','FTools_BeforeReset','FTools_AfterReset','FTools_SubmitSnapshot',
            'FTools_SubmitTelemetry','FTools_SubmitGameplay','FTools_ConnectSource','FTools_DisconnectSource','FTools_AttachToGame',
            'FTools_DetachFromGame','FTools_ControlSession','FTools_GetState','FTools_Shutdown')
        # Preserve old rollback snapshots and accept the optional loader update ABI.
        if($names -contains 'FlyffMod_GetUpdateInfo'){$expected+=@('FlyffMod_GetUpdateInfo')}
        if($names.Count -ne $expected.Count){throw 'Unexpected FTools API'}
        foreach($name in $expected){if($name -cnotin $names){throw 'Missing FTools API'}}
    } else {
        if($names.Count -ne 17 -or 'GetFileVersionInfoW' -cnotin $names -or 'VerQueryValueW' -cnotin $names -or
            -not [Text.Encoding]::Unicode.GetString($data).Contains('FTools.StartupLoader/1')){throw 'Unexpected startup loader'}
    }
}
function Extract-Payload([string]$Archive,[long]$ExpectedBytes,[string]$ExpectedHash) {
    if($ExpectedBytes -lt 512 -or $ExpectedBytes -gt 67108864 -or $ExpectedHash -cnotmatch '^[a-f0-9]{64}$' -or
        (Get-Item -LiteralPath $Archive).Length -ne $ExpectedBytes -or (Hash $Archive) -cne $ExpectedHash){throw 'Archive checksum mismatch'}
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $stage=Join-Path $script:Work 'stage'; $null=Safe-Directory $stage; $null=[IO.Directory]::CreateDirectory($stage)
    $zip=[IO.Compression.ZipFile]::OpenRead($Archive)
    try {
        $allowed=Managed-Files
        if($zip.Entries.Count -ne $allowed.Count){throw 'Unexpected release entries'}
        [long]$total=0
        foreach($name in $allowed) {
            $matches=@($zip.Entries | Where-Object { $_.FullName -ceq $name })
            if($matches.Count -ne 1 -or $matches[0].Length -le 0 -or $matches[0].Length -gt 16777216){throw 'Invalid release entry'}
            $total+=$matches[0].Length; if($total -gt 50331648){throw 'Expanded payload limit exceeded'}
        }
        foreach($name in $allowed) {
            $target=Join-Path $stage $name; $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target))
            [IO.Compression.ZipFileExtensions]::ExtractToFile($zip.GetEntry($name),$target,$true)
        }
    } finally { $zip.Dispose() }
    Test-Dll (Join-Path $stage 'FTools.dll') 'main'; Test-Dll (Join-Path $stage 'version.dll') 'loader'
}
function Replace-Checked([string]$Source,[string]$Target,[string]$Expected) {
    $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Target))
    $temp=$Target+'.ftools-tmp'; [IO.File]::Copy($Source,$temp,$true)
    if((Hash $temp) -cne $Expected){throw 'Copy verification failed'}
    if([IO.File]::Exists($Target)){[IO.File]::Replace($temp,$Target,[NullString]::Value)}else{[IO.File]::Move($temp,$Target)}
    if((Hash $Target) -cne $Expected){throw 'Replacement verification failed'}
}
function Read-Snapshot([string]$Directory) {
    $null=Safe-Directory $Directory
    $file=Join-Path $Directory 'snapshot.json'
    if((Get-Item -LiteralPath $file).Length -gt 8192){throw 'Oversized snapshot'}
    $meta=[IO.File]::ReadAllText($file)|ConvertFrom-Json
    $allowed=Managed-Files
    if($meta.schema -ne 1 -or @($meta.files).Count -ne $allowed.Count){throw 'Invalid snapshot schema'}
    foreach($name in $allowed) {
        $entries=@($meta.files|Where-Object {$_.name -ceq $name})
        if($entries.Count -ne 1 -or $entries[0].present -isnot [bool]){throw 'Invalid snapshot entry'}
        if($entries[0].present -and ($entries[0].hash -cnotmatch '^[a-f0-9]{64}$' -or
            (Hash (Join-Path $Directory $name)) -cne $entries[0].hash)){throw 'Rollback checksum mismatch'}
    }
    if(-not ($meta.files|Where-Object {$_.name -ceq 'FTools.dll'}).present -or
        -not ($meta.files|Where-Object {$_.name -ceq 'version.dll'}).present){throw 'Incomplete DLL pair'}
    Test-Dll (Join-Path $Directory 'FTools.dll') 'main'; Test-Dll (Join-Path $Directory 'version.dll') 'loader'
    return $meta
}
function Remove-Snapshot([string]$Directory) {
    $null=Safe-Directory $Directory
    if(Test-Path -LiteralPath $Directory){Remove-Item -LiteralPath $Directory -Recurse -Force}
}
function Save-Rollback {
    $next=Join-Path $script:Work 'rollback-next'; $previous=Join-Path $script:Work 'rollback'
    Remove-Snapshot $next; $null=[IO.Directory]::CreateDirectory($next)
    $entries=@(foreach($name in Managed-Files) {
        $source=Join-Path $script:Root $name; $present=[IO.File]::Exists($source); $hash=''
        if($present) {
            $hash=Hash $source; $target=Join-Path $next $name; $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target))
            [IO.File]::Copy($source,$target,$true); if((Hash $target) -cne $hash){throw 'Backup verification failed'}
        }
        @{name=$name;present=$present;hash=$hash}
    })
    Write-Atomic (Join-Path $next 'snapshot.json') (@{schema=1;files=$entries}|ConvertTo-Json -Depth 4)
    $null=Read-Snapshot $next
    Remove-Snapshot $previous
    [IO.Directory]::Move($next,$previous)
}
function Restore-Rollback {
    $directory=Join-Path $script:Work 'rollback'
    $meta=Read-Snapshot $directory
    foreach($entry in $meta.files) {
        $target=Join-Path $script:Root $entry.name
        if($entry.present){Replace-Checked (Join-Path $directory $entry.name) $target $entry.hash}
        elseif([IO.File]::Exists($target)){[IO.File]::Delete($target)}
    }
    foreach($entry in $meta.files) {
        $target=Join-Path $script:Root $entry.name
        if($entry.present -and (Hash $target) -cne $entry.hash){throw 'Restore verification failed'}
    }
    $journal=Join-Path $script:Work 'transaction.json'; if([IO.File]::Exists($journal)){[IO.File]::Delete($journal)}
    Write-State 'Restored'
}
function Install-Payload {
    if([IO.File]::Exists((Join-Path $script:Work 'transaction.json'))){throw 'Recovery is required before another installation'}
    Save-Rollback
    Write-Atomic (Join-Path $script:Work 'transaction.json') (@{schema=1;version=$Version}|ConvertTo-Json)
    try {
        foreach($name in Managed-Files) {
            $source=Join-Path (Join-Path $script:Work 'stage') $name
            Replace-Checked $source (Join-Path $script:Root $name) (Hash $source)
        }
    } catch { Restore-Rollback; throw }
    [IO.File]::Delete((Join-Path $script:Work 'transaction.json'))
}
function Wait-Owner {
    if($OwnerId -le 0){return}
    $owner=Get-Process -Id $OwnerId -ErrorAction SilentlyContinue
    if($owner -and $owner.StartTime.ToUniversalTime().ToFileTimeUtc() -eq $OwnerStart){$owner.WaitForExit()}
}
function Wait-Unlocked {
    for($attempt=0;$attempt -lt 60;$attempt++) {
        $handles=@()
        try {
            foreach($name in @('FTools.dll','version.dll')) {
                $path=Join-Path $script:Root $name
                if([IO.File]::Exists($path)){$handles+=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)}
            }
            return
        } catch { if($attempt -eq 59){throw 'DLLs remain in use'} }
        finally { foreach($handle in $handles){$handle.Dispose()} }
        Start-Sleep -Seconds 1
    }
}
function Notify([string]$Kind) {
    if($Quiet){return}
    $messages=@{Installed=$InstalledMessage;Restored=$RestoredMessage;Failed=$FailureMessage}
    try { Add-Type -AssemblyName System.Windows.Forms; $null=[Windows.Forms.MessageBox]::Show($messages[$Kind],'FTools') } catch {}
}
function Invoke-Worker {
    Set-Context $Root
    $lock=$null; $exited=$false; $outcome='Failed'
    try { $lock=[IO.File]::Open((Join-Path $script:Work 'lock'),[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None) }
    catch { throw 'Another update operation is running' }
    try {
        if([IO.File]::Exists((Join-Path $script:Work 'transaction.json'))){$script:Mode='Recover'}
        if($Mode -in @('Rollback','Recover')) {
            $null=Read-Snapshot (Join-Path $script:Work 'rollback')
            Write-State 'RollbackReady'; Wait-Owner; $exited=$true; Wait-Unlocked; Restore-Rollback; $outcome='Restored'
        } else {
            if((Version-Number $Version) -le (Version-Number $CurrentVersion)){throw 'Update is not newer'}
            if($Bytes -lt 512 -or $Bytes -gt 67108864 -or $Sha256 -cnotmatch '^[a-f0-9]{64}$'){throw 'Invalid archive metadata'}
            Write-State 'Downloading' $Version
            $archive=Join-Path $script:Work 'download.zip'
            Fetch ("https://github.com/d3ede/ftools/releases/download/"+$Version+"/FTools-"+$Version+"-win32.zip") $archive $Bytes
            Extract-Payload $archive $Bytes $Sha256
            # Test destination write access before asking the player to exit.
            $probe=Join-Path $script:Root ('FTools-'+[Guid]::NewGuid().ToString('N')+'.ftools-tmp')
            $handle=[IO.File]::Open($probe,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None); $handle.Dispose(); [IO.File]::Delete($probe)
            Write-State 'Ready' $Version; Wait-Owner; $exited=$true; Wait-Unlocked
            Write-State 'Installing' $Version; Install-Payload; Write-State 'Installed' $Version; $outcome='Installed'
        }
    } catch {
        $state=Join-Path $script:Work 'state.txt'
        if((Read-State).StartsWith("Restored`n")){$outcome='Restored'}
        else { Write-State 'Failed' }
        Write-Atomic (Join-Path $script:Work 'error.txt') $_.Exception.Message
        throw
    } finally {
        try {
            Remove-Snapshot (Join-Path $script:Work 'stage')
            $archive=Join-Path $script:Work 'download.zip'; if([IO.File]::Exists($archive)){[IO.File]::Delete($archive)}
            foreach($name in Managed-Files) { $temp=(Join-Path $script:Root $name)+'.ftools-tmp'; if([IO.File]::Exists($temp)){[IO.File]::Delete($temp)} }
        } catch {} # Cleanup cannot change a verified installation outcome.
        if($lock){$lock.Dispose()}
        if($exited){Notify $outcome}
    }
}
if($Mode -ne 'Library') { try { Invoke-Worker } catch { exit 1 } }
