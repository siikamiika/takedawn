#include <stdio.h>

#include "catchup.h"

static int s_fail;

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

static void test_modes(void)
{
    /* Road Rage, Burning Lap, Crash, split-screen Road Rage, online Road Rage,
     * no mode (the front end): the title numbers the cars there too */
    static const uint32_t other[] = { 0x4D4C28u, 0x4D4B8Cu, 0x4D4C9Cu, 0x4D4EA0u, 0x4D4F78u, 0u };
    unsigned i;
    CHECK(bo3_catchup_mode(CU_MODE_RACE) && bo3_catchup_mode(CU_MODE_RACE_TOUR));
    CHECK(bo3_catchup_mode(CU_MODE_RACE_2P) && bo3_catchup_mode(CU_MODE_RACE_ONLINE));
    for (i = 0; i < sizeof other / sizeof *other; i++)
        CHECK(!bo3_catchup_mode(other[i]));
}

static void test_roles(void)
{
    cu_car c[4] = { { 2, 2, 0, 0 }, { 1, 2, 0, 0 }, { 4, 2, 0, 0 }, { 3, 2, 0, 0 } };

    CHECK(bo3_catchup_role(c, 4, 1) == CU_LEADER);
    CHECK(bo3_catchup_role(c, 4, 0) == CU_NONE);
    CHECK(bo3_catchup_role(c, 4, 3) == CU_NONE);
    CHECK(bo3_catchup_role(c, 4, 2) == CU_LAST);
    CHECK(bo3_catchup_role(c, 4, -1) == CU_NONE);       /* not in the list */
    CHECK(bo3_catchup_role(c + 1, 1, 0) == CU_NONE);    /* alone */

    /* the last one leaves: the one before is last */
    c[2].phase = 3; c[2].result = 0;
    CHECK(bo3_catchup_role(c, 4, 3) == CU_LAST);
    /* the first one leaves, its number still the best: the next leads */
    c[1].phase = 3; c[1].result = 0;
    CHECK(bo3_catchup_role(c, 4, 0) == CU_LEADER);
    /* everyone else is gone */
    c[3].phase = 3; c[3].result = 5;
    CHECK(bo3_catchup_role(c, 4, 0) == CU_NONE);

    /* the winner is over the line: 2nd may boost, the last is still last */
    c[1].result = 1;
    c[3].phase = c[2].phase = 2;
    CHECK(bo3_catchup_role(c, 4, 0) == CU_NONE);
    CHECK(bo3_catchup_role(c, 4, 2) == CU_LAST);

    /* a player's copy died: the title knows nothing of it */
    c[2].silent = 1;
    CHECK(bo3_catchup_role(c, 4, 3) == CU_LAST);
    /* the winner's copy may go quiet, it has still won */
    c[1].silent = 1;
    CHECK(bo3_catchup_role(c, 4, 0) == CU_NONE);

    /* not sorted yet */
    c[0].place = c[1].place = c[2].place = c[3].place = 0;
    CHECK(bo3_catchup_role(c, 4, 0) == CU_NONE);
}

static void test_params(void)
{
    CHECK(bo3_catchup_params_on("-1622913024,0,0,16842788,50331648,-994224003,0,0,1,"));
    CHECK(!bo3_catchup_params_on("-1622913024,0,0,16842788,50331648,-994224003,0,0,0,"));
    CHECK(!bo3_catchup_params_on("-1622913024,0,1,16842788,50331648,-994224003,0,0,1,"));    /* Road Rage */
    CHECK(!bo3_catchup_params_on("1,2,0,3,"));
    CHECK(!bo3_catchup_params_on(""));
    CHECK(bo3_catchup_param("-7,8", 0) == -7 && bo3_catchup_param("-7,8", 1) == 8);
}

static void test_new_game(void)
{
    CHECK(bo3_catchup_new_game(0, 0, 0, 1) == 1);
    CHECK(bo3_catchup_new_game(0, 1, 0, 0) == 0);   /* the last game's rule is not this one's */
    CHECK(bo3_catchup_new_game(0, 0, 1, 1) == 0);   /* QUICK PLAY */
    CHECK(bo3_catchup_new_game(1, 1, 0, 0) == 1);   /* made again after a race */
    CHECK(bo3_catchup_new_game(1, 0, 0, 1) == 0);
    CHECK(bo3_catchup_new_game(1, 1, 1, 1) == 0);
}

static void test_menu(void)
{
    static const uint32_t host[] = { 0, 1, 2, 4, 5, 6 }, guest[] = { 1, 4, 6 }, full[] = { 0, 1, 2, 3, 4, 5, 6 };
    CHECK(bo3_catchup_menu_row(host, 6) == 3);
    CHECK(bo3_catchup_menu_row(guest, 3) == -1);
    CHECK(bo3_catchup_menu_row(full, 7) == -1);
}

int main(void)
{
    test_modes();
    test_roles();
    test_params();
    test_new_game();
    test_menu();
    printf("%s\n", s_fail ? "FAILED" : "ok");
    return s_fail != 0;
}
