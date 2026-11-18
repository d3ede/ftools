# Pack control estimates

The assistant is opt-in, independent of farm sessions and disabled by default.
It uses the existing verified in-process native hit/death handlers. It does not
send game commands, change targets, move the player or modify mob behavior.
External read-only sources and pushed statistics do not supply these observations.

## Observations

Own attack events, including misses/zero damage, and incoming NPC attacks can add
observations. A confirmed positive damaging hit establishes an X/Z anchor; incoming
attacks and unsuccessful hits alone cannot establish it. Such mobs remain visible
as amber hollow marks, with an unknown-anchor count. Any unknown anchor or combat
overflow makes the estimate partial: it uses amber rather than green and suppresses
the world contour. The count is observed targets, not a complete server aggro list.

The first damaging hit anchors the estimate by default. Optional follow-hit mode
moves it on each damaging hit; switching modes clears observations. Incoming attacks
refresh activity without moving the anchor. Actor position sampling uses validated
fields and the discovered object lookup at most ten times per second. Every half
second a bounded registry walk (at most 8192 nodes) also checks explicit native
attack-command destinations aimed at this player. A following NPC without a matching
attack command is not added. Missing events, unsupported client destinations and
untouched mobs that have not attacked can still leave targets unobserved. Neither
an observed anchor nor a native movement destination proves server aggro ownership.

The contact queue holds 256 events and the tracker at most 64 actors. Queue loss
keeps the contacts that fit, preserves prior estimates and marks the result incomplete. Capacity loss is also
marked incomplete until observations are cleared. Statistics keep their own
queue and are not invalidated by pulling-only loss. Disabled mode collects no
contacts or spatial actor reads. Characters, worlds, player object changes,
death, confirmed reused actor pointers and a configurable idle combat timeout clear
the corresponding observations. Failed object/source reads retain last-known
positions for up to two seconds, then drop them. Confirmed world/character changes
are immediate. Restarting does not restore live targets.

Optional departure detection requires at least 2.5 seconds of sustained movement
away from a fixed player position, toward the anchor, without a pursuit destination
on this player or incoming attacks in the last two seconds. At least three units of
movement and two units of increasing separation are required. Stationary samples
cannot trigger removal by themselves. Returned identities ignore outgoing-only
re-additions for ten seconds; a fresh incoming attack or confirmed native pursuit
can re-admit them immediately. This is a conservative movement heuristic, not an
AI return flag; it can be disabled under View and position. Idle expiry remains the
fallback where destination data is unavailable.

## Estimate and display

Remaining margin is `radius - max(distance(mob, anchor), distance(player, anchor))` in
the horizontal X/Z plane. The limiting observed mob has the lowest margin.
The editable default of 120 units is a reference from another Flyff codebase,
not a verified Homesickness server value. No spawn constraint, aggro state,
line of sight or server-side AI timer is claimed known. A positive
margin does not establish that a mob will keep chasing.

The optional top-view map centers on the player, with fixed world axes: right
is +X and up is +Z. A character-facing arrow uses the horizontal -Z basis of the
native player model transform; missing/degenerate orientation falls back to a dot.
Squares show observed mobs; the limiting one can be
highlighted. One convex contour intersects inscribed 64-edge polygons around
the hit anchors. It is a conservative destination guide for the configured
circles, not a prediction of where mobs will walk. The map includes no separate
circle for each mob. The full shared region and observed mobs fit its scale.

The separate optional world boundary is a ground spell contour in world coordinates,
not an ImGui polyline. Two fine rules enclose up to 128 repeating geometric glyphs;
eight pointed accents mark the perimeter. The vector motifs are original procedural
geometry; no game artwork is embedded or required. Seven lateral samples form the
double rule and its restrained additive tint. Glyph strokes interpolate along the
path, subdivide at most 16 times, and reject disconnected segments. Every stroke
edge re-samples ground height with a 0.035-unit surface offset. Width uses game units
and perspective, independently of interface scale. Color transitions from green
through amber to red according to the estimated margin. Optional pulse gently changes
the whole drawing's brightness together; both its toggle and global animation
preference can stop it. The tint blends into scene color; it does not create a
dynamic light source. World ID, dimensions and grid scale come from
validated current-world fields. Only World.inc and defineWorld.h are decoded from
the local resource index to select a sanitized world folder. Height tiles are
read locally, cached in a bounded 64-tile LRU, and interpolated on the terrain's
triangle diagonal after decoding height attributes. Bridges, roofs and dynamic objects
are not sampled. Scene depth tests hide the effect behind opaque world geometry.
Missing samples create gaps, never a
fallback plane. Ground-gap, missing-ground and disjoint-area states are distinct.

The contour has at most 2048 short segments and refreshes at most ten times per
second while enabled. Camera projection uses the coherent saved world-render
view/projection/viewport, discovered by a unique instruction signature and
validated contiguous matrix stores. Discovery is optional: unsupported camera
bindings leave normal statistics functional. Camera matrices refresh each rendered
frame, independently of ten-Hz actor polling. The renderer uses the saved view and
projection directly, with the identity world matrix. It draws into the existing
world render target and depth surface before the interface and post-processing,
with depth testing enabled and depth writes disabled. Unsupported scene or depth
states suppress the world effect. External hosts that only call the existing render API do not supply this
native scene pass; the standalone preview has an explicit synthetic scene path.

The native per-device table observes successful depth-writing perspective geometry,
then attempts a world-to-interface transition: pretransformed FVF, orthographic
projection, disabling/clearing depth, replacing world surfaces, or the end of a
world-only scene. Saved projection, viewport, render-target bounds and depth samples
must match; unrelated targets and the Present overlay are rejected. Attempts are
bounded to 32 per frame and a completed pass is not drawn twice. Unsupported passes
show World effect unavailable. Rendering preserves state blocks, explicit transforms,
stream zero and its frequency. Alpha/depth contents and auxiliary render targets are
not written. Device reset restores and reinstalls the same forwarding tables.

The cached mesh is bounded to 131040 vertices and rebuilds only when geometry or width
changes. Normal disabled operation only forwards observed device calls behind a cheap
feature guard; it does not sample terrain or draw a ribbon.

The passive overlay cannot capture mouse or keyboard input. Indicator and map
visibility, warning-only filtering, highlight, radius, warning threshold,
retention, map size, whole-widget opacity and normalized X/Y placement save in
`settings.ini` with the `leash.` prefix. Reset affects only pulling preferences
and observations; language, farm sessions and existing overlays stay intact.
The default right-edge anchor subtracts the actual overlay width and an eight-pixel
inset from the current client width on every frame. Manual X is retained while
automatic placement is enabled. The map centers within the available overlay width.
The overlay has no outer frame; title, observed count, distance value, bar and radar
share one content width derived from map size. Unknown-anchor/partial status or
distance to the limiting mob appears below the radar. The radar uses a circular
background, fixed world axes and character facing; unknown targets are hollow.
The main tab uses two compact cards at the default 840×520 panel size; smaller
panels reflow to one column. Details use hover hints; appearance and placement
controls live in a popup.
Placement uses the Pack control tab's controls, independently of the existing four
widgets' arrangement mode.

## Verification boundary

Unit checks cover refreshed anchors, limiting margins, intersected geometry,
disjoint regions, bounded retention/capacity, invalid inputs and persistence.
They also cover incoming-only unknown anchors, promotion by a damaging hit,
sustained departure, chase preservation and re-admission. Terrain checks cover
resource bounds, triangle interpolation, encoded attributes, missing/corrupt tiles,
sloped endpoint projection and bounded/gapped contours. An explicit optional path
allows read-only verification against local game height files.
Native handler fixtures also exercise opt-in contact capture, damaging block
and conditional outcomes, death contacts, forwarding and contact-queue overflow
without invalidating statistics.
UI checks cover both languages, enable controls, passive input flags,
warning-only filtering and viewport bounds. The standalone preview supplies
synthetic observations only in its existing explicit preview mode. Actual
Homesickness leash values, native hit positions and gameplay behavior still
require an interactive in-game check; builds are not installed automatically.
