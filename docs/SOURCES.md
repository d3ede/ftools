# Explicit client source

The native profile discovers a compatible x86 ABI in the loaded executable. It
reads bounded PE sections once per connection and requires unique instruction
anchors for eight handlers, the player singleton, XP thresholds, window list,
farm vtable and item properties. Absolute operands and relative calls supply the
actual loaded addresses, including the object lookup and registry. Independent
references must agree; code must be in readable executable sections, mutable
globals in writable non-executable data, and the farm vtable in read-only data
with an executable first entry. Section ranges, architecture and image bounds
are checked. Temporary code snapshots are released after discovery.

There is no file hash, timestamp, fixed file/image size or legacy-address
fallback. Resource-only changes and relocated compatible code/data can pass;
missing/ambiguous anchors, patched prologues and inconsistent references fail
before event hooks are installed. Native field offsets, calling conventions and
packet layouts still describe the supported ABI: arbitrary recompilation or
structure/protocol changes are not guaranteed compatible. Runtime coherence,
capacity and value checks remain enabled. No client binaries or captured player
data are distributed.

## Acquisition

`FTools_ConnectSource` requires an explicit PID. It never scans processes or saves
the PID in settings. Read-only mode opens the process for query/read access and
reads bounded known structures. It supplies level/XP position and, when running,
the built-in farm window's raw damage, penya and kills. Smoothed display counters
are never used. Closing/pausing that window makes those fields unknown.

`FTOOLS_SOURCE_EVENTS` works only inside the current verified client. MinHook
installs eight temporary function hooks: hit, death, inventory receipt, item
deserialization, currency update, main-inventory quantity update, XP update and
item-attribute update. A separately validated random-option update binding
enables Goddess Touch statistics on supported clients.
Original arguments, archive positions and return behavior are forwarded unchanged. There is no packet interception, input
automation, OCR, anti-cheat bypass or write to game files. Native code patches
are restored on disconnect. This is not read-only memory access.

Callbacks perform bounded reads and enqueue at most 4,096 records. The render
thread drains them roughly once per second and at manual session boundaries.
No per-hit files, unbounded logs or background process scans run in normal use.
Overflow, invalid data and unsupported profiles become source errors rather than
silently complete totals. Reconnect starts a fresh baseline. A persistent
character change starts a new source generation; the native runtime checkpoints
the previous character's active farm and restores only the new character's own
checkpoint. Object-ID changes for the same character preserve source totals.

## Meaning and limits

The opt-in pulling observer has a separate bounded contact queue and samples
only actors damaged by the current player, using the discovered object lookup.
It runs independently of statistics polling. It does not identify spawn anchors
or prove aggro ownership. See [PULLING.md](PULLING.md).

| Field | Native meaning |
| --- | --- |
| Outgoing/incoming damage | Final client attack amounts involving the selected player; misses add no damage. The death handler supplies remaining HP, not overkill. NPC kills require the selected player as final attacker. Party/shared kill credit is not inferred. |
| Per-mob damage | `mobDamage`, `mobId` and `mobDamageKnown` describe the most recently attacked confirmed non-player combat actor. Up to 128 recent actors are tracked separately, so returning to a retained target restores its observed total. A death retains its final total; subsequent reuse of that ID starts again. PvP or unknown classification makes this field unavailable. The counter runs independently of farm controls and is not the UI-selected target before an attack. Player object changes clear the recent-target cache while retaining lifetime damage. |
| Hits/misses/criticals | Native attack flags. A death packet has no critical/block metadata. Recent combat retains confirmed criticals and counts unclassified finishing hits separately: critical bounds are confirmed criticals/hits through (confirmed criticals + unclassified hits)/hits. Missing flags never classify a finishing hit as ordinary. Session/history capability bits retain their existing completeness semantics. Damage, XP, kills and other fields remain independent. |
| Incoming attempts | Landed incoming hits plus native misses. These misses are displayed as dodges; their combat cause is not distinguished. Dodge percentage = dodges/attempts. |
| Blocks | Native full-parry (`0x200`) and partial-block (`0x1000`) flags; a subset of landed hits. Partial block can coexist with positive critical damage. Recent outgoing blocks are separate from incoming session blocks. Outgoing bounds are confirmed blocks/attempts through (confirmed blocks + unclassified finishing hits)/attempts. Critical and block flags can overlap. Recent counts/ratios use the actual last 300 seconds, while DPS keeps time weighting; all continue before Start, during Pause and after Finish. A live handler trace confirmed partial-block criticals, and the loaded native resource table maps their effect to `sfx_HITBLOCK01`; full parry maps to `sfx_HITPARRY01`. |
| XP | In event mode, each native XP update produces its own signed change, using thresholds across level crossings. Positive amounts and percentages accumulate separately from losses. The latest gain is available without merging adjacent updates into a poll-wide reward. The packet has no monster ID or reward reason: quest and party XP can also appear. Read-only mode still observes net changes between polls. Positive thresholds and levels 1–199 are validated; unsupported/capped positions fail rather than inventing XP. |
| Money | Positive currency-update deltas. Spending does not reduce earned penya; an exact 100,000,000 increase is excluded like the client's perin conversion. Sales/trades and other positive updates may be included; this is not net profit or a ground-drop-only total. Positive wallet notifications were observed live; conversion/spending still need a live check. |
| Expenses | A separate cumulative `penyaSpent` counter with its own `MoneySpent` known bit records actual wallet decreases in event mode. It includes transfers and conversions, including an exact 100,000,000 decrease, because the update carries no spending reason. This is wallet cash flow, not a complete wealth/profit valuation. Read-only mode leaves expenses unknown. |
| Loot | Confirmed main-inventory receipts and quantity increases, grouped by item ID/quantity. Both quantity and item-attribute packets can report partial decreases or full-slot deletion. Losses require matching player/character/container/slot identity and an observed change after the original handler; an empty ID counts as zero despite stale quantity bytes. No-op/repeated absolute updates, unrelated attributes and other containers produce no loss. Local slot reordering is not hooked. Losses do not subtract from the farm's received totals. Other receipt origins can be included. At most 128 distinct IDs are retained; the source fails at capacity. Names use the native display-name field with UTF-8/Windows-1251 decoding; icon basenames use a separate field. Missing metadata falls back to item IDs. |
| Peak | Maximum outgoing hit since the preceding successful poll. Manual boundaries flush that interval so pre-session and paused peaks are excluded. |

Counters begin when the source connects; a farm session establishes its own
baseline when started. Disconnection leaves already collected session data in
place. Source errors mean completeness cannot be claimed for the missing period.
No historical combat or drops are recovered from before connection.

Signed XP, wallet and item changes use a bounded 256-entry batch with monotonic
sequence numbers. Clearing a successfully read batch does not reset the sequence
or cumulative farm totals. Wallet changes include spending and conversion;
positive farm income retains the conversion exclusion described above. Negative
events are never inferred from a cumulative source counter resetting.
The visible loot feed contains items only. The latest confirmed XP change is
shown in the farm widget independently of session start; currency remains in
the farm totals and hourly forecast. XP notifications are not mixed into loot.

Touches use the event-mode client's authoritative 64-bit random-option update.
The observer confirms that the update applies to the same local character and
item record, checks the costume blessing category and validates the single
rolled property and value. Each matching update counts once, including
consecutive identical rolls. Removal and initial item deserialization do not
count. The summary is collected independently of the farm event queue and groups
up to 128 item types by ID. The native callback updates the in-memory totals.
It also queues the latest three results for the passive on-screen notice. The
renderer consumes the notice once, for the current character, without waiting
for the save. Each line expires 3.5 seconds after capture.
A shared background worker loads and saves Touch and awakening totals, grouping
nearby rolls into one write. It merges each batch under the file transaction lock
and replaces the previous snapshot atomically. The worker holds no gameplay lock
during I/O. Failed writes remain pending for retry while the process is open.
Normal FTools shutdown gives the worker a final save pass. After a crash, totals
are restored from the last successful save. The tab reads the current character's
totals after reconnecting or switching characters.
All observed rolls still contribute to property counts and their denominator if
the icon list reaches capacity.

Equipment awakenings use the same confirmed update and a separate per-character
file. The equipment category follows the client's item classification. An update
with one to three valid properties increments the item and application totals
once. Each property occurrence, including a duplicate within one result, counts
toward the property breakdown. Its share uses all rolled properties as the
denominator. Removal, pet awakenings and blessings are outside this tracker.
The [Homesickness equipment guide](https://hflyff.ru/guide/upgrade) describes
eligible equipment and values.

Viewed shop marks use the seller's character ID and the exact native shop name.
Native offline traders instead have a non-player marker and a `UINT32_MAX`
character sentinel. Their validated actor ID uses a separate 64-bit identity
namespace, scoped to the current world; it cannot collide with a character ID.
Both sign lookup and confirmed closure use the same identity mapping.
A successful inventory response and its visible vendor window confirm a visit.
Glyph rendering resolves the live seller from the sign in the verified draw call.
The client creates a fresh board timestamp when rebuilding a sign, so the mark
survives gaps in visibility and replaced board and actor addresses. A confirmed
seller closure clears that seller's mark even for a subsequent identical name.
If the client never receives a closure and the same seller returns with the same
name, the existing mark remains until reset.

Optional native window rectangles identify the status panel, buffs, chat and
taskbar within a validated viewport. Their available left-hand region is passed
to the overlay layout separately from gameplay counters. Missing or invalid HUD
geometry leaves that layout unknown without invalidating valid combat data.

## Developer tools and native host

`FTools-source-probe.exe <pid> [samples]` emits bounded JSON from read-only mode.
`samples` defaults to 1 and is limited to 300. Status values follow
`source::Status` in `src/sources/client_source.hpp`; fields require their `known`
bits. A zero in an unknown field is not an observed zero.

The native host is **experimental**. System DX9 Present/swap-chain Present/Reset
hooks bootstrap the first valid device on the game window thread. After that it
uses private per-object method tables for Present/Reset, the implicit swap chain,
and Ex methods when supported, then disables the bootstrap code hooks. The tables
preserve a bounded 512-method region including private slots and the RTTI prefix;
SetRenderTarget exercises one such private dispatch on the tested runtime.
Restore changes only pointers still owned by FTools. Swap-chain references are
released before Reset and rebound afterwards. The host connects event mode.
The explicit helper loads the DLL from a development directory:

```powershell
./dist/FTools-attach.exe attach <pid> '<absolute-development-path>/FTools.dll'
./dist/FTools-attach.exe detach <pid> '<absolute-development-path>/FTools.dll'
```

It does not copy files into the game or change FENB. Attach/detach print the
HRESULT as JSON. A successful attach means initialization succeeded; it does not
by itself prove visible rendering. A manual live test on 2026-11-14 confirmed
continuous presentation after attachment, visible overlays and opening the
FTools panel with F10. The player supplied screenshots and confirmed the menu
works. Native-host Reset and full graphics-mod compatibility remain unverified.
Manual attachment must be repeated after a game restart. Alternatively, the
optional startup loader below can attach automatically. This is still an
experimental development workflow, not a published release. Normal embedding
hosts can instead use `api.h` directly.

Once hooks are enabled, the DLL and disabled trampolines stay resident until game
exit to protect callbacks already in flight. Detach stops collection, restores
functions and removes window callbacks; replacing/unloading the DLL requires a
game restart. Do not repeatedly load different builds into one game process.

### Optional startup loader

The build also produces a separate x86 `version.dll` proxy. The verified client
imports Windows version functions from this library. Seventeen named/ordinal
exports forward to the system implementation; the two installation functions
resolve the absolute system `version.dll` lazily. The Windows 10/11 path forwards
the other functions directly to KernelBase. FTools attachment never runs under
the loader lock: `DllMain` starts a worker without waiting on it. Only an
executable named `Neuz.exe` starts that worker; the ABI discovery guard
still determines whether FTools may attach. A visible login/loading window is
insufficient: before creating a probe graphics device or installing any hooks,
the native host requires a verified character/XP sample and a valid in-world HUD.
Until then it returns HRESULT_FROM_WIN32(ERROR_NOT_READY). The worker waits
without a login deadline and retries that status without detaching. Only actual
presentation timeouts after readiness have a two-minute retry limit. Manual
attachment also returns ERROR_NOT_READY before the world is ready.

With the game closed, place `version.dll`, `FTools.dll` and the bundled notices
beside `Neuz.exe`. Never overwrite an existing foreign `version.dll`. No FENB
DLL/INI, executable, registry entry or system library is changed. The next launch
loads FTools from the same directory. Close the game before updating either
library; removing only FTools' proxy disables automatic attachment. A test checks
all exports/ordinals and confirms unsupported hosts do not load FTools. A separate
isolated fixture named `Neuz.exe` with a real version import also loaded the
sibling test DLL and invoked attachment successfully. On the verified client, a
subsequent live startup check reached the world and
the user confirmed F10 opened the panel. Bounded diagnostics recorded successful
rendering with matching device pointers, HRESULT 0 and a connected source.
Active-session restoration and broader interaction still require manual checks.
A regression host with the target name and real version import simulates two not-ready results before success and
rejects any detach during that wait. The original early-attachment build crashed
during native graphics startup in a live test; waiting for world readiness is
intended to avoid that initialization overlap. The subsequent live startup/F10
check succeeded with the readiness gate enabled.

Optional developer diagnostics are enabled by a file named
`FTools-host-diagnostics.enable` beside the loaded DLL before attaching. They
overwrite one bounded `FTools-host-diagnostics.json` at most once per second,
with presentation stage/HRESULT, frame counts and runtime state bits. They contain
no chat, credentials or gameplay events. Without the marker, no diagnostic files
or counters are maintained. Keep these files in ignored build output.

## Verification

The build runs synthetic decoding/coherence, raw-vs-smoothed counters, XP level
transitions/loss, independent directional outcomes, native block/miss precedence,
money/conversion, signed item changes, XP event crossings/losses, Windows-1251
names, icon-path bounds, HUD rectangles, batch/loot capacity and unsupported-client checks. Discovery tests cover resource/metadata changes,
rebasing and independently moved code/data, duplicate or patched handler anchors,
inconsistent operands/calls, section protection/range errors, unreadable memory,
truncated headers and a foreign architecture. The source decoder also reads
through moved global addresses. Loot-popup filtering binds validated native
item/wallet notification call sites and both screen-only sinks (floating text and
center notices); it preserves chat and accounting, filters wallet gains only, and resets on detach. Translated
message text is never matched. An isolated binding test installs all eight event
hooks plus all three notification hooks on its own functions and checks selective
screen suppression, preserved chat and item/wallet totals, forwarding,
stop/restart and changed-target
rejection. An explicit offline check of the
newer local executable found all required bindings; its live operation remains
unverified. A separate x86
test installs/removes a hook on its own synthetic thiscall function, verifies
forwarded arguments and original results. Presentation tests check forwarding,
Ex slots, private slots/RTTI and foreign table ownership, and call SetRenderTarget
on a real DX9 device with the table installed. DLL smoke checks exercise additive
gameplay ABI validation in English and Russian.

Manual client tests observed outgoing/incoming damage, misses, kills, XP and an
item receipt. Raw farm counters were checked against the native window and two
manual kills. Per-device native-host presentation, visible overlays and F10
opening were confirmed separately. Player screenshots of the newer source also
showed separate native XP and positive wallet changes, plus a correctly decoded
Russian item name. The real red-crystal DDS was decoded with transparent key
pixels and no opaque magenta pixels. Live blocks, item decreases, wallet
spending/conversion, startup/active-session restoration and the complete
source-to-saved-session reward check remain open. These checks establish neither server permission nor
compatibility with any other executable.
