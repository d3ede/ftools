# Optional interoperability check. All outputs stay in this project's build/.
param(
    [Parameter(Mandatory)][string]$Compiler,
    [Parameter(Mandatory)][string]$ModloaderSource,
    [Parameter(Mandatory)][string]$GraphicsMod,
    [Parameter(Mandatory)][string]$FTools,
    [Parameter(Mandatory)][string]$Manifest
)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$Compiler=(Resolve-Path -LiteralPath $Compiler).Path
$loader=(Resolve-Path -LiteralPath $ModloaderSource).Path
$loaderRevision=git -C $loader rev-parse HEAD
if($LASTEXITCODE){throw 'Cannot identify the loader source revision'}
$loaderRevision=$loaderRevision.Trim()
$GraphicsMod=(Resolve-Path -LiteralPath $GraphicsMod).Path
$FTools=(Resolve-Path -LiteralPath $FTools).Path
$Manifest=(Resolve-Path -LiteralPath $Manifest).Path
$fixture=Join-Path $PWD ('build/modloader-check-'+[guid]::NewGuid().ToString('N'))
$null=New-Item -ItemType Directory -Path "$fixture/graphics/mods" -Force
$options=@('-std=c++20','-O2','-static','-UNDEBUG',"-I$loader/src","-I$loader/include",'-Isrc')
$updateSources=@("$loader/src/updates.cpp","$loader/src/update_network.cpp")
& $Compiler @options tests/modloader_update_test.cpp @updateSources -lwinhttp -lbcrypt -o "$fixture/mod-contract.exe"
if($LASTEXITCODE){throw 'FTools/loader update fixture build failed'}
& "$fixture/mod-contract.exe" $FTools $Manifest "$fixture/update-installation"
if($LASTEXITCODE){throw 'FTools/loader update interoperability failed'}
# Also exercise the loader's offline failure/recovery cases, without writing its checkout.
& $Compiler @options -shared "$loader/tests/plugin.cpp" '-Wl,--kill-at' -o "$fixture/plugin.dll"
if($LASTEXITCODE){throw 'Loader plugin fixture build failed'}
& $Compiler @options -shared "$loader/tests/update_plugin.cpp" '-Wl,--kill-at' -o "$fixture/update-plugin.dll"
if($LASTEXITCODE){throw 'Loader descriptor fixture build failed'}
& $Compiler @options -shared "$loader/tests/failing_update.cpp" -o "$fixture/failing.dll"
if($LASTEXITCODE){throw 'Loader failure fixture build failed'}
& $Compiler @options "$loader/tests/updates_test.cpp" @updateSources -lwinhttp -lbcrypt -o "$fixture/loader-contract.exe"
if($LASTEXITCODE){throw 'Loader update contract build failed'}
& "$fixture/loader-contract.exe" "$fixture/loader-cases" "$fixture/plugin.dll" "$fixture/update-plugin.dll" "$fixture/failing.dll"
if($LASTEXITCODE){throw 'Loader update contract failed'}
& $Compiler @options -shared "$loader/src/loader.cpp" "$loader/src/proxy.cpp" "$loader/src/system.cpp" "$loader/src/factories.cpp" @updateSources "$loader/src/d3d9.def" '-Wl,--kill-at,--exclude-all-symbols' -lwinhttp -lbcrypt -o "$fixture/graphics/d3d9.dll"
if($LASTEXITCODE){throw 'Isolated loader build failed'}
node "$loader/tools/verify-binary.mjs" "$fixture/graphics/d3d9.dll"
if($LASTEXITCODE){throw 'Loader export verification failed'}
& $Compiler @options "$loader/tests/graphics_integration.cpp" -ld3d9 -ldxguid -o "$fixture/graphics/Neuz.exe"
if($LASTEXITCODE){throw 'Graphics chain fixture build failed'}
& $Compiler @options -shared "$loader/tests/factory_audit.cpp" '-Wl,--kill-at' -o "$fixture/graphics/mods/ZZ-graphics-check.dll"
if($LASTEXITCODE){throw 'Factory audit build failed'}
Copy-Item -LiteralPath $GraphicsMod -Destination "$fixture/graphics/mods/FENB.dll"
Copy-Item -LiteralPath $FTools -Destination "$fixture/graphics/mods/FTools.dll"
[IO.File]::WriteAllText("$fixture/graphics/FENB.ini","[FENB]`nopen_on_start=0`n")
[IO.File]::WriteAllText("$fixture/graphics/flyff-modloader.diagnostics",'')
$process=Start-Process -FilePath "$fixture/graphics/Neuz.exe" -ArgumentList 'with-ftools' -WindowStyle Hidden -PassThru -RedirectStandardOutput "$fixture/graphics/result.log" -RedirectStandardError "$fixture/graphics/error.log"
if(-not $process.WaitForExit(60000)){$process.Kill();throw 'Graphics chain timed out'}
Get-Content -LiteralPath "$fixture/graphics/result.log"
if($process.ExitCode){Get-Content -LiteralPath "$fixture/graphics/error.log";throw 'Combined DX9/Ex chain failed'}
[IO.File]::WriteAllText("$fixture/verification.txt","Loader source: $loaderRevision`nFTools SHA256: $((Get-FileHash -LiteralPath $FTools).Hash)`nUpdates, recovery, ABI and combined DX9/Ex passed.`n")
Write-Output "Interoperability results: $fixture"
