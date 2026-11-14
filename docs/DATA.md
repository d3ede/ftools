# Gameplay event collection

## Current state and observed sources

The independent normalized event collector remains available for external adapters.
The DLL now also contains an explicitly connected, build-specific native source;
its acquisition and limitations are documented in [SOURCES.md](SOURCES.md).
The native source has its own bounded event totals and feeds the same farm-session
model through the additive gameplay telemetry ABI. It does not route native
callbacks through the independent normalized collector.

Local client logs contained loading/error diagnostics, with no verified gameplay
export. The built-in farm window's raw kills, outgoing damage and earned penya
were verified by observing changes after manual kills. The read-only adapter uses
these counters only while that window is running. The in-process event adapter
also receives attack outcomes, item receipts and currency updates, independently
of whether the native farm window is open. XP comes from bounded position reads.
No OCR, packet interception or gameplay automation is used.

These findings concern one exact executable build. They establish neither other
client compatibility nor server approval. A documented export can still be
implemented through the independent contract below.

## Source adapter contract

`include/ftools/events.hpp` defines a C++20 contract, not a serialized log format
or a new DLL ABI. An adapter translates a verified source into these types.
`src/event_collector.hpp` exposes `ftools::events::Collector`. All calls use one
thread; synchronization and transport belong to the adapter.

1. Call `begin(Stream{sessionId, startedAtMs, capabilities})`. A session ID is
   nonzero and must be fresh after reconnect, character change, source reset or
   user-requested session reset. Beginning the current session again is rejected
   without losing totals. `end()` clears the collector and disconnects it.
2. Advertise only capabilities whose events the source can supply completely.
   An absent capability means **unknown**, not a measured zero. Unknown/empty
   capability masks are rejected. A damage capability requires a complete stream
   of landed hits/amounts for that direction. Misses and critical classification
   have separate directional capabilities; damage-only observations cannot
   establish accuracy or critical percentage. Miss/crit capabilities require
   the corresponding damage capability. Without miss coverage, `attempts` is
   only the count of observed outcomes, not a full accuracy denominator.
3. Submit `Event{sessionId, sequence, atMs, payload}`. Sequence numbers are
   contiguous from 1 across all event kinds in the normalized stream. Original
   source IDs must be deduplicated before assigning these sequence numbers.
   Events from other players must be filtered before normalization. Do not merge
   a second source reporting the same rewards without source-level deduplication.
4. Use a monotonic source clock in milliseconds. The start and every event time
   share that clock; equal timestamps are allowed, backward timestamps are not.
   Polling time and acquisition time are distinct. Re-reading old observations
   must not manufacture fresh timestamps or events.
5. Inspect every `Result`. `Duplicate` makes no change. `SequenceGap` rejects a
   missing predecessor; buffer/replay the missing events in order. Other failures
   also leave counters, sequence and timestamp unchanged. Do not publish a
   continuing healthy stream while events are missing, invalid, unsupported,
   overflowing or rejected at the loot limit. If recovery is impossible, report
   unavailable/incomplete data and start a fresh session with a new ID.

Example, using synthetic events only:

```cpp
ftools::events::Collector collector;
using namespace ftools::events;
const bool started = collector.begin({42, 1000, OutgoingDamage | OutgoingCriticals});
// Check started and each result in the calling adapter.
const auto result = collector.submit({42, 1, 1100,
    Damage{Direction::Outgoing, Outcome::Critical, 300}});
```

## Event semantics and bounds

| Event | Meaning |
| --- | --- |
| `Damage` | One confirmed final attack outcome, with direction relative to the selected player. A miss has zero damage. A landed hit may have zero damage. Crits are a subset of landed hits; observed attempts = hits + misses. A miss/crit event requires its directional capability. With no crit classification, `Hit` means landed, not confirmed noncritical. Multi-target/per-tick events need consistent source semantics. |
| `MoneyChange` | An explicit positive gain or loss in base penya units. Gross gains and spending are separate; spending never reduces earned penya. An observed wallet delta is insufficient to label a reward or farm income. |
| `ExperienceChange` | Explicit positive XP gain or loss; gross gains and losses remain separate. Absolute amounts and gained percentage points have separate capabilities. An unavailable field must be zero. At least one field must be positive. Percentage points across level changes must come from the source's level thresholds; the collector does not subtract progress bars. |
| `LevelPosition` | Current level, XP into that level and required XP. A positive threshold requires `xpIntoLevel < xpForLevel`. A zero threshold with zero XP explicitly invalidates progress/ETA when unknown or capped. Position updates never add XP rewards. |
| `LootReceipt` | A confirmed receipt with a stable nonzero item ID and positive quantity. Ground drops are not receipts. Names/icons are resolved separately; the collector never identifies items by translated display names. |
| `MobKilled` | One confirmed monster kill explicitly credited to the selected player. Requires the independent `Kills` capability. Damage, XP rewards, item drops and another player's kills never imply a kill. Party credit/final-blow semantics must be stated by the source. |

Amounts, IDs and counters use exact unsigned 64-bit integers. Addition is checked
before committing an event; overflow is rejected rather than wrapped/saturated.
Nonfinite/negative percentage points and additions that lose the entire positive
increment at double precision are rejected. Percentage sums otherwise use double
precision and are approximate. Unknown enum values and malformed payloads are
rejected. Collection uses bounded storage, no dynamic allocation and no logs.

Loot stores at most 128 distinct item IDs per session, in first-seen order.
Existing IDs can still gain quantity when full. New IDs return `LootCapacity`;
they are not silently dropped, evicted or merged. This collector itself does not
persist sessions or resolve names; the DLL farm-session layer handles history
and incomplete-source display.

## Interface boundary

The original `FToolsSnapshot` and `FToolsTelemetry` layouts remain unchanged.
`FToolsGameplayTelemetry` adds incoming counters, loot and independent capability
bits. The runtime accepts one connected native source or an external push source,
never both simultaneously. See [INTEGRATION.md](INTEGRATION.md).

All amounts except legacy double fields retain unsigned 64-bit precision. Damage
and XP pass through the existing double ABI; values above 2^53 may lose precision.
Rates, smoothing, manual pauses and history belong to the farm-session/UI layer.

## Verification

`tests/event_collector_test.cpp` exercises mixed directions/outcomes, separate
gains/losses, level crossings/caps, repeated loot, replay, sequence gaps, wrong
sessions, backward timestamps, capabilities, malformed events, exact 64-bit
values, transaction rollback, floating-point bounds and the loot capacity.
Kill checks cover explicit counting, duplicate suppression, sequence gaps,
unsupported/kill-only sources, reset and independence from damage/XP/loot.
Test data is synthetic and does not load or modify a game installation.

The test uses the project's C++20 compiler and can run independently:

```powershell
New-Item -ItemType Directory -Force -Path build/event-tests | Out-Null
& $Compiler -std=c++20 -O2 -static -Wall -Wextra -Werror -UNDEBUG -Isrc -Iinclude tests/event_collector_test.cpp src/event_collector.cpp -o build/event-tests/FTools-event-tests.exe
if ($LASTEXITCODE) { throw 'Event collector test build failed' }
& ./build/event-tests/FTools-event-tests.exe
if ($LASTEXITCODE) { throw 'Event collector tests failed' }
```

Set `$Compiler` to the LLVM-MinGW compiler documented in `docs/BUILD.md`.
Native tests establish aggregation behavior only. They do not validate an actual
source, screen recognition, game integration or server permission.
