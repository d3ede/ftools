# Building FTools

The current DLL targets Windows x86 and Direct3D 9 because the intended game
client uses that ABI. It is not a graphics proxy or a FENB plugin. Build output
does not touch any installed game or neighboring repository.

## Reproducible inputs

- C++20 compiler: LLVM-MinGW `20261104`, UCRT distribution, i686 target.
- Node.js for `tools/embed-assets.mjs` (built-in modules only).
- PowerShell 7 for `build.ps1`.
- Dear ImGui `1.92.9b`: required core files and Win32/DX9 backends are vendored,
  unmodified, with the MIT notice.
- MinHook `1.3.4`: unmodified upstream headers/sources, AUTHORS and license are
  vendored; `FTools-provenance.json` pins the commit and source archive hash.
- Manrope static weight 650, derived from the tracked variable source. See
  `assets/fonts/README.md` for source hash, license and regeneration instructions.

Keep portable toolchains in ignored `.tools/` or pass a compiler explicitly.
No global environment/toolchain changes are necessary.

```powershell
./build.ps1 -Tests -Compiler '<toolchain>/bin/i686-w64-mingw32-clang++.exe'
```

The script produces `dist/FTools.dll`, the separate `dist/version.dll` startup
loader, `dist/FTools-preview.exe`, the explicit
developer tools `FTools-source-probe.exe` / `FTools-attach.exe`, and third-party
notices in `dist/licenses/`, with `LICENSE` and `INSTALL.txt`. It also builds the
developer `FTools-release-probe.exe` channel/manifest checker. The font and approved transparent mint logo are
embedded in ignored generated headers (`font.hpp` and `logo.hpp`), so installed
font or logo files are not needed at runtime. Both build entry points regenerate
these headers from the tracked assets. The update worker is embedded from
`tools/update-worker.ps1` into `build/generated/update_worker.hpp`; never edit the
generated header. Player packages are assembled by `release.ps1`, not by archiving
the entire build output. The project is MIT licensed; client compatibility and
server-policy limitations remain documented in the README.
Every DLL build verifies the x86 PE architecture, exact fourteen ABI exports and
absence of external portable-toolchain C++ runtime dependencies.

## Preview

```powershell
./dist/FTools-preview.exe
./dist/FTools-preview.exe --ru
```

The developer preview dynamically loads the actual DLL and renders it over an
abstract DX9 scene. By default it has no connection to the game. Synthetic data
is confined to this test mode. At the owner's request, the menu and overlays do not contain a
preview label or development notices. The window is titled "FTools".
Settings default to `dist/preview/`.
`--ru` selects Russian and saves that selection in the isolated preview settings.
An explicitly supplied `--game-assets` folder is remembered in `game-assets.path`
beside those preview settings. That file is local and ignored, not a portable
default. Runtime icons in a real host fall back to its executable directory.

Optional parameters: `--width 1280 --height 800`, `--settings <path>`,
`--game-assets <client-folder>` (read-only currency images, no game data collection).
`--source-pid <pid>` instead selects a real read-only source and disables every
synthetic sample. It cannot be combined with `--smoke`. This mode supplies only
the fields available to external reads, not in-process combat/loot events.
Use F10 to open its production panel. See [SOURCES.md](SOURCES.md) for explicit
native-host commands, supported client ABI and remaining live checks.
For reproducible automated checks use `--smoke --settings build/check/settings.ini
--captures build/check/captures`; keep both destinations under ignored build data.
GUI executables must be waited on explicitly when testing from PowerShell;
`build.ps1 -Tests` does this and checks their exit codes.

## Checks

Trade-search checks cover bounded native snapshots, UTF-8/CP1251 names, malformed
rows and concurrent changes, native shop counts and the separate penya/perin price
fields, mixed-currency comparisons, overflow bounds, exact stack totals, Latin/Cyrillic matching, combined
filters, numeric multi-column sorting, favorites and stale selections. Discovery
checks moved/rebased optional trade bindings and rejects patched or conflicting
references. The native response hook test verifies thiscall forwarding, response
generation and last-error preservation. UI tests cover EN/RU input, reset, refresh,
pending seller-action isolation, popup filters, a listing viewport above 75% of the
content height, item rows and small viewports. Native rich-tooltip fixtures
verify x86 calls, owned constructor/destructor lifetime, color runs, CP1251/UTF-8,
truncated buffers, bounds and stale row rejection without changing the native
tooltip singleton. Preview data is synthetic;
server refresh, native receiver visibility, original item tooltips and seller
conversations require a separate live-game check. Ordinary builds never install
into a game folder.

Pulling checks cover hit-anchor updates, partial observations, combat retention,
departure/re-admission, margins, shared-region geometry, settings round-trip and
EN/RU tab and passive-overlay bounds. Terrain checks exercise bounded resource
decoding, height interpolation, missing tiles, sampled contours and sloped projection.
World-boundary checks use a real DX9 device and the native forwarding hooks: world
phase selection, depth occlusion, UI ordering, missing-depth/foreign-viewport rejection,
state/stream restoration, reset, pulse and green/amber/red captures.
See [PULLING.md](PULLING.md) for the live-game verification boundary.

The DLL also links the Windows system `winhttp` library for the update checker;
there is no additional vendored dependency. The official channel uses GitHub Releases.
Update tests use an injected offline transport and cover strict metadata,
numeric `tN` ordering, saved preferences, asynchronous requests, retries,
cancellation and EN/RU dialog states at multiple viewport sizes. The PowerShell
transaction suite verifies ZIP contents, checksums, DLL roles, paired replacement,
rollback/recovery and preservation of settings and unrelated files. See
[UPDATES.md](UPDATES.md) for the feed contract and installation boundary.

`-Tests` runs settings round-trip, language persistence, corrupt-value bounds,
failed save, responsive bounds, frame-rate-independent animation, exact integer
currency conversion and k/kk/kkk formatting (including boundary/overflow cases),
independent statistics-background persistence and catalog checks.
Placement tests cover draft isolation during other settings saves, reset/cancel,
explicit apply and file round-trip, unchanged language/visibility/preferences,
abandoned drafts, save failure and viewport constraints after resizing. The
placement draft preserves existing damage/farm x/y keys. Loot adds a bottom-right
anchor; the timer adds a top-center anchor. Visibility and whole-widget opacity
are independent of the placement draft. Manual Save or Escape applies positions immediately and disables automatic left
stacking; Cancel and F10 discard the draft without changing the policy or other preferences.
Damage/farm `.open` keys replace the old `.expanded` semantics: missing new keys
show the widgets, while new collapsed preferences persist.
The ImGui input test drags a widget body without Alt, cancels while the mouse
remains held, checks that saved positions cannot leak from that drag, and then
verifies normal Alt-dragging, menu-only drag isolation and header-only collapse.
This test acknowledges texture uploads without a GPU; it checks input/state, not visual rendering.
Additional tests check bottom-anchored feed order, fade/expiry, duplicate event
sequences, exact unsigned amounts and safe metadata; bounded RGB/DXT1/3/5 DDS
decoding; client-HUD clearance and stack bounds; complete UI/game mouse gesture
ownership; WASD/Space ownership across text-field/menu changes; independent first-click farm details, Alt/body display order,
language-popup stacking and zero-opacity controls;
immediate menu position reset,
top-center placement controls, manual collapse-follow baseline preservation and
default main-panel size restoration;
active checkpoint recovery with fresh baselines; wallet expense pause/rebase/overflow
and v1–v3 history/v1 checkpoint migration; and loader forwarding/unsupported-host
isolation. Touches checks cover the optional random-option binding, repeat rolls,
removal, costume classification, attack-speed units, persistent totals across
reconnects and character changes, shared writes, retry, unreadable files and
collection when the farm event stream reports an error. Awakening checks cover
single and multi-property equipment results, duplicate properties and results,
malformed updates, isolation from Touches, retry and restored totals. A separate offscreen import-time host checks readiness retries without
detaching; synthetic samples reject login/character-only states before a world HUD
exists. New native XP/quantity/wallet events require
live verification beyond these synthetic checks. Item images are read from the
explicit client asset root with a bounded cache, never embedded or distributed.
The statistics test injects time and cumulative samples without sleeping: steady
XP pace/ETA, level crossings, sparse samples, hit/miss/crit denominators,
five-second publication, gradual AFK decay, exact 300-second outcome counts,
critical/block bounds for unclassified finishing hits, outgoing/incoming isolation, counter resets,
invalid/out-of-order samples and legacy sources with unknown fields.
They also check live combat before Start, during Pause and after Finish while
session damage remains bounded by Running intervals.
Checkpoint checks preserve nonzero recorded totals and incomplete coverage across
restore and a fresh source baseline; they do not promote old unknown flags.
Session/history tests cover manual boundaries, excluded paused gains, clock
changes, source resets, exact integer persistence, retained old records, CRLF,
format migration, overflow and failed saves. The independent event collector
tests run separately. Client-source tests cover XP transitions, raw counters,
native outcomes, money, loot limits and character/object changes; the hook test
checks the x86 calling convention, forwarding and removal using its own function.
Client-layout tests exercise moved code/data and rebased images, resource changes,
ambiguous/patched signatures, conflicting references and invalid PE sections.
Source tests also decode through moved globals. A separate event-binding test
installs all eight event hooks and all three notification hooks on its own
functions.
It checks selective screen filtering with chat, item receipts and wallet totals
preserved in floating-text, center-notice and combined native routing modes,
thiscall/stdcall forwarding, last-error preservation, stop/restart and
changed-binding rejection. UI input tests toggle loot-popup visibility in both
languages; settings tests cover saved and legacy preferences.
For an explicit read-only, offline check of a local executable, run
`./build/FTools-client-layout-tests.exe <client-executable>` after `-Tests`. This
maps file sections into disposable test memory without launching the client; it
does not establish live gameplay compatibility.
Presentation tests preserve public/private method slots and RTTI, check foreign
ownership, and exercise a real DX9 device while its method table is substituted.
It then runs the actual DLL in a DX9 host in EN and RU: F10/repeat/Escape,
device reset via resizing, renderer state preservation, shutdown/reinitialize,
production/preview isolation, gameplay ABI validation and source rejection. Render-target captures are
written under `build/captures/`. Interactive visual checking remains necessary.

A CMake entry point is also provided for Windows x86 (MSVC: `-A Win32`).
Set `BUILD_TESTING=ON`, build and run CTest for core checks. This path must be
verified with the selected compiler before claiming it is tested. The PowerShell
LLVM-MinGW path is the primary local verification entry point.

## Player release

With the public version set in `src/version.hpp`, `Unreleased=false`, and all
source changes committed:

```powershell
./release.ps1 -Compiler '<toolchain>/bin/i686-w64-mingw32-clang++.exe'
```

The script builds and runs the full suite from that clean revision, then writes
`dist/FTools-tN-win32.zip`, `dist/FTools-update.ini` and `dist/SHA256SUMS.txt`.
Only the two DLLs, installation text and four license files enter the player ZIP.
No preview executable, attach/probe tools, local settings, game images or build
cache is included. Each archive entry is read back and hashed; source changes
during the build cause an error. The native parser checks the generated manifest.

Publication is separate: push the source, tag the tested revision as `tN`, and
attach all three assets to a GitHub release with that tag. Keep version numbers
continuous and never replace a published version with different binaries. Test
the live channel using the built `FTools-release-probe.exe` after publication.

## Appearance verification

`build.ps1 -Tests` and CTest include appearance catalog/slot validation, gender
checks, English/Russian name and ID filtering, saved settings, temporary inventory
view restoration (including an exception), native-hook isolation from other actors
and preview models, disabling/resetting, and EN/RU UI tests with clipped icon loads.
The optional model builder is discovered independently; an unsupported builder
disables only appearance changes. `FTools-client-layout-tests <client-executable>`
verifies its binding offline without loading or running the executable.

The tab reads the client item property table in batches of at most 256 IDs and
checks its two-millisecond budget between IDs. It pauses scanning when closed,
loads no model library into FTools, and reuses the bounded visible-item icon cache.
The metadata limit is 32,768 cosmetic entries; exceeding it reports a catalog error
instead of silently presenting a complete list. The catalog covers items present
in the client, independently of server shop availability.

Before treating appearance support as verified, check all seven parts in the game,
including initially empty slots, male/female items, real equipment changes, model
recreation, world changes, reconnects, turning the feature off, and a second client
observing the unchanged server appearance. Offline native fixtures and UI previews
do not establish these results. Do not install test binaries over a real game.

The character preview discovers the client inventory model factory, motion setup
and drawing helper independently. It uses an owned model and a detached actor
snapshot; the live actor, inventory references and attached models are never
substituted for preview rendering. Selected cosmetics are applied to that owned
model even when the world override is disabled. The target is at most 512 x 512
and redraws at about 30 frames per second while unchanged and visible; changes
refresh immediately. Only visual equipment changes rebuild the model;
durability/counter changes do not. Closing the view,
disconnecting, closing the game window or resetting the device releases preview
resources. All render targets, depth, transforms, viewport, scissor, stream state
and native model matrices are restored after a draw.

The native inventory may use a DX9 device wrapper while the presentation hook
receives its underlying device. The preview verifies their shared back buffer
using temporary resource private data, then frees that marker. Native model calls
keep the game's wrapper; preview textures and state capture use the presentation
device so the UI receives native texture handles. Unrelated devices are rejected.
This check runs only when either device changes.

Empty equipment cells use small raster silhouettes cropped from the installed
inventory artwork and recolored mint at load time. Wings use an installed item
icon with the same tint. These seven textures are lazy, retained and independent
of item-cache eviction; no game artwork is bundled. Appearance edits request an
immediate settings save. Saved enabled selections reapply after the login gap
when a new local actor/model becomes ready, without reopening the page.

`appearance-model` tests exercise the adapter with a real DX9 render target and
native-call fixtures: independent actor/equipment data, appearance with the world
override disabled, rotation, target resizing, state/global restoration, invalid
items/gender, and ownership cleanup. UI tests check rotation separately from slot
selection. Client layout tests verify optional renderer discovery under relocation
and rejection of a changed calling convention. These checks do not establish the
actual client's visual result: native character rendering still requires in-game
verification. Standalone UI previews do not manufacture a replacement character.

Enabled wing selections also check the native attachment pointer and item ID in
the existing 100 ms appearance poll. Replacement or removal of that attachment
requests a rebuild even when the main actor/model identity is unchanged. Stable
attachments do not rebuild. No inventory or selected settings are overwritten.

### Native chat timestamps

`chatTimestamps` defaults to off and persists in settings. The optional client
binding cross-checks the main chat replay routine, its history manager, and the
shared rich-text parser through independent call sites and calling conventions.
Unsupported bindings leave the setting available with a localized status.

The notification observer retains at most 768 pointer/content fingerprints and
local `[HH:MM]` arrival times, without copying message bodies into a log. Formatting
is restricted to the registered main chat's text object. Native message colors,
formatting arguments and return values pass through unchanged; notification,
speech and network text are not modified. The general parser hook is disabled
while the option is off. Direct chat deliveries are distinguished from history
replay by their verified return address. Unobserved historical messages receive
no invented timestamp.

Toggling the setting uses the native history replay, preserves a scrolled-up
position, and removes prefixes when disabled. Chat window recreation is checked
at most four times per second while enabled. The `chat-timestamps` fixture checks
local formatting, live and replayed messages, byte-preserved Cyrillic text,
non-chat exclusion, bounds, argument/last-error preservation, toggle restoration,
scroll and saved settings. Relocation fixtures reject a changed parser ABI.

## Alternative camera

The saved Settings switch is off by default. Optional, independently validated
client bindings cover the world camera update, projection setup and all three legacy
centered mouse-ray paths (objects, actors and terrain). Unsupported bindings disable only
this option. No fixed executable addresses are used. The shared off-axis projection
moves the character down by up to 9% of viewport height without changing field of
view, yaw or pitch. Framing fades near the character and for near-vertical views.
Legacy mouse rays receive the matching viewport correction; HUD input is untouched.

Distance recovery uses elapsed time and remains inside the native collision result
on its current ray. Contraction and manual zoom changes are immediate. It does not
replace native collision detection or promise to eliminate every camera jump.
State resets on world/player changes, long frame gaps and teleports; temporary
eye edits are restored before the next native update and on disabling/disconnect.
The native projection rebuild prevents accumulated offsets. Disabled mode installs
no camera hooks. The developer preview shows the setting and waiting status; it
does not simulate a live game camera.

Camera tests cover time-step invariance, collision contraction/recovery bounds,
manual zoom, pitch/yaw preservation, projection/picking alignment, context resets,
settings persistence, native ABI forwarding/restoration and EN/RU UI input.
Offline executable discovery verifies all optional bindings against the supplied
client without launching it. Interactive checks in the game, at multiple zooms
and angles and near trees/walls, remain necessary, including all mouse picking
paths, labels, culling, minimap and graphics-wrapper compatibility. Builds do not
install into the game automatically.

The native camera's heading-follow flag is not a readiness gate: the normal
on-foot path writes one, and the flight path can write zero. Native fixtures
exercise both values and require the shared projection to move in both modes.
Settings distinguishes a missing world from waiting for the first camera frame,
and shows a positive active status only after both native hooks have applied.
EN/RU UI fixtures verify the actual status text, including the absence of the
world-waiting message once initialized.
