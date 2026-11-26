# Recent statistics model

`src/statistics.hpp` accepts cumulative, source-independent samples with an
injected monotonic clock. The first sample establishes a baseline. Confirmed
misses, critical hits and an absolute next-level XP target have explicit known
states; unavailable values are not treated as zero.

The model uses 301 bounded one-second buckets. Damage, XP and money contributions
lose weight linearly over 300 seconds, with matching weighted time exposure for
rates. Combat counts use unweighted integer totals within that same window.
Hit percentage is hits/(hits+misses); critical percentage is critical/landed hits;
outgoing block percentage is blocked hits/(hits+misses). Blocks are included in
landed hits and may overlap criticals. Idle lowers the pace but does not invent
worsening accuracy. Ratios become unavailable when
the last combat samples expire. A new farming segment after 300 idle seconds
starts a fresh recent window.

The native source supplies confirmed criticals, outgoing blocks and unclassified
finishing hits separately. Missing final-hit flags do not erase prior data or
make those hits ordinary. Critical/block lower bounds use confirmed outcomes;
upper bounds additionally include all unclassified hits. The panel shows count
and percentage ranges plus the unclassified count; percentage range endpoints
round outward to one decimal place. After unknown hits expire, the recent result
can become exact again. Losing the complete critical capability does not reset
the recent window when these outcome counters remain available. Legacy sources
retain their existing capability semantics and cannot invent outgoing blocks.

Periodic results publish at most once per five seconds. An explicit control
boundary can force publication before freezing a paused/finished view.
XP/hour has exponential smoothing
with a 30-second time constant. ETA uses current remaining XP, requires at least
30 seconds and three observed positive XP samples, and rounds up to 30 seconds.
Counter resets and source capability changes establish a new baseline. The
caller controls whether its injected clock includes deliberate pauses.

Incoming combat displayed beside outgoing statistics uses the manual session's
totals, not the recent combat window. Dodge and block rates divide confirmed
counts by confirmed enemy attempts. Blocks are included in landed hits. The UI
keeps this distinction in the incoming section tooltip. Loot and peak damage
also belong to the session; see [session storage](SESSIONS.md).

Standalone verification from the repository root with the documented x86 compiler:

```powershell
& '<toolchain>/bin/i686-w64-mingw32-clang++.exe' -std=c++20 -O2 -static -Wall -Wextra -Isrc tests/statistics_test.cpp -o build/FTools-statistics-tests.exe
./build/FTools-statistics-tests.exe
```

Tests cover stable pace, smoothing, ETA and level changes, exact denominator
semantics, refresh cadence, sparse observations, AFK fading/expiration, resuming,
counter resets, invalid clocks/samples, missing finishing flags, recovered exact
bounds, directional isolation, large counters and unknown source capabilities.
