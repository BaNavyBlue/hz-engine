# CAPTURES: only INFANTRY sent to an outpost take one (session 84)

The owner, after a game against a beginner: "I want you to investigate
whether it is normal for any infantry passing through an outpost to
spontaneously infiltrate it even when they're on circle or base attack
mode." Then, told it is: "yes a patch option good what does the
infiltrate command do different from ocupy? seems redundant."

## What the original does

Every move of a unit looks at the ground under it (Units_UpdateTeam's
`.check_terrain`, $137A): on an event tile, Obj_TerrainEvent runs the
tile's handler. An outpost's middle block is one; its handler,
TerrainEv_Outpost ($881C), services the unit (an own outpost repairs and
refuels it, one frame in 12) and then asks three things only: is it an
INFANTRY, is it not carried, is it not dying. **The order is never
read.** So an INFANTRY whatever its order (patrol, AF-001A; attack HQ,
BA-001C; stand-by, BDF-1SD; guard, DF-F02A) that steps onto an outpost
its side doesn't hold whole is used up there:

- its side's hold on the outpost + 1, the other side's - 1 (not under 0),
  its side's unit and INFANTRY counts - 1, the hold's sound;
- at a hold of 4 the outpost is its side's (the blocks at its corners
  redrawn in the side's colour, the outposts' counts moved over).

Four take an outpost nobody holds, or one the other side holds whole (each
takes one of theirs off as it adds one). An own outpost held whole (4) is
walked through; an own outpost the other side's INFANTRY have worn down
uses up the own INFANTRY that pass, putting the hold back.

In play: INFANTRY sent at the enemy HQ are spent on the outposts whose
middles lie on their way; INFANTRY on patrol by an outpost wander into it;
the INFANTRY a destroyed AMR, TAX or SAM leaves (one in four) keeps that
unit's order and does the same. The port does exactly this with the patch
off (terrain.c's `unit_capture`, held to the original by `make unitmove`).

## The two outpost orders

Both send a unit to the same outpost, the goal outpost (UnitAI_GoalOutpost:
the nearest not its side's, or its side's one being taken). For an
INFANTRY, the only type allowed both (`stat_orders` $062E), they differ in
what it does with the enemy on the way (unit_ai.c, `order_outpost` and
`order_capture`, from UnitAI_OrderOutpost and UnitAI_OrderCapture):

| | AT-101 (order 3) | AT-101H (order 9) |
|---|---|---|
| fee (order_menu.json) | 150 | 180 |
| an enemy in sight, with ammo | stops, turns to it and fights it until it is gone, then walks on | walks on, its gun turned to the enemy, firing on the way |
| out of ammo, an enemy about | waits where it is | walks on |
| out of ammo, an enemy its target | turns away from it | walks on |
| blocked | its dodge (`outpost_dodge`) | a quarter turn aside for 8 updates |
| a vehicle given it | drives there and parks 64-95 px out, facing away, guarding it | not allowed |

So AT-101 is the careful one that fights its way in, AT-101H the rush
that ignores what shoots at it. The CPU buys INFANTRY with both, and with
attack HQ (AIBuyScripts: type 8 with orders 9, 3 and $A); the nightmare
AI with AT-101; a repair truck's man left on foot gets AT-101H.

## What a player sees

The PATCHES page's twelfth row, **CAPTURES** ("ONLY OUTPOST ORDERS
CAPTURE"), off by default, `"captures"` in settings.json's `"patches"`.
On, an INFANTRY ordered AT-101 or AT-101H takes outposts as before; any
other walks through an outpost as a tank does, whoever holds it, and is
not used up putting an own outpost's hold back either. Both sides alike,
the CPU's and the nightmare AI's too: the CPU's attack-HQ INFANTRY reach
the HQ instead of ending in the outposts on the way.

`NET_GAME_CODE` is 16 for it: a build before it would play bit 12 as
nothing.

## The check

`make captures` (tools/hz_captures.c, no ROM, about a second): on every
outpost of every map (9 each), an INFANTRY of either side and each of the
16 order numbers is stood on the outpost's middle block and moved once by
the game's own Units_UpdateTeam, the outpost held five ways (nobody's;
nobody's with 3 of its side's; the other side's; its own with 1 of the
other's; its own whole), under six sets of PATCHES (none, the default, the
default and CAPTURES, all, all but CAPTURES, CAPTURES alone): 69,120
cases, each checked for the unit, both holds, the outpost's owner and the
counts. Without CAPTURES every order is used up as the original's rule
says; with it only 3 and 9. Before the patch's test went into
`unit_capture` the check failed 3,024 cases a map (every other order
under a hold of 4, in the three sets with CAPTURES); two faults planted in
the test (AT-101 left out; the patch's bit not read) failed 216 and 3,024.
