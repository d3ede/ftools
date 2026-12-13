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

The current FTools DLL also self-starts when loaded by `Neuz.exe` from `mods/`.
`src/mod_startup.cpp` starts a worker; `src/startup_worker.hpp` shares window/world
readiness and retry handling with the legacy `version.dll` loader. Neither path
loads libraries or waits under the loader lock. The preview and explicit host
API retain their existing initialization behavior. `mod-startup` tests load a
fixture DLL directly from `mods/`, without `version.dll`, exercise not-ready
retries and verify that the module stays pinned until exit. Both build entry
points include this test. The separate `flyff-modloader` project builds its own
proxy; it is not vendored, linked or built by FTools. Copy only `FTools.dll` and
the required license notices to the modloader's `mods/`, not the legacy loader.
The optional `FlyffMod_GetUpdateInfo` export enrolls release builds in the
flyff-modloader f2 update ABI v1. The loader remains a separate runtime install,
not a source dependency. It replaces only FTools.dll on a later launch when the
user opts in. The panel checks a separate informational mod feed and never runs
the legacy pair installer from `mods/`. See [UPDATES.md](UPDATES.md).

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
Every DLL build verifies the x86 PE architecture, exact fifteen ABI exports and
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
`--game-assets <client-folder>` (read-only currency images, portraits and spawn resources; no game-process collection).
`--source-pid <pid>` instead selects a real read-only source and disables every
synthetic sample. It cannot be combined with `--smoke`. This mode supplies only
the fields available to external reads, not in-process combat/loot events.
Use F10 to open its production panel. See [SOURCES.md](SOURCES.md) for explicit
native-host commands, supported client ABI and remaining live checks.
For reproducible automated checks use `--smoke --settings build/check/settings.ini
--captures build/check/captures`; keep both destinations under ignored build data.
GUI executables must be waited on explicitly when testing from PowerShell;
`build.ps1 -Tests` does this and checks their exit codes.

## Local interface resources

Original and Gold require local client artwork; public source and ordinary builds
do not include it. Import an original client's `Theme/Default` directory or its
`default.res` into an ignored build directory:

```powershell
node tools/import-game-skin.mjs original '<classic-client>/Theme/Default' build/local-skins/FTools-skins/original
node tools/import-game-skin.mjs gold '<gold-client>/Theme/Default' build/local-skins/FTools-skins/gold '<gold-client>/Icon'
```

Directory input merges default.res with loose files. A loose file wins if both
sources contain the same name. To use the packed artwork alone, pass the path
to default.res directly. Both standard indexes and compact v0.01 indexes without
timestamps are validated before output. Limits are 512 resources, 2 MiB per file
and 24 MiB in total.

The importer accepts plain/encrypted resource containers, copies only interface
BMP/TGA families, the inventory trash DDS and allowlisted menu icons from the optional
`Icon` directory, and records per-file SHA-256 in `provenance.json`. Image bytes are
not decoded/re-encoded or recolored. Item and skill DDS files are excluded. Gold
uses `ButtNormal00.tga` for four-state caption-button chrome and `slot03.tga` for
the queue launch control. The Gold importer also accepts an optional 32×32 `RegisterMoney.tga`.
Gold fits the bag into the 19×20 currency control. Mint and Gold packs without
that image keep the built-in purse. Small quantity controls use a narrower bevel around
the client glyphs. Inventory tools use pixel glyphs with transparent black padding
inside the native frame dimensions. The item grid preserves native quantity
outlines, while an overlapping tooltip still gets its own text contrast.
Fixed window bitmaps register text bounds like tiled panels. The dark themes share text coverage for nested
windows and use bounded shader passes for mixed glyph sheets and buffered
edit and tooltip primitives. Click targets retain their native layout.
`WndNewCharacter01.tga` supplies the Gold sheet palette for the client's separate
character backing. Native attachment slots reuse the Gold taskbar cell artwork.
Explicit `Icon_Hunter_*` menu resources and the 128 `Icon_CoolTime_*` masks are
adapted locally; no world, item or ability artwork is recolored. Cooldown masks
retain their coverage and timing, and are recognized at their native 16 × 16 size.
Menu icons are accepted only in the original 32 × 32 A1R5G5B5 or DXT1 DDS formats, with the
client's magenta color key. Other themes do not receive Gold menu icons.
If the Gold system-button atlas is present,
a separate `ftools-chatsystem-toggle.tga` duplicates its four original states into
the client's six-state order, without scaling or changing any pixel.
`adaptations.json` records its source hash, state mapping and output hash. Reimport
into a new empty directory to prepare this native-chat dependency. Unsupported
atlas formats abort before any output is written. The importer refuses nonempty output, oversized inputs,
ambiguous names, malformed indexes and output outside ignored repository build
directories. No executable files are copied or run. Keep imported client assets
out of Git and public FTools packages. For an explicitly requested local install,
the prepared `FTools-skins` directory belongs beside `mods/FTools.dll`; importing
alone does not install anything or replace the game's `Theme/Default` files.
Missing historical counterparts receive generated extensions; client-specific
status sprites retain their native gauge/label layout. The imported files remain
unchanged. Mint requires the Gold pack and uses the same adaptation pipeline and native layout.
Warm accents are recolored only after Gold composition, retaining its alpha and
geometry, including direct-loaded chat controls and client-specific extensions.
Gold/Mint text contrast requires Pixel Shader 3.0 and the Windows system
`d3dcompiler_47.dll`; native vertex-buffer-only windows still need a live check.

### Optional reference chat controls

A reference Gold atlas can supply the four original send-button states (46 × 23
pixels each) and the thin 20 × 16 macro glyph. The separate extractor takes an
already decoded local RGBA atlas and its original sprite metadata:

```powershell
node tools/import-chat-atlas.mjs '<base_v19 RGBA file>' '<sprites.json>' build/local-skins/FTools-skins/gold
```

It checks `ui/buttinput.png` and `ui/wndbuttmacrochat.png` against their original
`ui/base_v19.png` texture, dimensions and untrimmed bounds, then copies the exact
pixels to `ftools-chatsend.tga` and `ftools-chatmacro.tga`. The provenance manifest
records input/output hashes and crop rectangles. Existing outputs are refused;
no network access, image synthesis or resizing is performed. Keep these assets
local too. The native macro canvas holds the first 15 of its 16 rows.

The send control is enabled only with the separately verified native chat
notification handler and the correctly sized atlas. A native button click is
forwarded once to the edit control's existing Enter notification. Ordinary Enter,
other controls, channel selection and client validation remain native. The input
field reserves the full 46 × 23 button area, and the renderer changes its backdrop
only while the native adapter reports that layout active. Disabling the theme
restores the original control rectangles, artwork and visibility. Offline tests
cover relocation, malformed bindings, actual x86 detours, resize/move restoration,
nonoverlapping targets, exact atlas pixels and the rendered text/caret/arrow layers.
They do not replace a live-game input and appearance check.

## Checks

Game-appearance checks cover named settings round-trips, legacy/malformed defaults,
language/position isolation, EN/RU selection and status text, native texture identity,
full-image matching, padded textures, 16-bit input, alpha/color-key preservation,
world-texture rejection, unchanged native UVs, binding restoration, reset and real DX9/Ex
devices. Gold glyph tests render dark text across inside/outside panel boundaries
and verify that constants, textures and shaders are restored afterward. Node tests
verify unchanged imported bytes/hashes, plain/encrypted archives, binary exclusion,
bounds, destination restrictions and preservation of existing output.
Status regression checks compare literal Gold label-atlas pixels and their
Mint hue transform after upload; both retain the same glyph coverage and alpha.
Resource checks compare complete Gold/Mint output images, including composed
pet slots, and exercise cache invalidation when switching between both themes.
The importer also accepts the original `ButItem` purchase/calculator controls.
Native surface-call tests cover scoped border, selection and caret colors before
wrapper rendering. Text tests cover sibling panel scopes, native control origins,
hover rows, exclusion outside the owner, and PM header palettes. Native owner
lookups are bounded to 512 control origins per frame and eight child levels.
Cooldown tests preserve quarter-mask order and UVs, remove
the separate white wash only in a verified hotbar cell and align all four quarters
with the fitted icon. The local mask sequence is not timing or gameplay logic.
Rendered non-power-of-two sprites are compared against the installed appearance
for natural, padded and scaled uploads, including square slot proportions.
An optional read-only resource check is available after `-Tests`:
`./build/FTools-game-skin-tests.exe build/game-skin-test-data '<client-folder>' '<prepared>/FTools-skins'`.
Append an output directory such as `build/game-skin-captures` to save PNGs of
the substituted inventory, character, chat and taskbar textures. These
captures use the same substitution code as the game and run without logging in.
It loads the installed allowlisted BMP/TGA images into test textures, verifies
each theme and reports resources without counterparts. If the client D3DX DLL
is present, the harness also replays triangle-filtered equipment, item-cell and
action-bar uploads in 16- and 32-bit formats. The harness also checks composed
inventory, character, chat, portal and vendor frames. A separate DX9 chat replay
combines the backdrop, five channel controls, native macro button, a synthetic
Tahoma sample in English/Russian, and an input caret. It checks glyph coverage
and the input baseline and can save `gold-chat-input.png`. This completed frame
is exported as opaque RGB with a PNG round-trip check, so a viewer cannot blend
its already-composited scene a second time. Individual texture exports retain
their alpha. This is a fixture, not an in-game screenshot or a verification of
native input hit targets or Gold widget layout.
The native chat adapter is separate from texture substitution. Its optional ABI
binding cross-checks the chat constructor/destructor, vtable, resize/initialization
methods, chat SetWndRect/OnDraw and native rectangle/texture setters; missing or ambiguous matches disable
this adapter. Only Gold enables it. It retains native resize limits and puts a
six-pixel non-client border outside the input/control rectangles. On activation
only, overlapping chat is moved above the visible taskbar (native IDs 936–938);
manual dragging is not repeatedly docked. Pure SetWndRect moves preserve control
textures and relative rectangles, avoiding restore/reapply flicker. The native
OnDraw resize-transition reset of history geometry and extra history-only shade
are suppressed; the original Gold WndTile300–311 pixels supply one backdrop.
The adapter changes the existing child controls through their own rectangle setters,
and restores saved textures, rectangles and visibility when disabled. It does not
construct replacement chat messages or forward clicks to synthetic widgets. The
legacy lock, move-lock and help controls are hidden in this layout. A Gold send
button and the full Gold taskbar/window layout are not implemented by this adapter.
`FTools-game-skin-layout-tests.exe` exercises the adapter against native-ABI mock
objects: bounds and nonoverlapping control rectangles, 70 viewport combinations
from 300 × 60 to 8180 × 8180 (outer bounds up to 8192), original atlas dimensions, idempotence, theme restoration,
resize callbacks, same-address recreation, last-error preservation and malformed
objects, including real x86 detours in the isolated test process. It also checks
non-client border hit routing, resize-direction transitions, 200 consecutive
SetWndRect moves without texture reloads, initial docking, and free manual movement
back across the taskbar. These are isolated ABI tests, not live mouse-input tests. The optional
resource replay also exports `gold-native-chat-input.png`, using this shared layout
and the original-size Gold channel atlases. It verifies EN/RU sample glyphs, the
caret, and first-frame substitution of the macro icon after native Gold controls
consume the ordinary texture probe budget. Up to four additional small-control
probes are reserved per frame; full pixel matching still rejects unrelated images.
These checks do not establish live-game click or visual correctness.

Button tests preserve localized raster captions; taskbar tests reject a false
slot beside the action arrow. The harness verifies both rejection
of unrelated images and first-draw inventory skinning after eight item uploads.
Live-game draw coverage remains a
separate check. No assets are copied into tracked source or the distribution.

Respawn checks cover bounded client resource decoding, giant and boss ranks, map
portrait coordinates, server/channel binding cross-checks, coherent channel reads,
per-channel deadlines through switching/loading, queued kills from another channel,
cross-server isolation and background expiry, spawn ambiguity and missing data,
kill attribution, duplicate
deaths, early respawn/re-kill replacement by boss type and map, distant roaming,
multiple spawn locations/populations, last-known interval fallback, stale-event
rejection, countdowns, capacity, character isolation
and persisted settings. UI checks
cover EN/RU channel headers, background channel restoration, bounds, content-based
boss overlay widths, right alignment, animated collapse/expansion,
visibility and placement. Boss input checks cover header dragging, wheel and
scrollbar interaction without Alt, first-press routing, held
gestures, passive row clicks and hidden/collapsed hit regions. Live boss
kills and server respawn timing still require in-game verification.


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

Trade window offsets are extracted and cross-checked against the constructor's three consecutive vector fields, its vtable/notification handler, the response reader and the class control inside that window's initializer. Unrelated constructors are ignored; conflicting valid candidates are rejected. Fixtures move both the fields and the receiver's vector access, and reject inconsistent layouts. Snapshot, tooltip and seller actions share the discovered offer offset. To validate a real local client before installing, run `./build.ps1 -Tests -ClientExecutable '<client>/Neuz.exe' -Compiler '<toolchain>/bin/i686-w64-mingw32-clang++.exe'` (or set CMake's `FTOOLS_CLIENT_EXECUTABLE`). The file check fails if trade or full native item details do not bind; it cannot silently count an unavailable trade adapter as a pass.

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
Client-layout tests also cover the expanded-window client ABI, reject mixed or
ambiguous hit-handler variants and validate its six-argument notification paths.
Native forwarding and chat replay/scroll fixtures run separately for both ABI
variants. Source fixtures check the shifted farm counters, gift state and vendor
owner fields. The explicit local-file check requires every supported optional
native adapter, including appearance, gift and shop hooks.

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
a new `dist/release-tN-<revision>/` directory (or a new explicit
`-OutputDirectory` below `dist/`). Its candidate assets are:

- `FTools-tN-win32.zip`: extract directly into `mods/`. Contains `FTools.dll`, `FTools-INSTALL.txt` and four
  license files under `FTools-notices/`;
- `FTools-tN.dll`: the same DLL as the archive's mod, for loader downloads;
- `FTools-modloader-update.ini`: raw-DLL build/size/URL/SHA-256;
- `FTools-mod-update.ini`: panel version/notes and ZIP size/URL/SHA-256;
- `SHA256SUMS.txt`, plus local review files `source-revision.txt` and `RELEASE.md`.

No root proxy, legacy startup DLL, preview, attach/probe tool, user configuration,
game artwork or opt-in marker enters the ZIP. Namespaced notices avoid replacing
another mod's license files. Every archive entry is read back and hashed; source
changes during the build cause an error. The native parser checks the panel feed.
The release never generates the old `FTools-update.ini` pair-installer channel.

For explicit interoperability verification, supply a separate loader checkout
and an adapted graphics mod. These are optional test inputs, not dependencies of
the ordinary FTools build; their source/installations are not modified:

```powershell
./tools/check-modloader.ps1 -Compiler '<toolchain>/bin/i686-w64-mingw32-clang++.exe' -ModloaderSource '<loader-checkout>' -GraphicsMod '<adapted-FENB.dll>' -FTools '<candidate>/FTools-tN.dll' -Manifest '<candidate>/FTools-modloader-update.ini'
```

The script compiles the loader's actual parser/updater, checks the generated
FTools descriptor and feed, stages/replaces a DLL with injected local responses,
checks preservation and opt-outs, runs loader recovery cases, then builds an
isolated loader and verifies the combined FENB/FTools DX9/Ex chain. Outputs stay
under FTools `build/`; no real game is used. It makes no network requests.

Publication is separate. Publish the immutable versioned DLL and ZIP before
making the two manifests discoverable, and include checksums. Only offer the
DLL feed when required resources/notices are already compatible. Never reuse a
public version/build for changed bytes. The local source revision and release
notes are review inputs; packaging does not push, tag or publish. After actual
publication, verify both live feeds/assets. The panel probe with no arguments
checks the mod feed; an explicit local manifest path performs an offline check.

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

Before treating appearance support as verified, check all eight slots in the game,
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
icon with the same tint. These eight textures are lazy, retained and independent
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
while both chat display options are off. Direct chat deliveries are distinguished from history
replay by their verified return address. Unobserved historical messages receive
no invented timestamp.

Toggling the setting uses the native history replay, preserves a scrolled-up
position, and removes prefixes when disabled. Chat window recreation is checked
at most four times per second while enabled. The `chat-timestamps` fixture checks
local formatting, live and replayed messages, byte-preserved Cyrillic text,
non-chat exclusion, bounds, argument/last-error preservation, toggle restoration,
scroll and saved settings. Relocation fixtures reject a changed parser ABI.

### Guild chat contrast

`contrastGuildChat` defaults to off; `guildChatColor` selects one of three saved
opaque RGB presets (Mint, Sky blue, Golden sand), with Golden sand as the fallback for invalid
indices. The UI shows a localized sample and waiting/unsupported/error states.
It shares the registered main-chat parser with timestamps, but either option
can be enabled independently. Native notification channel `0x10` identifies
guild messages; history replay uses the parallel channel vector whose operands
are checked against the discovered history manager. No text or color heuristics
identify the channel. The expanded client's validated rich-message wrapper keeps
the channel context across copied fragments around item links; native link
metadata and rendering remain intact. Missing guild bindings do not disable
timestamps. Changes replay retained history and preserve a scrolled-up position;
disabling restores the native colors. The existing chat fixture checks all three
presets, matching-color non-guild messages, non-chat exclusion, copied fragments,
timestamps together/independently, restoration and settings validation on both
window layouts. Live game rendering and item-link interaction still need
verification in the supported client.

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

### Weapon appearance

The eighth saved slot (`appearance.item.7`) selects weapon mesh resources. Older
settings keep this slot empty. Existing slot numbers, real inventory records and
native look IDs are unchanged. The empty cell uses the installed inventory
weapon raster, recolored by the existing silhouette loader.

The optional weapon binding verifies the native model-name resolver and element
loader through independent call sites, the preview model manager, model-table
layout and x86 returns. A synchronous thread-local scope substitutes only the
filename argument for parts 9/10 on the exact local model or independent preview
model. Native attachment indices and the real weapon property remain intact; no
attack animation, attack timing, damage, skill, upgrade, equipment or network
state is replaced. No models or textures are bundled. Empty hands and shields
receive no additional meshes. Missing model entries fail closed; load failure
falls back to the original mesh. Scope nesting restores the previous context.

Out-of-scope weapon loads on the watched local model invalidate its appearance
revision. The existing 100 ms poll then restores the selection without continuous
rebuilds. Other models and threads receive original filenames. The native fixture
checks real item/look preservation across weapon-style sentinels, restoration,
paired attachment parts, foreign models, nested scopes, last-error handling,
missing models, saved settings and independent native refreshes. Preview fixtures
exercise weapon selection with the world override off. In-game combat animation,
resource compatibility and second-client visibility still require manual checks.

Leveofan's Crossbow (item 5495) uses its right-hand grip, movement, shooting and
skill animations during rendering. An owned skeleton loads visual motions from
the client's bounded motion-name table. Running uses the ordinary bow's
`AtkRun-13` while retaining the crossbow's right-hand weapon grip.
Bow skills use their crossbow counterparts;
other skill motions use the crossbow's generic skill animation. Emotes retain
their resource, and flight/transformed models bypass the adapter. The preview
uses the same right-hand grip.

The adapter verifies the renderer, effect renderer, attachment helper, model-name
resolver and the client's optimized `AnimateBone` ABI (current frame in `xmm3`,
six stack arguments). Authentic bones are evaluated first. A synchronous scope
borrows visual motion pointers, rescales visual frames to the real action phase,
and changes only the rendered weapon attachment. Original motion/frame fields,
bones and attachment transforms are restored before returning. Gameplay action
IDs, motion events, inventory and real attack/cast duration are never replaced.
The separate glow pass borrows the visual bones from that draw.
The verified wing renderer borrows the same completed spine matrices for its
synchronous attachment draw, then restores authentic bones even on exceptions.
Stale motion/frame caches, other actors, flight and foreign threads pass through.

Optional weapon glow saves `appearance.weaponGlow.element` (0 native, 1 fire,
2 water, 3 wind, 4 lightning, 5 earth) and `appearance.weaponGlow.level` (1–20).
The saved UI order is independent of native arcane types: water uses type 10
and flag `0x20000`; lightning uses type 8 and flag `0x10000`. The executable
fixture checks their native resource-switch destinations, and the pose fixture
checks the selected water/lightning crossbow filenames.
During the local owner's synchronous effects draw only, the right weapon mesh's
element bits select the native arcane type, and its effect-level argument selects
strength. Original mesh flags, regular upgrade level, actor and inventory remain
authentic outside that draw. Levels 1–2 use the minimum visible native level 3;
the native intensity thresholds are 3, 6, 11, 16 and 20. No selected mesh is needed.
Glow changes do not rebuild the character or reload its motion catalog. Empty
hands, hidden meshes, other actors/threads and unsupported clients pass through.

Crossbow elemental and arcane effects keep native type/strength/upgrade inputs.
Both use the `fly_wfx_*_crossbow_lv_*` files for all five elemental families;
upgrade type does not switch them to the separate mixed-color resource set.
The supported native helper emits bow resources 2225–2254; only that range is
redirected to the crossbow file aliases 2195–2224. Discovery checks the native bow
resource base, and the fixture exercises the IDs observed in the running client.
Their model IDs are absent from this client's registry even though the SFX files
exist. Thread-local factory/name scopes borrow the native SFX descriptor and load
the crossbow files with distinct cache IDs; no global model entry is edited.
Resetting the skin causes the native effect cache to reload its original resource.
The native fixtures verify both sexes, shooting/casting/movement, exact ABI/frame
restoration, original gameplay state, exceptions, grip and duplicate-weapon
isolation, all effect families, scope exit and foreign threads/models. Passing a
client folder to the pose fixture also checks the 30 selected native glow files. Live-game
visual and second-client verification remain required.

Motion-name catalogs are read in chunks no larger than the native reader's
64 KiB limit. The pose fixture uses that same limit with a larger catalog and
rejects an unreadable later chunk without retaining a partial visual model.
