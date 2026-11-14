# Experience before bonuses

This note describes the limits of the verified native source profile in
[SOURCES.md](SOURCES.md). It does not add a new source capability or change
the meaning of received XP.

## Confirmed observations

The verified XP handler at preferred VA `0x489fd0` consumes an absolute
64-bit XP position followed by a 16-bit level. It calls `0x721120`, which
stores the XP at actor offsets `0x650` and `0x654`. The handler does not
provide a reward before bonuses, a multiplier, a reward reason or a monster
ID. FTools derives signed changes from the before/after XP position and
validated level thresholds. The received amount is already the server's result.

A separate rate handler at `0x48ec00` consumes a float and a byte selector.
Its registration includes message ID `0xff06`. The branch at `0x48ed1f`
stores the float at `0xc290d8`; its adjacent administrative message names
`MonsterExpRate`. This identifies a cached server monster-XP rate, rather
than a complete player reward multiplier. It does not establish that every
temporary event updates this field, when the field is refreshed, or whether
the rate includes personal bonuses. An ordinary memory read does not establish
the provenance or freshness of the last update.

The matching local resource definitions distinguish several mechanisms:

| Definition | Verified meaning and limit |
| --- | --- |
| `DST_EXPERIENCE = 67` | An experience adjustment destination. Some couple, flowerpot and other buff definitions use it with separate adjustment values. Static definitions do not establish which effects are active. |
| `IK3_EXP_RATE = 149` | A separate item category. The amplification scroll `II_SYS_SYS_SCR_AMPESS` uses this category without a `DST_EXPERIENCE` destination in its item row. Summing that destination alone therefore cannot establish the complete scroll treatment. |
| `lordevent.inc` | Contains a separate XP event table. Its presence does not prove that a server-wide double-XP event uses this table or the cached monster-XP rate. |
| `ADDEXP` string in the executable | Appears in a `LEVEL_EXP` configuration parser. The string alone does not identify a native `DST_ADDEXP` player field. |

These observations come from the verified executable and matching client
resources. No server reward implementation has been supplied. Resource files
and extracted copies are not distributed with FTools.

## Consequence for automatic calculation

The available source does not support an exact automatic XP-before-bonuses
value. Dividing final XP by the cached monster rate, by displayed buff values,
or by a presumed event factor would introduce an unverified formula.

Before adding a capability, establish which factors the requested value removes
and which remain part of normal server progression. A permanent server rate
must not silently be treated as a temporary double-XP event. The reward path
must account for the relevant scrolls and buffs, their stacking and order,
event changes, party sharing, level-dependent rules and integer rounding.
Quest and party rewards must not silently be labelled as a particular mob's XP.

A trustworthy implementation needs either a confirmed pre-bonus reward or
sufficient, synchronized native data and a verified server calculation for
the requested normalization. Until then, the value is unavailable and must
remain separate from the known received-XP counter. An unavailable display
uses a dash and an explanatory tooltip; it must not substitute received XP
or a guessed quotient.
