#include <stdio.h>

#include "leadboost.h"

static int s_fail;

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

int main(void)
{
    static const uint32_t race[] = { LB_MODE_RACE, LB_MODE_RACE_TOUR, LB_MODE_RACE_2P, LB_MODE_RACE_ONLINE };
    /* Road Rage, Burning Lap, Crash, split-screen Road Rage, online Road Rage,
     * no mode (the front end): the title numbers the cars there too */
    static const uint32_t other[] = { 0x4D4C28u, 0x4D4B8Cu, 0x4D4C9Cu, 0x4D4EA0u, 0x4D4F78u, 0u };
    unsigned i;

    for (i = 0; i < sizeof race / sizeof *race; i++) {
        CHECK(bo3_leader_no_boost(race[i], 1, 6));
        CHECK(!bo3_leader_no_boost(race[i], 2, 6));
        CHECK(!bo3_leader_no_boost(race[i], 0, 6));     /* not sorted yet */
        CHECK(!bo3_leader_no_boost(race[i], 1, 1));     /* nobody to lead */
    }
    for (i = 0; i < sizeof other / sizeof *other; i++)
        CHECK(!bo3_leader_no_boost(other[i], 1, 6));
    printf("%s\n", s_fail ? "FAILED" : "ok");
    return s_fail != 0;
}
