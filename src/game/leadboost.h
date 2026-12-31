/* leadboost.h - who loses the boost at game.leader_no_boost (leadboost.c,
 * docs/leader-no-boost.md). Pure: no guest, tested in tests/leadboost. */
#ifndef BO3_LEADBOOST_H
#define BO3_LEADBOOST_H

#include <stdint.h>

/* The stage's mode objects ([[0x4D5370] + 0x1B8], NTSC-U) where first place
 * is the lead of a race. The title sorts the cars and numbers them in every
 * mode, Road Rage too, so the place alone does not say so. */
#define LB_MODE_RACE        0x004D4B40u     /* one player: Race, against five rivals or one */
#define LB_MODE_RACE_TOUR   0x004D4BD8u     /* one player, World Tour: the other event with five rivals */
#define LB_MODE_RACE_2P     0x004D4E54u     /* split screen: Race */
#define LB_MODE_RACE_ONLINE 0x004D4F14u     /* online: Single Race */

/* mode: the mode object; place: the car's, 1 = first; racers: cars racing */
static inline int bo3_leader_no_boost(uint32_t mode, int place, uint32_t racers)
{
    return place == 1 && racers > 1 &&
           (mode == LB_MODE_RACE || mode == LB_MODE_RACE_TOUR ||
            mode == LB_MODE_RACE_2P || mode == LB_MODE_RACE_ONLINE);
}

static inline int bo3_laggard_boost(uint32_t mode, int place, uint32_t racers)
{
    return place == racers && racers > 1 &&
           (mode == LB_MODE_RACE || mode == LB_MODE_RACE_TOUR ||
            mode == LB_MODE_RACE_2P || mode == LB_MODE_RACE_ONLINE);
}

#endif
