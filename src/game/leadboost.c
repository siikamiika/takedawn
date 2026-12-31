/*
 * leadboost.c - game.leader_no_boost (RECOMP_GAME_LEADER_NO_BOOST=1): a
 * player in first place of a race cannot boost. docs/leader-no-boost.md.
 *
 * sub_00117F90 turns a player's pad into the controls byte of the car's
 * physics (+0x13FC), bit 4 the boost. At 0x1180E9 every way of setting the
 * bit has joined. The mark there clears it for the leader, and the title does
 * what it does when the button is let go: no new boost starts (sub_0017A5B0
 * is not called), a running one is asked to stop (+0x11EF) and ends after the
 * title's minimum time. Rivals and a player car the AI drives take another
 * path (sub_00104D30) and never get here. Online each copy does this for its
 * own player only, so every player has to switch it on.
 *
 * NTSC-U only: the mode objects' addresses on the PAL discs are not known,
 * so config/pal and config/pal-ensv have no such mark.
 */
#include <stdint.h>
#include <stddef.h>

#include "platform/recomp_env.h"
#include "platform/recomp_patch.h"
#include "recomp_types.h"
#include "region.h"
#include "leadboost.h"

#if !(defined(BO3_REGION_PAL) && BO3_REGION_PAL)

extern RECOMP_TLS uint32_t g_ebx;
extern ptrdiff_t g_xbox_mem_offset;

#define LB_M8(va)  (*(uint8_t *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(va)))
#define LB_M16(va) (*(int16_t *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(va)))
#define LB_M32(va) (*(uint32_t *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(va)))

#define LB_KEY          "game.leader_no_boost"
#define LB_STAGE        0x004D5370u     /* the current module; its mode object at + 0x1B8 */
#define LB_RACERS       0x0073A19Cu     /* the number of cars racing */
#define LB_PHYS_CTL     0x13FCu         /* the controls byte, ebx at the mark */
#define LB_PHYS_CAR     0x1580u         /* the player car */
#define LB_CAR_PLACE    0x10D0u         /* int16: the place, sorted twice a second */
#define LB_CAR_LOCKED   0x11F1u         /* byte: the boost cannot be let go */
#define LB_CTL_BOOST    4u
#define LB_CAR_BOOST_MAX 0x11D0u        /* float/uint32: the boost bar's size */
#define LB_CAR_BOOST_CUR 0x11D4u        /* float/uint32: what is currently in the bar */

static void lb_controls(void)
{
    uint32_t car, stage, mode, racers;
    int16_t place;

    if (!recomp_patch_on(LB_KEY, "1", 0))
        return;

    car = LB_M32(g_ebx - LB_PHYS_CTL + LB_PHYS_CAR);
    stage = LB_M32(LB_STAGE);
    if (!stage)
        return;

    mode = LB_M32(stage + 0x1B8u);
    place = LB_M16(car + LB_CAR_PLACE);
    racers = LB_M32(LB_RACERS);

    /* Leader: clear boost button bit (unless boost release is locked) */
    if ((LB_M8(g_ebx) & LB_CTL_BOOST) && !LB_M8(car + LB_CAR_LOCKED) &&
        bo3_leader_no_boost(mode, place, racers)) {
        LB_M8(g_ebx) &= (uint8_t)~LB_CTL_BOOST;
    }

    /* Laggard: keep boost bar filled to max capacity */
    if (bo3_laggard_boost(mode, place, racers)) {
        LB_M32(car + LB_CAR_BOOST_CUR) = LB_M32(car + LB_CAR_BOOST_MAX);
    }
}

void bo3_leadboost_start(void)
{
    recomp_patch_enable(LB_KEY, RENV_GAME_LEADER_NO_BOOST);
    recomp_patch_on_mark("lb_controls", lb_controls);
}

#else

void bo3_leadboost_start(void) { }

#endif
