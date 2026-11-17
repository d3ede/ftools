# Pack control estimates

The assistant is opt-in, independent of farm sessions and disabled by default.
It uses the existing verified in-process native hit/death handlers. It does not
send game commands, change targets, move the player or modify mob behavior.
External read-only sources and pushed statistics do not supply these observations.

## Observations

Only this player's positive, non-miss damaging hits add a mob. A
contact stores the mob's X/Z position at that hit, its object identity, world,
character and monotonic timestamp. This is not a spawn coordinate or proof of
aggro ownership. The first damaging hit anchors the estimate by default. The
optional follow-hit mode moves it on every damaging hit; switching modes clears
observations. Incoming attack events from an already tracked mob refresh its
activity time without changing the anchor or adding other attackers.
Party damage, other players' hits and untouched aggressive mobs
are not collected. Sampling the current position uses the already discovered
object registry lookup and validated native actor fields at most ten times per
second. The registry is not enumerated.

The contact queue holds 256 events and the tracker at most 64 actors. Queue loss
keeps the contacts that fit, preserves prior estimates and marks the result incomplete. Capacity loss is also
marked incomplete until observations are cleared. Statistics keep their own
queue and are not invalidated by pulling-only loss. Disabled mode collects no
contacts or spatial actor reads. Characters, worlds, player object changes,
death, confirmed reused actor pointers and a configurable idle combat timeout clear
the corresponding observations. Failed object/source reads retain last-known
positions for up to two seconds, then drop them. Confirmed world/character changes
are immediate. Restarting does not restore live targets.

## Estimate and display

Remaining margin is `radius - max(distance(mob, anchor), distance(player, anchor))` in
the horizontal X/Z plane. The limiting observed mob has the lowest margin.
The editable default of 120 units is a reference from another Flyff codebase,
not a verified Homesickness server value. No spawn constraint, aggro state,
terrain, line of sight or server-side AI timer is claimed known. A positive
margin does not establish that a mob will keep chasing.

The optional top-view map centers on the player, with fixed world axes: right
is +X and up is +Z. A character-facing arrow uses the horizontal +Z basis of the
native player model transform; missing/degenerate orientation falls back to a dot.
Squares show observed mobs; the limiting one can be
highlighted. One convex contour intersects inscribed 32-edge polygons around
the hit anchors. It is a conservative destination guide for the configured
circles, not a prediction of where mobs will walk. The map includes no separate
circle for each mob. The full shared region and observed mobs fit its scale.

The separate optional world contour projects the same region at player height
plus 0.15 units. It is a horizontal guide, not terrain-conforming geometry, and
draws without world depth occlusion. It uses the coherent saved world-render
view/projection/viewport, discovered by a unique instruction signature and
validated contiguous matrix stores. Discovery is optional: unsupported camera
bindings leave normal statistics functional. Camera matrices refresh each rendered
frame, independently of ten-Hz actor polling. Segments are clipped in homogeneous
coordinates before perspective division and mapped from the render surface into
ImGui coordinates. No device transforms from a later UI pass are used.

The passive overlay cannot capture mouse or keyboard input. Indicator and map
visibility, warning-only filtering, highlight, radius, warning threshold,
retention, map size, whole-widget opacity and normalized X/Y placement save in
`settings.ini` with the `leash.` prefix. Reset affects only pulling preferences
and observations; language, farm sessions and existing overlays stay intact.
The default right-edge anchor subtracts the actual overlay width and an eight-pixel
inset from the current client width on every frame. Manual X is retained while
automatic placement is enabled. The map centers within the available overlay width.
The main tab uses two compact cards at the default 840×520 panel size; smaller
panels reflow to one column. Details use hover hints; appearance and placement
controls live in a popup.
Placement uses the Pack control tab's controls, independently of the existing four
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
