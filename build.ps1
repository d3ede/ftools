param(
    [switch]$Tests,
    [string]$ClientExecutable,
    [string]$Compiler,
    [string]$OutputDirectory='dist'
)
$ErrorActionPreference='Stop'
if($ClientExecutable -and -not $Tests){throw '-ClientExecutable requires -Tests'}
Set-Location -LiteralPath $PSScriptRoot
if(-not $Compiler) {
    $toolchain=Get-ChildItem -LiteralPath '.tools' -Directory -Filter 'llvm-mingw-20261104-ucrt-x86_64' -ErrorAction SilentlyContinue | Select-Object -First 1
    if($toolchain) { $Compiler=Join-Path $toolchain.FullName 'bin/i686-w64-mingw32-clang++.exe' }
    else { $available=Get-Command i686-w64-mingw32-clang++.exe -ErrorAction SilentlyContinue; if($available){$Compiler=$available.Source} }
}
if(-not $Compiler -or -not (Test-Path -LiteralPath $Compiler)) { throw 'Pass -Compiler <path to i686-w64-mingw32-clang++.exe>. See docs/BUILD.md.' }
New-Item -ItemType Directory -Force -Path build/generated,$OutputDirectory | Out-Null
node tools/embed-assets.mjs build/generated/font.hpp
if($LASTEXITCODE){throw 'Asset embedding failed'}
node tools/embed-updater.mjs build/generated/update_worker.hpp
if($LASTEXITCODE){throw 'Update worker embedding failed'}
$imgui='vendor/imgui-1.92.9b'
$minhook='vendor/minhook-1.3.4'
$source=@('src/sources/client_layout.cpp','src/sources/client_source.cpp','src/sources/appearance_native.cpp','src/sources/appearance_model.cpp','src/sources/appearance_weapon.cpp','src/sources/camera_native.cpp','src/sources/quick_cast_native.cpp','src/sources/chat_timestamps_native.cpp','src/sources/game_skin_layout_native.cpp','src/sources/personal_item_frame_native.cpp','src/sources/source_core.cpp','src/sources/event_tap.cpp','src/touch_store.cpp')
$hooks=@('-x','c++',"$minhook/src/buffer.c","$minhook/src/hook.c","$minhook/src/trampoline.c","$minhook/src/hde/hde32.c",'-x','none')
$options=@('-std=c++20','-O2','-static','-Wall','-Wextra','-Wno-unused-parameter','-DIMGUI_DISABLE_DEMO_WINDOWS','-DIMGUI_DISABLE_DEBUG_TOOLS','-DIMGUI_IMPL_WIN32_DISABLE_GAMEPAD','-Isrc','-Iinclude','-Ibuild',"-I$imgui")
$sources=@('src/runtime.cpp','src/mod_startup.cpp','src/mod_updates.cpp','src/ui.cpp','src/world_boundary.cpp','src/settings.cpp','src/icons.cpp','src/history.cpp','src/checkpoint.cpp','src/updater.cpp',"$imgui/imgui.cpp","$imgui/imgui_draw.cpp","$imgui/imgui_tables.cpp","$imgui/imgui_widgets.cpp","$imgui/backends/imgui_impl_dx9.cpp","$imgui/backends/imgui_impl_win32.cpp")
$options+="-I$minhook/include"
& $Compiler @options '-DFTOOLS_BUILD_DLL' '-shared' @sources @source 'src/native_host.cpp' @hooks 'src/ftools.def' '-Wl,--kill-at,--exclude-all-symbols' '-ld3d9' '-lcomctl32' '-limm32' '-ldwmapi' '-lgdi32' '-lgdiplus' '-lshell32' '-lshlwapi' '-lwinhttp' '-o' "$OutputDirectory/FTools.dll"
if($LASTEXITCODE){throw 'FTools DLL build failed'}
node tools/verify-binary.mjs "$OutputDirectory/FTools.dll"
if($LASTEXITCODE){throw 'FTools binary verification failed'}
& $Compiler @options '-shared' 'src/startup_loader.cpp' 'src/startup_loader.def' '-Wl,--kill-at,--exclude-all-symbols' '-o' "$OutputDirectory/version.dll"
if($LASTEXITCODE){throw 'Startup loader build failed'}
& $Compiler @options '-municode' '-mwindows' 'preview/main.cpp' 'src/settings.cpp' '-ld3d9' '-lshell32' '-o' "$OutputDirectory/FTools-preview.exe"
if($LASTEXITCODE){throw 'FTools preview build failed'}
& $Compiler @options 'tools/release_probe.cpp' 'src/updater.cpp' '-lwinhttp' '-o' "$OutputDirectory/FTools-release-probe.exe"
if($LASTEXITCODE){throw 'Release channel probe build failed'}
& $Compiler @options '-municode' @hooks 'tools/source_probe.cpp' @source '-o' "$OutputDirectory/FTools-source-probe.exe"
if($LASTEXITCODE){throw 'Source probe build failed'}
& $Compiler @options '-municode' @hooks 'tools/attach_game.cpp' @source '-o' "$OutputDirectory/FTools-attach.exe"
if($LASTEXITCODE){throw 'Game attach helper build failed'}
New-Item -ItemType Directory -Force -Path "$OutputDirectory/licenses" | Out-Null
Copy-Item -LiteralPath "$imgui/LICENSE.txt" -Destination "$OutputDirectory/licenses/ImGui-LICENSE.txt" -Force
Copy-Item -LiteralPath "$minhook/LICENSE.txt" -Destination "$OutputDirectory/licenses/MinHook-LICENSE.txt" -Force
Copy-Item -LiteralPath assets/fonts/OFL.txt -Destination "$OutputDirectory/licenses/Manrope-OFL.txt" -Force
Copy-Item -LiteralPath LICENSE,INSTALL.txt -Destination $OutputDirectory -Force
if($Tests) {
    & $Compiler @options '-UNDEBUG' 'tests/mod_updates_test.cpp' '-o' 'build/FTools-mod-contract-tests.exe'
    if($LASTEXITCODE){throw 'Mod update export test build failed'}
    & './build/FTools-mod-contract-tests.exe' "$OutputDirectory/FTools.dll"
    if($LASTEXITCODE){throw 'Mod update export tests failed'}
    node tests/prepare_update_test.mjs
    if($LASTEXITCODE){throw 'Release metadata tests failed'}
    & $Compiler @options '-UNDEBUG' @hooks 'tests/game_skin_layout_test.cpp' '-o' 'build/FTools-game-skin-layout-tests.exe'
    if($LASTEXITCODE){throw 'Native game layout test build failed'}
    & './build/FTools-game-skin-layout-tests.exe'
    if($LASTEXITCODE){throw 'Native game layout tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/settings_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-settings-ui-tests.exe'
    if($LASTEXITCODE){throw 'Settings UI test build failed'}
    & './build/FTools-settings-ui-tests.exe' 'assets/fonts/FTools-Manrope.ttf'
    if($LASTEXITCODE){throw 'Settings UI tests failed'}
    & $Compiler @options '-UNDEBUG' @hooks 'tests/appearance_pose_test.cpp' 'src/sources/appearance_weapon.cpp' '-o' 'build/FTools-appearance-pose-tests.exe'
    if($LASTEXITCODE){throw 'Appearance pose test build failed'}
    & './build/FTools-appearance-pose-tests.exe'
    if($LASTEXITCODE){throw 'Appearance pose tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/respawn_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-respawn-ui-tests.exe'
    if($LASTEXITCODE){throw 'Respawn UI test build failed'}
    & './build/FTools-respawn-ui-tests.exe'
    if($LASTEXITCODE){throw 'Respawn UI tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/respawn_test.cpp' 'src/sources/source_core.cpp' 'src/settings.cpp' '-o' 'build/FTools-respawn-tests.exe'
    if($LASTEXITCODE){throw 'Respawn test build failed'}
    & './build/FTools-respawn-tests.exe' 'build/respawn-test-data'
    if($LASTEXITCODE){throw 'Respawn tests failed'}
    & $Compiler @options '-UNDEBUG' @hooks 'tests/camera_test.cpp' 'src/sources/camera_native.cpp' 'src/settings.cpp' '-o' 'build/FTools-camera-tests.exe'
    if($LASTEXITCODE){throw 'Camera test build failed'}
    & './build/FTools-camera-tests.exe' 'build/camera-test-data'
    if($LASTEXITCODE){throw 'Camera tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/camera_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-camera-ui-tests.exe'
    if($LASTEXITCODE){throw 'Camera UI test build failed'}
    & './build/FTools-camera-ui-tests.exe'
    if($LASTEXITCODE){throw 'Camera UI tests failed'}
    & $Compiler @options '-UNDEBUG' @hooks 'tests/chat_timestamps_test.cpp' 'src/sources/chat_timestamps_native.cpp' 'src/settings.cpp' '-o' 'build/FTools-chat-timestamps-tests.exe'
    if($LASTEXITCODE){throw 'Chat timestamp test build failed'}
    & './build/FTools-chat-timestamps-tests.exe' 'build/chat-timestamp-test-data'
    if($LASTEXITCODE){throw 'Chat timestamp tests failed'}
    & './build/FTools-chat-timestamps-tests.exe' 'build/chat-timestamp-expanded-test-data' '--expanded'
    if($LASTEXITCODE){throw 'Expanded chat timestamp tests failed'}
    & $Compiler @options '-UNDEBUG' @hooks 'tests/personal_item_frame_test.cpp' 'src/sources/personal_item_frame_native.cpp' '-o' 'build/FTools-personal-item-frame-tests.exe'
    if($LASTEXITCODE){throw 'Personal item frame test build failed'}
    & './build/FTools-personal-item-frame-tests.exe'
    if($LASTEXITCODE){throw 'Personal item frame tests failed'}
    & $Compiler @options '-UNDEBUG' @hooks 'tests/appearance_model_test.cpp' 'src/sources/appearance_weapon.cpp' 'src/sources/appearance_model.cpp' 'src/sources/source_core.cpp' '-ld3d9' '-o' 'build/FTools-appearance-model-tests.exe'
    if($LASTEXITCODE){throw 'Appearance model test build failed'}
    & './build/FTools-appearance-model-tests.exe'
    if($LASTEXITCODE){throw 'Appearance model tests failed'}
    & $Compiler @options '-UNDEBUG' @hooks 'tests/appearance_test.cpp' 'src/sources/appearance_weapon.cpp' 'src/sources/appearance_native.cpp' 'src/sources/source_core.cpp' 'src/settings.cpp' '-o' 'build/FTools-appearance-tests.exe'
    if($LASTEXITCODE){throw 'Appearance test build failed'}
    & './build/FTools-appearance-tests.exe' 'build/appearance-test-data'
    if($LASTEXITCODE){throw 'Appearance tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/appearance_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-appearance-ui-tests.exe'
    if($LASTEXITCODE){throw 'Appearance UI test build failed'}
    & './build/FTools-appearance-ui-tests.exe'
    if($LASTEXITCODE){throw 'Appearance UI tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/trade_test.cpp' 'src/sources/source_core.cpp' '-o' 'build/FTools-trade-tests.exe'
    if($LASTEXITCODE){throw 'Trade test build failed'}
    & './build/FTools-trade-tests.exe'
    if($LASTEXITCODE){throw 'Trade tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/trade_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-trade-ui-tests.exe'
    if($LASTEXITCODE){throw 'Trade UI test build failed'}
    & './build/FTools-trade-ui-tests.exe'
    if($LASTEXITCODE){throw 'Trade UI tests failed'}
    & $Compiler @options '-DFTOOLS_BUILD_DLL' '-UNDEBUG' 'tests/world_boundary_test.cpp' @source @hooks 'src/world_boundary.cpp' '-ld3d9' '-lcomctl32' '-lgdiplus' '-o' 'build/FTools-world-boundary-tests.exe'
    if($LASTEXITCODE){throw 'World boundary test build failed'}
    & './build/FTools-world-boundary-tests.exe' 'build/world-boundary-captures'
    if($LASTEXITCODE){throw 'World boundary tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/terrain_test.cpp' '-o' 'build/FTools-terrain-tests.exe'
    if($LASTEXITCODE){throw 'Terrain test build failed'}
    & './build/FTools-terrain-tests.exe' 'build/terrain-test-data'
    if($LASTEXITCODE){throw 'Terrain tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/leash_test.cpp' 'src/settings.cpp' '-o' 'build/FTools-leash-tests.exe'
    if($LASTEXITCODE){throw 'Pulling test build failed'}
    & './build/FTools-leash-tests.exe' 'build/leash-test-data'
    if($LASTEXITCODE){throw 'Pulling tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/leash_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-leash-ui-tests.exe'
    if($LASTEXITCODE){throw 'Pulling UI test build failed'}
    & './build/FTools-leash-ui-tests.exe'
    if($LASTEXITCODE){throw 'Pulling UI tests failed'}
    & $Compiler @options '-UNDEBUG' '-municode' 'tests/update_controller_test.cpp' 'src/updater.cpp' '-lwinhttp' '-o' 'build/FTools-release-controller-tests.exe'
    if($LASTEXITCODE){throw 'Update controller test build failed'}
    & "$PSScriptRoot/tests/update_worker_test.ps1" -Binaries $OutputDirectory -Controller 'build/FTools-release-controller-tests.exe'
    & $Compiler @options '-UNDEBUG' 'tests/calculator_test.cpp' '-o' 'build/FTools-calculator-tests.exe'
    if($LASTEXITCODE){throw 'Calculator test build failed'}
    & './build/FTools-calculator-tests.exe'
    if($LASTEXITCODE){throw 'Calculator tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/calculator_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-calculator-ui-tests.exe'
    if($LASTEXITCODE){throw 'Calculator UI test build failed'}
    & './build/FTools-calculator-ui-tests.exe'
    if($LASTEXITCODE){throw 'Calculator UI tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/updater_test.cpp' 'src/updater.cpp' 'src/settings.cpp' '-lwinhttp' '-o' 'build/FTools-release-tests.exe'
    if($LASTEXITCODE){throw 'Update checker test build failed'}
    & './build/FTools-release-tests.exe' 'build/update-test-data'
    if($LASTEXITCODE){throw 'Update checker tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/update_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-release-ui-tests.exe'
    if($LASTEXITCODE){throw 'Update dialog test build failed'}
    & './build/FTools-release-ui-tests.exe'
    if($LASTEXITCODE){throw 'Update dialog tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/core_test.cpp' 'src/settings.cpp' '-o' 'build/FTools-tests.exe'
    if($LASTEXITCODE){throw 'Core test build failed'}
    & './build/FTools-tests.exe' 'build/test-data'
    if($LASTEXITCODE){throw 'Core tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/placement_test.cpp' 'src/settings.cpp' '-o' 'build/FTools-placement-tests.exe'
    if($LASTEXITCODE){throw 'Placement test build failed'}
    & './build/FTools-placement-tests.exe' 'build/placement-test-data'
    if($LASTEXITCODE){throw 'Placement tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/auto_left_test.cpp' '-o' 'build/FTools-auto-left-tests.exe'
    if($LASTEXITCODE){throw 'Auto layout test build failed'}
    & './build/FTools-auto-left-tests.exe'
    if($LASTEXITCODE){throw 'Auto layout tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/checkpoint_test.cpp' 'src/checkpoint.cpp' 'src/history.cpp' '-o' 'build/FTools-checkpoint-tests.exe'
    if($LASTEXITCODE){throw 'Checkpoint test build failed'}
    & './build/FTools-checkpoint-tests.exe' 'build/checkpoint-test-data'
    if($LASTEXITCODE){throw 'Checkpoint tests failed'}
    & $Compiler @options '-UNDEBUG' '-municode' 'tests/startup_loader_test.cpp' '-o' 'build/FTools-startup-tests.exe'
    if($LASTEXITCODE){throw 'Startup loader test build failed'}
    & './build/FTools-startup-tests.exe' "$OutputDirectory/version.dll"
    if($LASTEXITCODE){throw 'Startup loader tests failed'}
    $retryFixture='build/startup-retry-fixture'
    New-Item -ItemType Directory -Force -Path $retryFixture | Out-Null
    Copy-Item -LiteralPath "$OutputDirectory/version.dll" -Destination "$retryFixture/version.dll" -Force
    & $Compiler @options '-shared' 'tests/startup_retry_stub.cpp' '-Wl,--kill-at' '-o' "$retryFixture/FTools.dll"
    if($LASTEXITCODE){throw 'Startup retry stub build failed'}
    & $Compiler @options 'tests/startup_retry_test.cpp' '-lversion' '-o' "$retryFixture/Neuz.exe"
    if($LASTEXITCODE){throw 'Startup retry fixture build failed'}
    $retryProcess=Start-Process -FilePath (Resolve-Path "$retryFixture/Neuz.exe") -WindowStyle Hidden -PassThru
    if(-not $retryProcess.WaitForExit(15000)) { $retryProcess.Kill(); throw 'Startup retry fixture timed out' }
    if($retryProcess.ExitCode){throw 'Startup retry fixture failed'}
    $modFixture='build/mod-startup-fixture'
    New-Item -ItemType Directory -Force -Path "$modFixture/mods" | Out-Null
    & $Compiler @options '-DFTOOLS_BUILD_DLL' '-shared' 'tests/mod_startup_stub.cpp' 'tests/startup_retry_stub.cpp' 'src/mod_startup.cpp' '-Wl,--kill-at' '-o' "$modFixture/mods/FTools.dll"
    if($LASTEXITCODE){throw 'Mod startup stub build failed'}
    & $Compiler @options 'tests/mod_startup_test.cpp' '-o' "$modFixture/Neuz.exe"
    if($LASTEXITCODE){throw 'Mod startup fixture build failed'}
    $modProcess=Start-Process -FilePath (Resolve-Path "$modFixture/Neuz.exe") -WindowStyle Hidden -PassThru
    if(-not $modProcess.WaitForExit(15000)) { $modProcess.Kill(); throw 'Mod startup fixture timed out' }
    if($modProcess.ExitCode){throw 'Mod startup fixture failed'}
    & $Compiler @options '-UNDEBUG' 'tests/loot_feed_test.cpp' '-o' 'build/FTools-loot-tests.exe'
    if($LASTEXITCODE){throw 'Loot feed test build failed'}
    & './build/FTools-loot-tests.exe'
    if($LASTEXITCODE){throw 'Loot feed tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/dds_test.cpp' '-o' 'build/FTools-dds-tests.exe'
    if($LASTEXITCODE){throw 'DDS test build failed'}
    & './build/FTools-dds-tests.exe'
    if($LASTEXITCODE){throw 'DDS tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/icons_test.cpp' 'src/icons.cpp' '-ld3d9' '-lgdiplus' '-lshlwapi' '-o' 'build/FTools-icon-tests.exe'
    if($LASTEXITCODE){throw 'Icon cache test build failed'}
    & './build/FTools-icon-tests.exe' 'build/icon-test-data'
    if($LASTEXITCODE){throw 'Icon cache tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/mouse_ownership_test.cpp' '-o' 'build/FTools-mouse-tests.exe'
    if($LASTEXITCODE){throw 'Mouse ownership test build failed'}
    & './build/FTools-mouse-tests.exe'
    if($LASTEXITCODE){throw 'Mouse ownership tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/placement_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-placement-ui-tests.exe'
    if($LASTEXITCODE){throw 'Placement UI test build failed'}
    & './build/FTools-placement-ui-tests.exe'
    if($LASTEXITCODE){throw 'Placement UI tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/loot_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-loot-ui-tests.exe'
    if($LASTEXITCODE){throw 'Loot UI test build failed'}
    & './build/FTools-loot-ui-tests.exe'
    if($LASTEXITCODE){throw 'Loot UI tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/statistics_test.cpp' '-o' 'build/FTools-statistics-tests.exe'
    if($LASTEXITCODE){throw 'Statistics test build failed'}
    & './build/FTools-statistics-tests.exe'
    if($LASTEXITCODE){throw 'Statistics tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/session_test.cpp' 'src/history.cpp' '-o' 'build/FTools-session-tests.exe'
    if($LASTEXITCODE){throw 'Session test build failed'}
    & './build/FTools-session-tests.exe' 'build/session-test-data'
    if($LASTEXITCODE){throw 'Session tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/event_collector_test.cpp' 'src/event_collector.cpp' '-o' 'build/FTools-event-tests.exe'
    if($LASTEXITCODE){throw 'Event collector test build failed'}
    & './build/FTools-event-tests.exe'
    if($LASTEXITCODE){throw 'Event collector tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/client_layout_test.cpp' 'src/sources/client_layout.cpp' '-o' 'build/FTools-client-layout-tests.exe'
    if($LASTEXITCODE){throw 'Client layout test build failed'}
    if($ClientExecutable){& './build/FTools-client-layout-tests.exe' ([IO.Path]::GetFullPath($ClientExecutable))}
    else {& './build/FTools-client-layout-tests.exe'}
    if($LASTEXITCODE){throw 'Client layout tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/source_test.cpp' 'src/sources/source_core.cpp' '-o' 'build/FTools-source-tests.exe'
    if($LASTEXITCODE){throw 'Source test build failed'}
    & './build/FTools-source-tests.exe'
    if($LASTEXITCODE){throw 'Source tests failed'}
    & $Compiler @options '-UNDEBUG' @hooks 'tests/source_hook_test.cpp' @source '-o' 'build/FTools-hook-tests.exe'
    if($LASTEXITCODE){throw 'Hook test build failed'}
    & './build/FTools-hook-tests.exe'
    if($LASTEXITCODE){throw 'Hook tests failed'}
    & $Compiler @options '-UNDEBUG' @hooks 'tests/source_binding_test.cpp' @source '-o' 'build/FTools-source-binding-tests.exe'
    if($LASTEXITCODE){throw 'Source binding test build failed'}
    & './build/FTools-source-binding-tests.exe' 'build/source-binding-test-data'
    if($LASTEXITCODE){throw 'Source binding tests failed'}
    & './build/FTools-source-binding-tests.exe' 'build/source-binding-test-data' '--expanded'
    if($LASTEXITCODE){throw 'Expanded source binding tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/presentation_hook_test.cpp' '-ld3d9' '-o' 'build/FTools-presentation-tests.exe'
    if($LASTEXITCODE){throw 'Presentation test build failed'}
    & './build/FTools-presentation-tests.exe'
    if($LASTEXITCODE){throw 'Presentation tests failed'}
    foreach($language in @('en','ru')) {
        $arguments=@('--smoke','--width','1280','--height','800','--settings',"build/smoke-$language/settings.ini",'--captures',"build/captures/$language")
        if($language -eq 'ru'){$arguments+='--ru'}
        $start=[Diagnostics.ProcessStartInfo]::new((Join-Path ([IO.Path]::GetFullPath($OutputDirectory,$PSScriptRoot)) 'FTools-preview.exe'))
        $start.UseShellExecute=$false
        $start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
        $start.WorkingDirectory=$PSScriptRoot
        foreach($argument in $arguments){$start.ArgumentList.Add($argument)}
        $process=[Diagnostics.Process]::Start($start)
        if(-not $process.WaitForExit(90000)) { $process.Kill(); throw "DLL integration smoke test timed out ($language)" }
        if($process.ExitCode){throw "DLL integration smoke test failed ($language), exit $($process.ExitCode). See build/preview-error.log."}
        Write-Output "DLL integration smoke test passed ($language)"
    }
}
Get-Item -LiteralPath "$OutputDirectory/FTools.dll","$OutputDirectory/FTools-preview.exe","$OutputDirectory/version.dll" | Select-Object Name,Length

if($Tests) {
    node tests/game_skin_import_test.mjs
    if($LASTEXITCODE){throw 'Game skin import tests failed'}
    node tests/chat_atlas_import_test.mjs
    if($LASTEXITCODE){throw 'Game appearance import tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/game_skin_test.cpp' 'src/settings.cpp' '-ld3d9' '-lgdiplus' '-o' 'build/FTools-game-skin-tests.exe'
    if($LASTEXITCODE){throw 'Game appearance test build failed'}
    & './build/FTools-game-skin-tests.exe' 'build/game-skin-test-data'
    if($LASTEXITCODE){throw 'Game appearance tests failed'}
    & $Compiler @options '-UNDEBUG' 'tests/game_skin_ui_test.cpp' 'src/ui.cpp' "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" '-o' 'build/FTools-game-skin-ui-tests.exe'
    if($LASTEXITCODE){throw 'Game appearance UI test build failed'}
    & './build/FTools-game-skin-ui-tests.exe'
    if($LASTEXITCODE){throw 'Game appearance UI tests failed'}
}
