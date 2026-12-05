/* (Session 71) paths.h: the PATHS patch's ground (HZ_FIX_PATHS). */

#ifndef HZ_PATHS_H
#define HZ_PATHS_H

#include "game.h"

/* Unit u on its way to post `post` (g->posts' index): where it drives at
 * next, a place down the ground's shortest way there (a unit's x, y), the
 * farthest of the next steps it can drive at in a straight line. False:
 * no way from where it is, or already there. */
bool paths_next(const HzGame *g, const HzUnit *u, int post, s16 *wx,
                s16 *wy);

/* The ground's cost from unit u's place to post `post` (10 a tile's
 * step), PATHS_NO_WAY when it can't get there. */
#define PATHS_NO_WAY 0xFFFFu
u16 paths_cost(const HzGame *g, const HzUnit *u, int post);

/* Every field the game's units could want made now (Game_Start, with
 * PATHS): each goal (an outpost, an HQ) for each unit type that moves
 * (not the SUPPLY), so none is made in play. 3 a goal (6 where a current
 * makes speed matter). */
void paths_prepare(const HzGame *g);

/* (Session 72) REPAIR: the repair truck's field to each goal made now
 * (Game_Start, with REPAIR). */
void paths_prepare_repair(const HzGame *g);

/* What the current under unit u (unit_push) adds to its velocity in its
 * next move, as unit_move adds it: (*px, *py); 0, 0 none. */
void paths_push(const HzUnit *u, long *px, long *py);

/* (Session 83) Unit u, on its way to post `post`, has run into a unit:
 * the ground's shortest way there with the units standing about as walls
 * (paths_standing), as up to `max` places (tiles; a place's middle is its
 * tile x 8) to drive at in turn, each in a straight line from the one
 * before, the first from where u is. *more: the way goes on past the last
 * (look again from there). 0: no way round them, none at all, or u is
 * there. */
int paths_round(const HzGame *g, const HzUnit *u, int post, u8 *xs, u8 *ys,
                int max, bool *more);

/* (Session 83) Is unit o one paths_round goes round: one that can't move,
 * is held by a SUPPLY, or has thought this many times where it stands
 * (HzUnitAI.still)? One on its way, or stopped a moment (turning, or
 * behind another), is gone from there by the time it is reached. */
#define PATHS_STILL 10
bool paths_standing(const HzUnit *o);

/* (Session 83) For the tools, to compare: false, paths_round finds no way
 * (units drive as before it). True in the game. */
extern bool paths_round_on;

#endif
