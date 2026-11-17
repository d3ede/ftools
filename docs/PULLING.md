# Pack control estimates

The assistant is opt-in, independent of farm sessions and disabled by default.
It uses the existing verified in-process native hit/death handlers. It does not
send game commands, change targets, move the player or modify mob behavior.
External read-only sources and pushed statistics do not supply these observations.

## Observations

Only this player's positive, non-miss damaging hits add or refresh a mob. A
contact stores the mob's X/Z position at that hit, its object identity, world,
character and monotonic timestamp. This is not a spawn coordinate or proof of
aggro ownership. Party damage, other players' hits and untouched aggressive mobs
are not collected. Sampling the current position uses the already discovered
object registry lookup and validated native actor fields at most ten times per
second. The registry is not enumerated.

The contact queue holds 256 events and the tracker at most 64 actors. Queue loss
clears prior estimates and marks the result incomplete. Capacity loss is also
marked incomplete until observations are cleared. Statistics keep their own
queue and are not invalidated by pulling-only loss. Disabled mode collects no
contacts or spatial actor reads. Characters, worlds, player object changes,
death, missing/reused actor pointers and a configurable last-hit timeout clear
the corresponding observations. Restarting does not restore live targets.

## Estimate and display

Remaining margin is `configured radius - distance(mob now, mob at last hit)` in
the horizontal X/Z plane. The limiting observed mob has the lowest margin.
The editable default of 120 units is a reference from another Flyff codebase,
not a verified Homesickness server value. No spawn constraint, aggro state,
terrain, line of sight or server-side AI timer is claimed known. A positive
margin does not establish that a mob will keep chasing.

The optional top-view map centers on the player, with fixed world axes: right
is +X and up is +Z. Squares show observed mobs; the limiting one can be
highlighted. One convex contour intersects inscribed 32-edge polygons around
the hit anchors. It is a conservative destination guide for the configured
circles, not a prediction of where mobs will walk. The map includes no separate
circle for each mob and is not projected onto the game terrain.

The passive overlay cannot capture mouse or keyboard input. Indicator and map
visibility, warning-only filtering, highlight, radius, warning threshold,
retention, map size, whole-widget opacity and normalized X/Y placement save in
`settings.ini` with the `leash.` prefix. Reset affects only pulling preferences
and observations; language, farm sessions and existing overlays stay intact.
Placement uses the Pack control tab's sliders, independently of the existing four
widgets' arrangement mode.

## Verification boundary

Unit checks cover refreshed anchors, limiting margins, intersected geometry,
disjoint regions, bounded retention/capacity, invalid inputs and persistence.
Native handler fixtures also exercise opt-in contact capture, damaging block
and conditional outcomes, death contacts, forwarding and contact-queue overflow
without invalidating statistics.
UI checks cover both languages, enable controls, passive input flags,
warning-only filtering and viewport bounds. The standalone preview supplies
synthetic observations only in its existing explicit preview mode. Actual
Homesickness leash values, native hit positions and gameplay behavior still
require an interactive in-game check; builds are not installed automatically.
