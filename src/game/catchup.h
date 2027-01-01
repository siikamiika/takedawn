/* catchup.h - the catch-up boost's rules (catchup.c, docs/catchup-boost.md):
 * who loses the boost, who has it without end, and where an online game's
 * record says that it is on. Pure: no guest, tested in tests/catchup. */
#ifndef BO3_CATCHUP_H
#define BO3_CATCHUP_H

#include <stdint.h>
#include <stdlib.h>

/* The stage's mode objects ([[0x4D5370] + 0x1B8], NTSC-U) where the places
 * are those of a race. The title sorts the cars and numbers them in every
 * mode, Road Rage too, so the place alone does not say so. */
#define CU_MODE_RACE        0x004D4B40u     /* one player: Race, against five rivals or one */
#define CU_MODE_RACE_TOUR   0x004D4BD8u     /* one player, World Tour: the other event with five rivals */
#define CU_MODE_RACE_2P     0x004D4E54u     /* split screen: Race */
#define CU_MODE_RACE_ONLINE 0x004D4F14u     /* online: Single Race */

static inline int bo3_catchup_mode(uint32_t mode)
{
    return mode == CU_MODE_RACE || mode == CU_MODE_RACE_TOUR ||
           mode == CU_MODE_RACE_2P || mode == CU_MODE_RACE_ONLINE;
}

typedef struct {
    int place;              /* 1 = first, 0 = not sorted yet */
    uint32_t phase;         /* 3 = its race is over */
    uint32_t result;        /* then: 1 = it finished, anything else = it is out */
    int silent;             /* online: nothing heard from its player's copy for a while */
} cu_car;

#define CU_SILENT_MS    5000u

enum { CU_NONE = 0, CU_LEADER, CU_LAST, CU_BEHIND };

/* A car that is out (its player left the game, it was eliminated) keeps its
 * number and its place in the title's list. One whose player's copy died does
 * not even get that far: to the title it stands on the road, linked. */
static inline int bo3_catchup_out(const cu_car *c)
{
    return c->phase == 3u ? c->result != 1u : c->silent;
}

/* What cars[me] is among the n cars: those that are out count neither as
 * ahead nor as behind. */
static inline int bo3_catchup_role(const cu_car *cars, int n, int me)
{
    int i, ahead = 0, behind = 0;
    if (me < 0 || me >= n || cars[me].place < 1)
        return CU_NONE;
    for (i = 0; i < n; i++) {
        if (i == me || cars[i].place < 1 || bo3_catchup_out(&cars[i]))
            continue;
        if (cars[i].place < cars[me].place)
            ahead++;
        else
            behind++;
    }
    if (!ahead && behind)
        return CU_LEADER;
    if (ahead && !behind)
        return CU_LAST;
    if (ahead && behind && cars[me].place > (n / 2))
        return CU_BEHIND;
    return CU_NONE;
}

/* An online game's PARAMS: nine numbers, each followed by a comma. The title
 * writes the last one as 0 and never uses it: ours, 1 = catch-up boost. */
#define CU_PARAM_MODE   2           /* 0 = Single Race */
#define CU_PARAM_RULE   8

/* number n (0 = the first) of PARAMS, 0 when it is not there */
static inline long bo3_catchup_param(const char *params, int n)
{
    while (n-- > 0) {
        while (*params && *params != ',')
            params++;
        if (!*params++)
            return 0;
    }
    return strtol(params, NULL, 10);
}

static inline int bo3_catchup_params_on(const char *params)
{
    return bo3_catchup_param(params, CU_PARAM_MODE) == 0 &&
           (bo3_catchup_param(params, CU_PARAM_RULE) & 1) != 0;
}

/* What a new game of this copy starts with. again: the game of the last race
 * made again, which keeps its rule (before); quick: a QUICK PLAY game, whose
 * players never chose the rule. */
static inline int bo3_catchup_new_game(int again, int before, int quick, int setting)
{
    if (quick)
        return 0;
    return again ? before : setting;
}

/* The lobby's Options menu (Y): room for seven rows. */
#define CU_MENU_ROWS    7
#define CU_MENU_ACT     7u          /* our row's action; the title's are 0 to 6 and it ignores others */
#define CU_MENU_GAME    2u          /* its game options row: only the host has it */

/* where our row goes: under the game options row, -1 = not in this menu */
static inline int bo3_catchup_menu_row(const uint32_t *act, int n)
{
    int i;
    if (n < 1 || n >= CU_MENU_ROWS)
        return -1;
    for (i = 0; i < n; i++)
        if (act[i] == CU_MENU_GAME)
            return i + 1;
    return -1;
}

/* the module (catchup.c); on the PAL discs every one does nothing */
void bo3_catchup_start(void);
/* the game this copy is in has the rule, as its record says (the lobby line) */
int  bo3_catchup_lobby_on(void);

#endif
