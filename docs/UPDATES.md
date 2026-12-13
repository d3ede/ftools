# Updates and recovery

The t3 package uses the separate **flyff-modloader f2** runtime and
optional-update ABI v1. The loader owns root
`d3d9.dll`; FTools is `mods/FTools.dll`. Loader sources are not a build dependency.
See the loader's [releases](https://github.com/d3ede/flyff-modloader/releases) and
[protocol](https://github.com/d3ede/flyff-modloader/blob/main/docs/UPDATES.md).

## User controls

Updates are off by default. After installing the complete mod package, create an
empty `flyff-modloader.updates` beside `Neuz.exe` to opt in. To exclude only FTools,
create `mods/FTools.dll.updates-disabled`. Removing the global marker also blocks
installation of staged updates. No enabling marker is distributed in the ZIP.

The loader checks and downloads once per game launch on its background worker.
The verified DLL is installed **on a subsequent launch, before mods are loaded**.
The loaded DLL is never overwritten. There is no forced exit or hot reload.
Only the existing FTools DLL is replaced: the loader, FENB, settings, language,
profiles, farm checkpoints and local theme resources are outside the update.
Changed resources, dependencies or licenses require a manual full-package update.

The FTools dialog (Settings → Updates or the lower-left version) checks a separate
informational release feed and shows EN/RU notes. `automaticUpdates=0` remains the
default. Enabling that setting checks once on opening the panel; it does not
enable, disable or report the loader's independent background downloads. The
standalone preview never checks automatically. Panel download/rollback controls
remain disabled for `mods/`, so the old pair installer cannot run there.

## Release channels and ABI

The DLL exports the exact undecorated `FlyffMod_GetUpdateInfo` entry point. Its
size/ABI-checked descriptor follows the public layout in
`include/ftools/mod_updates.h`, is filled without networking or initialization,
and supplies `ReleaseBuild` derived from the sole version string in
`src/version.hpp`. Thus t3 has build 3, t4 has build 4, with no same-build update
or downgrade. Unreleased development builds decline enrollment.

The loader descriptor uses:

`https://github.com/d3ede/ftools/releases/latest/download/FTools-modloader-update.ini`

Its strict ASCII manifest describes the **raw DLL**, not the player ZIP:

```ini
format=1
build=3
size=<exact DLL byte count>
url=https://github.com/d3ede/ftools/releases/download/t3/FTools-t3.dll
sha256=<64 lowercase hexadecimal digits>
```

The panel instead uses `FTools-mod-update.ini` at the same latest-download base.
It retains the existing seven-field UTF-8 schema: `schema=1`, `version`, `archive`,
`bytes`, `sha256`, `notes.en`, `notes.ru`. Here size and hash describe
`FTools-tN-win32.zip`, and the URL is the exact versioned repository release path.
The generated feeds are deliberately named differently from the legacy
`FTools-update.ini`. A mod ZIP must never be published under that legacy feed.

Both implementations validate HTTPS with Windows certificate checks. The loader
also verifies exact size, SHA-256 and x86 PE shape before staging. The owner’s
release endpoint is the trust boundary; SHA-256 detects corruption, not an
independent publisher signature. Binaries are not Authenticode-signed. See the
loader contract for bounded requests, locking and transaction details.

## Recovery

The loader keeps one previous DLL under `mods/.updates/FTools.dll/previous.dll`.
If the replacement fails `LoadLibrary`, it restores the previous binary and
retries loading. This does not detect crashes or incorrect behavior inside a
successfully loaded mod. A locked target is left for a later attempt.

For manual rollback, close **all** clients, create
`mods/FTools.dll.updates-disabled`, and copy that `previous.dll` over
`mods/FTools.dll`. Keep user data and notices intact. A manual binary replacement
invalidates a pending update based on the old binary. With all clients closed,
a corrupt cache may be removed by deleting only `mods/.updates/FTools.dll/`.
Do not remove the mod, configuration or another mod's state.

## Migration and legacy t1/t2 recovery

The first migration is manual. Install the separate loader and extract the full
t3 ZIP directly into `mods/`, then remove only the old root `FTools.dll`
and a `version.dll` confirmed to belong to FTools. Preserve other tools and
`%LOCALAPPDATA%/FTools/`. Older local mod DLLs lacking enrollment also require one
manual upgrade. Do not mix startup methods or rename an old graphics proxy into
a mod. The legacy updater cannot migrate itself to the new layout. When a later
mod release becomes latest, a legacy channel check can return a missing-asset
error; it must not be redirected to a mod ZIP.

For an interrupted **legacy root installation** transaction, close all clients
and retain its root `FTools-update/`. From the game directory, its retained local
worker can recover the verified old DLL pair and notices:

```powershell
& ./FTools-update/worker.ps1 -Mode Recover -Root (Get-Location).Path
```

Do not run that worker against `mods/`. A damaged legacy backup must be replaced
manually using an original matching t1/t2 package before migration. Never delete
settings, history or checkpoints as an update-recovery step.

## Packaging and publication preparation

`release.ps1` requires a clean committed revision and runs `build.ps1 -Tests`.
The player ZIP contains exactly `FTools.dll`, `FTools-INSTALL.txt`, and four
license files below `FTools-notices/`. Extract it directly into `mods/`. It includes no root proxy, legacy
startup DLL, preview, game artwork, configuration or update-enabling marker.
Each ZIP entry is read back and hashed against the build output.

The candidate directory also holds the immutable `FTools-tN.dll`, the two
separate manifests, checksums, source revision and release notes. The native
panel parser checks its feed; `tools/check-modloader.ps1` validates the raw feed
using the actual loader parser and exercises replacement in a disposable tree.
The script does not publish, push, tag or install anything.

Publication is a separate owner action: verify the source revision, publish
the versioned raw DLL and player ZIP before making the manifests discoverable,
and attach `SHA256SUMS.txt`. Do not reuse a released build counter for different
bytes. Offer a DLL-only update only when its required resources and notices are
already installed. Do not offer a DLL-only feed for a release requiring a manual
package migration. After publication, validate both live feeds and asset hashes;
offline tests cannot establish actual GitHub delivery or live-game behavior.
