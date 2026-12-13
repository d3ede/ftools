# Host integration contract

## Native game appearance

The saved `gameSkin` key accepts `homesickness` (default), `original`, `gold` or
`mint`. Missing, unknown and malformed values preserve the installed appearance.
The native host applies theme textures around pretransformed and verified 2D draw calls and
restores stage zero immediately afterward. FTools' own rendering is excluded.
The host ABI, loader factory chain and COM identities are unchanged. No game files
are replaced and no client artwork is embedded in the DLL or tracked source.

Only explicit interface resource families under the host's `Theme/Default` are
considered. Full pixel comparisons against those local images identify textures;
addresses, dimensions or a blue tint alone do not identify interface content.
Natural and power-of-two padded/scaled images and common 16/24/32-bit RGB formats
are accepted. If needed, the renderer uses the client's already loaded D3DX
library to reproduce its triangle-filtered upload in system memory before
matching pixels. References are bounded to 96 variants/8 MiB with at most four
new conversions per frame. Compressed, unreadable, oversized and unrecognized
textures are skipped.
Eight uncached texture probes are allowed per frame; resource data is capped at
20 MiB per source/style set and replacement data at 24 MiB/192 textures. The
least recently used replacement is evicted as needed. Resource private-data tags
cache positive/negative results without retaining original textures. Switching themes
and device reset invalidate tags and release replacements. Homesickness bypasses
resource loading and draw-time texture work when no other preset has been selected.

Original and Gold read byte-preserved local assets from `FTools-skins/original/`
and `FTools-skins/gold/` beside the loaded DLL. Their image colors and alpha bypass
the Mint transform. Replacement uploads retain the native texture dimensions and
occupied rectangle, including native padding. Their UVs remain unchanged: XYZRHW
draws ignore fixed-function texture transforms. Different source atlas sizes are
mapped into that same native rectangle without changing window positions. This
preserves square equipment slots and the proportions of baked lettering.
Shared window and edit-box frames may arrive as a single texture assembled from
tiles. The adapter verifies its corners and full pixel footprint against known
tile sets before substituting the corresponding frame at the same dimensions.
It also locates the actual right and bottom corners when the upload has opaque
pixels outside the occupied rectangle.
Individual window backgrounds require a same-sized resource in the selected pack.
Identical installed images with several legacy names use canonical window tiles
before legacy aliases/control tiles, then sorted names. Additional client widgets
without an original counterpart use generated extensions. The Homesickness status
sprites also use extensions because their native field/gauge positions differ
from historical clients. These transformations retain sprite geometry and baked
labels; they never modify the imported Original/Gold files.
The supported status panel reuses Original's untouched atlas, or Gold's original
frame, empty gauges and four label patches aligned with the existing native
fields. Original RGB/alpha antialiasing is copied directly, including in Mint;
labels are neither hue-transformed nor redrawn with a replacement font. If the
required atlas cannot be identified, installed lettering is preserved. Its
abbreviations and language follow the supplied original resource pack.
Mint uses Gold's frames, controls and translucent surfaces with mint accents;
its extensions follow the same visual structure.
When a theme lacks artwork for the known Homesickness inventory slots, the
adapter styles the existing slot bounds, outlines and empty equipment
silhouettes separately. Gold and Mint use translucent wells and subdued
silhouettes. Item icons are drawn by the game as before. Other inventory layouts
and existing pack assets bypass this slot treatment.
Original and Gold can use `WndInventory3D.tga` as a source of equipment wells
and the watermark. The watermark blends into the live panel material. The
inventory search uses the theme's square close glyph in its native button states.
Gold uses the imported channel, filter and system icons and chat field, `ButtMainMenu.tga` for the
menu button, and the slot outline from `WndNewTaskBar.tga`. The client retains
its input hitboxes and draws labels, item icons and equipped objects. The menu
button atlas is applied only to the 20-pixel bottom-bar draw of the shared
bitmap, so windows that reuse it keep their own captions.
The action bar and chat field use translucent fills. Their draws, and recognized
composed dark frames, use source alpha even when a legacy draw would bypass it.
The previous blending and texture-stage state is restored immediately.
Navigator buttons use compatible imported artwork while retaining their native
placements. Fitting the Start menu preserves the top and bottom artwork.
Scrollbar arrows, rail, caps and thumb are centered on the native axis. Their
sprites keep their existing antialiasing and click targets.

Gold and Mint restore light ordinary text on their dark panels. A bounded list of 32
screen regions is collected from matched pretransformed draws. The Start menu
also supports readable vertex buffers and a bounded scissor or viewport fallback. A
monochrome glyph texture, including alpha-only font masks, and fixed-function
texture/diffuse state must also be verified.
A small pixel shader lightens dark neutral letters inside those regions. Gold
also warms blue penny digits within the recognized inventory's currency strip.
A new panel frame resets the previous panel's text region, including when its
original texture is left in place. The shader requires
Pixel Shader 3.0 and Windows' `d3dcompiler_47.dll`; compilation is local, once per
theme/device lifetime. Constants and shader state are restored after each draw.
Unsupported draw formats or shader states are skipped, so text coverage must be
checked in the actual game, including vertex-buffer-only window rendering.

For local texture diagnostics, create `FTools-theme-diagnostics.enable` inside
`FTools-skins/` before starting the game. The renderer writes at most 128 probe
entries to `theme-render.log` in that directory. The log contains texture
dimensions, formats, match outcomes and small pixel samples. For unmatched
16-bit composite textures with a native frame or chat signature, the renderer
saves up to eight local TGA files in the same folder. Remove the marker
before the next launch to disable it.

These presets do not import v19 panel layouts. Verify live
resource upload formats, complete window coverage, readability and graphics-wrapper
behavior before claiming game compatibility.

## Host lifecycle

`include/ftools/api.h` defines a versioned C ABI for embedding hosts. `DllMain`
disables thread notices and, only in `Neuz.exe` when loaded from `mods/`, starts
a worker for native-host attachment. The worker waits for window/world readiness
outside the loader lock. Other hosts retain explicit initialization.
Ordinary initialization neither connects a source
nor installs native hooks. Explicit source/native-host entry points are optional;
see [SOURCES.md](SOURCES.md) for their exact-build checks and current limitations.

The experimental developer helper can load the DLL without changing game files.
A separate optional `version.dll` loader supports startup from the game directory;
see SOURCES.md for installation and remaining live checks. FENB remains an
independent project; never rename FTools to `d3d9.dll` or replace a foreign DLL.

## Lifecycle

All calls belong on the device/window thread, outside the Windows loader lock.
The host owns the window and device and must keep them alive until shutdown.

1. Call `FTools_Initialize` with exact struct size and ABI version 1, the window,
   device and optionally a private settings path. Use flags 0 in production.
   `gameAssetRoot` may point to the installed client's image folder root. If it is
   null, images are sought relative to the host executable's folder. Only
   `Theme/Default/ButtMoney.tga`, `Item/itm_GolGolSeed.dds` and `Item/Itm_SysSysScrPerin.png` supply currency
   icons. Confirmed item metadata can also load safe DDS/TGA/PNG basenames from
   `Item/`, with bounded dimensions and a 128-entry cache. No game images are shipped. Missing/unsupported
   files use vector fallback icons. Managed icon textures survive normal DX9 Reset.
2. Each frame, call `FTools_Render` inside a valid BeginScene/EndScene pair after
   the game's rendering and post-processing. Use the appropriate final target;
   do not route overlay draw calls back through effect classification.
3. Call `FTools_BeforeReset` before device Reset. Call `FTools_AfterReset` only
   after Reset succeeds. Rendering stays disabled while the device is lost.
4. Call `FTools_Shutdown` before destroying the device/window or unloading the DLL.

FTools creates a private ImGui context and restores the previous context around
every operation. It uses a removable `SetWindowSubclass` callback, not replacement
of another module's WndProc. The DX9 backend restores graphics state and transforms;
the runtime additionally preserves render target 0 and the depth surface. These
properties do not establish compatibility with an untested graphics wrapper.

Native attachment returns `HRESULT_FROM_WIN32(ERROR_NOT_READY)` before a verified
character and the in-world HUD exist. It creates no probe device or hooks in this
state; the startup worker retries after login without consuming a login timeout.

F10 toggles the panel without repeat and suppresses the native F10 system menu.
In arrangement mode, Escape applies positions, requests an immediate settings
save and returns to the panel; the explicit Cancel button and F10 discard the
draft. Outside arrangement, Escape closes the panel except when a popup is open. Menus capture message-based
input; WASD and Space press/release gestures pass to the game unless a text/numeric field
owns the press. Ownership persists through release, including menu/field changes.
Passive overlay bodies do not capture input. Arrows accept ordinary clicks through
separate control windows; a gesture stays with the side that received its press
through release. Opening the menu alone does not enable overlay dragging.
Hold Alt over a widget to drag it.
Arrangement mode hides the main panel temporarily and enables overlay interaction.
Key releases for keys forwarded before opening are preserved. Cursor decrements
are bounded and balanced on close, focus loss, reset and shutdown.

Game-side polling/raw input behavior and simultaneous ownership with another menu
still require testing. Use one mod's menu at a time until coordination is verified.

## Data and server policy

Production initialization contains no synthetic statistics. An independently
approved data adapter may push `FToolsSnapshot` values with
`FTools_SubmitSnapshot`; the interface does not discover their source. The preview
flag is developer-only and used by the separate test application. No preview
label is drawn in the interface, at the owner's request. Production initialization
does not generate any synthetic data.
The snapshot contains cumulative session penya and gained XP percentage points;
the host must account for level crossings. Currency is stored as an unsigned
64-bit integer. The owner confirmed 100,000,000 penya per perin. Conversion only
formats a value; it does not exchange currency or send gameplay input. Positive
item deltas can populate the bounded detail feed. Decreasing counters establish
a fresh baseline, never a negative item notification. The feed displays signed
item changes. Farm's latest penya uses `Item/itm_GolGolSeed.dds`, with an original
vector coin-stack fallback; Total penya uses the native bag. Native XP changes
stay in the farm widget, while the latest signed wallet change appears above
session Total penya, then confirmed mob kills. Total penya is received income minus
wallet debits, including conversions and transfers, and is marked incomplete when
expense coverage is unavailable; unknown zero values show a dash. Exact one-perin credits are excluded from the latest gain
and gross income. The ellipsis adds blue total session XP below the latest gain
and gross penya/hour; the header arrow only collapses the widget. Penya changes
are not displayed in the loot feed. Fixed right-hand icon columns follow the
amounts; k/kk/kkk formatting retains exact integers in tooltips. Expenses travel through an
internal source field; the public snapshot/telemetry ABI is unchanged, and generic
push sources have unknown expenses. The explicit native adapter reads known
fields and hooks native handlers; no gameplay events are inferred from pixels.

`FTools_SubmitTelemetry` is an additive extension; the original initialization and
snapshot ABI/version 1 remain accepted. Set both outer and nested snapshot sizes
and ABI versions. It adds cumulative confirmed `missedHits` and absolute
`experienceToNextLevel` (-1 if unavailable/max level). Landed `hits` includes
critical hits. Source counts must be atomic and monotonic; the critical-hit delta
cannot exceed the landed-hit delta. Send a sample approximately every second,
including unchanged heartbeats during idle. The first sample establishes a
baseline; existing totals are not counted as newly observed events.
`killedMobs` is a separate cumulative confirmed count. `capabilities` explicitly
marks known misses, criticals, remaining XP and kills using the `FTOOLS_HAS_*`
flags. An absent capability means unavailable, never a confirmed zero. Kills
must not be inferred from hits, XP gains or loot.

`src/statistics.hpp` is source independent and retains 301 one-second buckets.
Sample weight decreases linearly to zero over 300 seconds. Rates use the matching
time exposure; lifetime totals remain separate. Hit rate is hits/(hits+misses),
miss rate is its complement, critical rate is critical/hits. Idle does not invent
worse accuracy: old samples fade and percentages become unavailable when no
attacks remain. A new farm segment after at least 300 idle seconds does not
average in the preceding AFK interval.

The published view changes at most once per five seconds. XP/hour additionally
uses exponential smoothing with a 30-second time constant. ETA requires at least
30 seconds since the first XP gain and three positive gain samples in the recent
window. It uses current remaining XP and rounds up to 30 seconds. Level crossings
update remaining XP without decreasing cumulative earned XP. After 300 seconds
without XP, the pace is zero and ETA unavailable. Legacy snapshots still support
recent rates/crit percentage but cannot provide hit/miss rates or ETA. Device
resets preserve statistics; their clock is independent of FPS.

The native profile does not provide a confirmed pre-bonus reward or a complete,
synchronized multiplier. Farm details displays an unavailable XP-without-bonuses
row and localized explanation. No guessed normalization or schedule-based x2
detection is applied. See [EXPERIENCE.md](EXPERIENCE.md).

`FTools_ControlSession` accepts START/PAUSE/RESUME/STOP on the host thread. The
session starts idle; a source sample alone never starts farming. Only Running
intervals advance the stopwatch and accumulate deltas. Source samples continue
updating the baseline while paused/stopped; they cannot later leak paused gains
into the result. Refresh the source at control boundaries when available.
The farm rolling model uses active session time, so explicit pauses freeze it while
ordinary inactivity during Running still causes the requested five-minute decay.
An independent wall-clock combat model publishes DPS and hit/miss/critical rates
before Start, during Pause and after Finish. Per-mob damage is also independent
of farming; only session Total damage obeys Running boundaries. Native per-target
identity and completeness remain the source's responsibility.
Stop saves history. Generic push/preview hosts without a verified character
retain the previous finish-on-shutdown behavior. Verified client sessions instead
checkpoint Running/Paused state per character and resume with fresh source
baselines; shutdown and disconnect do not finish them. Offline time is excluded.
Only explicit Stop archives such an active session. See SESSIONS.md for storage
and failure behavior.
Control boundaries force an immediate view update; normal periodic publication
remains limited to once per five seconds. Duplicate
or invalid transitions return E_UNEXPECTED. The UI shows source fields only when
their explicit capabilities are known. `history.tsv` is stored beside settings,
using atomic replacement; unreadable histories are protected until Retry can
load them. The UI lists the latest 100, but older saved records remain in the file.

## Additive gameplay and source APIs

`FTools_SubmitGameplay` retains all existing ABI 1 layouts and adds independent
capabilities for incoming damage/hits, dodges, blocks, attempts, loot and interval
peak. Set outer, base and snapshot sizes/versions. Loot is limited to 128 unique
nonzero item IDs, with optional null-terminated UTF-8 names. The API validates
incoming counters: blocks cannot exceed hits; hits plus dodges cannot exceed
attempts. A missing capability means unknown, never a measured zero.

`FTools_ConnectSource` takes an explicit PID and optional `FTOOLS_SOURCE_EVENTS`.
Call it on the window thread after initialization, with production flags 0.
Read-only mode can inspect a separate verified process; events mode is in-process
only. Push submissions are rejected while a source is connected. Source polling
runs about once per second, also while the panel is closed. Manual boundaries
force a poll, and Start/Resume return S_FALSE if a current baseline is unavailable.
Provider changes checkpoint a verified character's active session before rebasing
the source. A generic session without that identity is finished instead. Character
changes save the previous character and load only the new character's checkpoint;
same-character object changes do not reset totals. Waiting/logout suspends the
active clock and establishes a fresh baseline on return. Other source errors
invalidate completeness without subtracting retained totals.
SOURCE_CONNECTED/SOURCE_ERROR state bits expose availability.

`FTools_DisconnectSource` disables native hooks and saves the verified character's
active farm without archiving it. Source errors appear through localized UI status. For native hooks the
DLL and disabled trampolines remain pinned until process exit, so an embedding
host must not promise unload/replacement before restarting the game.

The optional `game_host.h` attach/detach functions run outside the loader lock on
a helper thread and marshal runtime lifecycle to the window thread. The renderer
bootstraps through system DX9 presentation, then uses per-device/swap-chain method
tables and disables bootstrap hooks. It preserves targets/depth/viewport/state
and uses a private ImGui context. Continuing presentation, visible overlays and
F10 panel opening were confirmed manually in the supported client; native-host
Reset and full graphics-mod compatibility remain unverified. See SOURCES.md for
the exact verification scope. Manual attachment must be repeated after a game
restart unless the separate optional startup loader is installed.

The user authorized temporary event hooks for this implementation. This does not
establish server approval. No network interception, automated gameplay or
anti-cheat bypass is implemented. No files in a real installation are overwritten
by the build or developer helper.
