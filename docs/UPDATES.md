# Updates and recovery

The mint update dialog opens from Settings → Updates or the version in the panel
footer. English and Russian share stable widget IDs. It displays the installed
and channel versions, release notes and check/download/ready/error states.
Notifications appear only while the panel is open. Close/Later, Escape and F10
leave the active farm session intact.

Automatic checking is opt-in (`automaticUpdates=0` by default). When enabled it
runs once on opening the panel during each game run; the standalone preview
never checks automatically and does not offer installation. Downloads and
rollback require an explicit action. There is no periodic request loop.

## Release channel and verification

The trusted channel in `src/update_channel.hpp` is:

`https://github.com/d3ede/ftools/releases/latest/download/FTools-update.ini`

Public tags are `t1`, `t2`, … with no `v` prefix. The installed version is defined
only in `src/version.hpp`. The checker follows up to five HTTPS redirects between
the official repository's release paths and GitHub's `release-assets`/`objects`
download hosts. Credentials, alternate ports, fragments, TLS downgrades, cookies
and authentication are rejected. Windows certificate validation remains enabled.
WinHTTP runs on one owned worker; destruction cancels and joins it before DLL
unload. Individual operations have three-second timeouts and body reads check a
15-second budget; this is not a hard whole-transaction deadline. An in-flight
request may delay shutdown until its timeout. No networking runs in the frame loop.

`FTools-update.ini` is UTF-8 `key=value`, with LF or CRLF and an optional BOM. It
requires each of these seven keys exactly once:

```ini
schema=1
version=tN
archive=https://github.com/d3ede/ftools/releases/download/tN/FTools-tN-win32.zip
bytes=<exact ZIP byte length>
sha256=<64 lowercase hexadecimal digits>
notes.en=<single-line English notes>
notes.ru=<single-line Russian notes>
```

The example is a schema, not a valid manifest. Version numbers are positive
uint32 values without leading zeroes and are compared numerically. Metadata is
limited to 16 KiB; each nonempty language's notes are at most 4096 UTF-8 bytes.
Invalid UTF-8, controls, duplicate/unknown keys and unexpected archive URLs are
rejected. Archives are limited to 64 MiB. `tools/prepare-update.mjs` derives the
size and SHA-256 from the final ZIP and notes from `docs/releases/tN.json`.

The trust boundary is the owner's GitHub release channel and HTTPS delivery.
SHA-256 detects corrupted or mismatched downloads; it is not a separate author
signature. Binaries are not Authenticode-signed.

## Download, apply and rollback

The embedded, locally generated PowerShell worker downloads the ZIP in the
background. It never executes a script from the archive. It checks the exact
byte length, SHA-256 and an exact seven-entry allowlist:

- `FTools.dll` and `version.dll`;
- `INSTALL.txt` and `LICENSE`;
- `licenses/ImGui-LICENSE.txt`, `licenses/MinHook-LICENSE.txt` and
  `licenses/Manrope-OFL.txt`.

Duplicate entries, additional files, path traversal and oversized expanded
payloads are rejected before extraction. DLLs must be x86 PE images with the
expected main/loader roles. The startup loader includes an FTools identity
marker; unrelated `version.dll` files cannot be used as a rollback baseline.

After verification the panel prompts for exit. Settings and native farm
checkpoints must save successfully before download/rollback or the close action.
The worker waits for the original host PID and creation time, then waits for the
DLL pair to become writable. Do not launch another client until the completion
message. If another instance keeps files locked, the operation fails rather than
forcing it to exit.

The dedicated `FTools-update/` directory contains a lock, bounded status and error
files, the local worker, staging data and **one** previous rollback snapshot.
Status includes a controller token, so an old state cannot be mistaken for a
new operation. Status readers allow atomic replacement, and writers retry brief
sharing conflicts. All managed binaries and notices are copied and verified
before the previous backup is superseded. A transaction journal precedes replacement.
Failure attempts to restore the complete prior set. Rollback copies from its
snapshot, so a failed restoration does not consume the backup. Settings, history,
checkpoints, game assets and other mods are outside the managed file list.

Windows PowerShell 5.1 or later, Internet access and write access to the install
directory are required. No administrator privileges or global policy changes are
requested. The child is hidden and can finish after the game exits.

## Recovery

If interrupted, close **all** game instances before doing anything else. Keep
`FTools-update/`; it contains the verified prior files and journal. A later panel
opening detects a pending transaction and schedules recovery after exit.

For manual recovery, open PowerShell in the game directory and run the retained
local worker with the game closed:

```powershell
& ./FTools-update/worker.ps1 -Mode Recover -Root (Get-Location).Path
```

This validates the rollback snapshot before restoring the DLL pair and notices.
It needs no download. If the backup is damaged, it is rejected without using it;
download the official ZIP and replace both DLLs and notices manually instead.
Do not delete user data under `%LOCALAPPDATA%/FTools/`. A restrictive script policy
may require the normal manual ZIP update rather than running recovery code.

## Packaging and checks

`release.ps1` requires a clean committed source revision and a released version,
runs `build.ps1 -Tests`, packages only the allowlisted files, reads every ZIP
entry back and checks its hash. It generates `FTools-update.ini` and
`SHA256SUMS.txt`, then validates the manifest with the actual C++ parser.
It does not push, publish, tag or install anything.

The tests use injected transports and disposable installations under ignored
`build/`. They cover redirects/URL policy, metadata, numeric versions, preferences,
single-worker checks, cancellation, every dialog state in EN/RU, disabled actions,
ZIP validation, DLL roles, paired replacement, automatic rollback after an
injected second-file failure, journal recovery and preservation of user/other-mod
files. `FTools-release-probe.exe` checks a local manifest (one path argument) or
the live official channel (no arguments). Live update delivery and actual game
exit/restart remain separate from offline transaction tests.
