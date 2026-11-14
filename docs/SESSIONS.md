# Manual farm sessions and history

`src/farm_session.hpp` owns the Idle → Running ↔ Paused → Idle lifecycle.
It receives cumulative source samples and an injected monotonic clock. Starting
establishes a baseline instead of counting the source's pre-existing totals.
While paused or stopped, incoming samples update only that baseline. Resuming
therefore excludes all gains and attacks that happened during the pause.

The stopwatch counts Running time, including ordinary idle while Running, but
excludes explicit pauses. An idle source counter reset is rebased without
discarding already accumulated session totals. Confirmed kills and other optional
fields preserve their known/unknown state. Each counter has its own baseline:
a reset or unavailable crit stream does not discard simultaneous XP, money or
kill gains. Counter additions reject overflow.
The caller should sample the source at each control boundary when possible.

Stopping produces a numeric `FarmRecord`, including UTC start/end, active time,
damage, earned XP/percentage, penya, combat counts and confirmed kills. It also
retains incoming damage, landed enemy hits, attempts, dodges, blocks, interval
peak damage and up to 128 loot item totals. Blocks are included in landed enemy
hits; both dodge and block percentages use enemy attempts as their denominator.
These two percentages are not mutually exclusive categories. The wall
clock can change without affecting active time; end UTC is never before start.

`src/history.cpp` stores records atomically using a temporary file and Windows
replacement. Unknown, corrupt or unsupported files are reported instead of
silently overwritten by the application. Version 4 adds an exact unsigned
wallet-debit counter after the loot-count field;
version 3 introduced incoming combat, peak and loot. Versions 1–3 remain readable,
with wallet expenses unknown rather than zero. Received income and debits have
independent baselines, pause exclusion, overflow checks and source rebasing.
Net penya is computed by unsigned subtraction of the smaller amount from the
larger; no signed integer conversion can overflow. Wallet debits include currency
conversions/transfers and are not a measure of total wealth.
The data-available bit is separate from source capabilities. Both LF and
CRLF are accepted. Integer values round-trip without precision loss. Files over
16 MiB are rejected without replacing the original. Old sessions are retained;
`HistoryLimit` limits the UI's recent list to 100 entries, not saved data.
Application saves take an exclusive file lock, reload the latest history and
merge exact numeric records before atomic replacement. This prevents a second
client with an older in-memory history from overwriting newly finished sessions.

Loot is keyed by item ID. UTF-8 names are optional and encoded as hex in the
history file; unknown names display the item ID. Invalid source names are not
copied, and invalid names in a saved history make loading fail safely. Names and
quantities are preserved across restarts. Partial loot totals remain visible with
an incomplete-data notice rather than being presented as a complete list.

Peak input is the maximum for the source interval since its previous successful
poll. The caller flushes intervals at manual control boundaries. Only Running
intervals contribute, so pre-session and paused peaks do not leak into the record.

Standalone checks with the documented compiler:

```powershell
& '<toolchain>/bin/i686-w64-mingw32-clang++.exe' -std=c++20 -O2 -static -Wall -Wextra -Isrc tests/session_test.cpp src/history.cpp -o build/FTools-session-tests.exe
./build/FTools-session-tests.exe build/session-test-data
```

The checks cover control transitions, excluded paused/stopped gains, clock
boundaries, source resets, repeated sessions, unknown data, overflow, exact file
round-trip, retained older records, version migration and failed saves. Extended
checks cover incoming denominators, paused loot, UTF-8 names, full 128-item records,
interval peaks and independent capability changes.

## Active native checkpoints

`src/checkpoint.cpp` writes `active-<persistent-character-id>.tsv` beside the
settings. Header version 2 stores character ID, Running/Paused/Finished state,
and the shared exact version-4 `FarmRecord` encoding. Each file is limited to
128 KiB. Replacement takes an exclusive lock and atomically replaces a temporary
file. Unsupported/corrupt files are reported without being overwritten.

Runtime saves every five seconds, at session controls, and during shutdown.
Verified native identity is required; synthetic preview and generic push sources
do not restore native checkpoints. Different characters use different files.
Restoration waits for that character, loads totals and active time, and starts a
fresh monotonic clock and raw source baseline. Offline time and existing source
totals are excluded. Running resumes Running; Paused remains Paused. Current XP
progress/target refresh from the next sample; recent pace and ETA warm up anew.
Waiting/closed native sources freeze the clock. Other read failures invalidate
completeness rather than inventing rewards.

Shutdown preserves a native checkpoint instead of finishing the session. Explicit
Finish writes a Finished journal, merges history, then writes a `none` marker.
Recovery merges Finished journals idempotently. A matching completed history row
also prevents restarting a session after a failed marker clear. Failures remain
visible with Retry. A crash can lose changes since the latest successful snapshot;
this is not a per-event durable transaction log. Old completed history is never
guessed to be an active session during migration.

`tests/checkpoint_test.cpp` covers exact storage, offline clock exclusion, fresh
source baselines, paused restoration, per-character files, Finished recovery,
duplicate history merges, unreadable files and rejected invalid records.

Checkpoint format 2 stores a version-4 record with wallet expenses. Format 1
checkpoints remain readable using version-3 records and unknown expenses.

The Farm overlay's Total penya displays gross received penya minus stored wallet
expenses; negative totals are supported. Incomplete totals carry an asterisk;
unknown zero values remain unavailable. Storage retains the unsigned counters independently, and
penya/hour still uses gross received income. The overlay has no separate expense
row; session history and the exact stored record remain unchanged.

Incomplete coverage never deletes stored counters. The UI displays retained
nonzero damage, XP, kill and currency totals with an asterisk and an explanatory
notice; unknown zero values remain unavailable. Net penya is the difference of
the recorded counters, not a proven lower bound on wealth or net income. No
completeness flags are inferred from positive values. Native metadata lookup also
covers restored farm items and the history page independently of new receipts.
