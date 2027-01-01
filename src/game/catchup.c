/*
 * catchup.c - the catch-up boost: in a race the leading player cannot boost
 * and the last one's boost never runs out. docs/catchup-boost.md.
 *
 * sub_00117F90 turns a player's pad into the controls byte of the car's
 * physics (+0x13FC), bit 4 the boost. At 0x1180E9 every way of setting the
 * bit has joined. The mark there clears it for the leader, and the title does
 * what it does when the button is let go: no new boost starts (sub_0017A5B0
 * is not called), a running one is asked to stop (+0x11EF) and ends after the
 * title's minimum time. For the last player it fills the boost bar. Rivals and
 * a player car the AI drives take another path (sub_00104D30) and never get
 * here.
 *
 * Offline the setting game.catchup_boost (RECOMP_GAME_CATCHUP_BOOST=1)
 * decides. Online the host does, for everyone: each copy runs its own
 * player's car, so each needs to know. The rule travels in the game's PARAMS
 * (catchup.h), which the lobby server hands to every player, and each copy
 * takes it at the race start with the track and the laps (sub_000A3AA0). The
 * host changes it in the lobby's Options menu.
 *
 * NTSC-U only: the mode objects' addresses on the PAL discs are not known,
 * so config/pal and config/pal-ensv have no such marks.
 */
#include "catchup.h"

#include "region.h"

#if !(defined(BO3_REGION_PAL) && BO3_REGION_PAL)

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "platform/recomp_env.h"
#include "platform/recomp_patch.h"
#include "quickplay.h"
#include "recomp_types.h"

extern RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_esp, g_ebx, g_esi, g_edi, g_ebp, g_seh_ebp;
extern ptrdiff_t g_xbox_mem_offset;

extern void sub_001D2879(void);     /* the title's heap: (size, tag), stdcall */
extern void sub_001BC710(void);     /* the game record into a request (ecx session; the request) */

#define CU_P(va)   ((uintptr_t)g_xbox_mem_offset + (uint32_t)(va))
#define CU_M8(va)  (*(uint8_t *)CU_P(va))
#define CU_M16(va) (*(uint16_t *)CU_P(va))
#define CU_M32(va) (*(uint32_t *)CU_P(va))

#define CU_LOG(...) do { fprintf(stderr, "[CATCHUP] " __VA_ARGS__); fputc('\n', stderr); fflush(stderr); } while (0)

#define CU_KEY          "game.catchup_boost"
#define CU_STAGE        0x004D5370u     /* the current module; its mode object at + 0x1B8 */
#define CU_RACERS       0x0073A19Cu     /* the number of cars racing ... */
#define CU_RACER_PTRS   0x0073A1A8u     /* ... and their pointers */
#define CU_PHYS_CTL     0x13FCu         /* the controls byte, ebx at the mark */
#define CU_PHYS_CAR     0x1580u         /* the player car */
#define CU_CAR_PLACE    0x10D0u         /* int16: the place, sorted twice a second */
#define CU_CAR_RESULT   0x10D8u
#define CU_CAR_PHASE    0x134Cu
#define CU_CAR_LOCKED   0x11F1u         /* byte: the boost cannot be let go */
#define CU_CAR_BAR_SIZE 0x11D0u         /* float: the boost bar's size ... */
#define CU_CAR_BAR      0x11D4u         /* ... and what is in it */
#define CU_CTL_BOOST    4u

#define CU_PEER_CAR     0x6F0u          /* another player's object: the car */

#define CU_SESSION      0x0057BCFCu     /* the online session; its game record at + 0x38 */
#define CU_REC_PARAMS   0x8Cu           /* the record's PARAMS text */

/* the lobby screen: its Options menu, and what its frame (sub_0009EE60) does
 * when the game options page comes back: with the byte at +8 set it sends the
 * request at +0x12E0 to the server, waits and goes back to the lobby */
#define CU_SCR_SEND     0x8u
#define CU_SCR_ROWS     0x1288u         /* 8 bytes a row: its text, then two flags */
#define CU_SCR_ACTS     0x12C0u
#define CU_SCR_NROWS    0x12DCu
#define CU_SCR_REQUEST  0x12E0u

#define CU_HEAP_TAG     0x54454E58u     /* "XNET" */
#define CU_TEXT_UNITS   32u

static int s_host;          /* the game this copy hosts has the rule */
static int s_race;          /* the online race has it, taken at its start */
static struct { uint32_t car; unsigned long long ms; } s_heard[8];      /* the last word from each other player */
static uint32_t s_text;     /* our row's text, on the title's heap */

static int cu_ok_va(uint32_t va) { return va >= 0x10000u && va < 0x04000000u - 0x2000u; }

static int cu_setting(void) { return recomp_patch_on(CU_KEY, "1", 0) != 0; }

static unsigned long long cu_ms(void)
{
#ifdef _WIN32
    return (unsigned long long)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000ull + (unsigned long long)ts.tv_nsec / 1000000ull;
#endif
}

/* the PARAMS of the game this copy is in, "" when it is in none */
static const char *cu_params(void)
{
    uint32_t rec;
    if (!g_xbox_mem_offset)
        return "";
    rec = CU_M32(CU_SESSION + 0x38u);
    return cu_ok_va(rec) ? (const char *)CU_P(rec + CU_REC_PARAMS) : "";
}

/* a title function from inside a mark: argbytes of arguments are pushed
 * already, and every register is as before after it */
static uint32_t cu_call(void (*fn)(void), uint32_t argbytes)
{
    uint32_t a = g_eax, c = g_ecx, d = g_edx, sp = g_esp, b = g_ebx, si = g_esi, di = g_edi, bp = g_ebp,
             seh = g_seh_ebp, r;
    PUSH32(g_esp, 0);
    fn();
    r = g_eax;
    g_eax = a; g_ecx = c; g_edx = d; g_esp = sp + argbytes; g_ebx = b; g_esi = si; g_edi = di; g_ebp = bp;
    g_seh_ebp = seh;
    return r;
}

/* ---- the race ---- */

/* sub_00102810: a car's state came in from another player's copy (ebx the
 * player) */
static void cu_heard(void)
{
    uint32_t car = CU_M32(g_ebx + CU_PEER_CAR);
    int i;
    for (i = 0; i < 8; i++)
        if (!s_heard[i].car || s_heard[i].car == car) {
            s_heard[i].car = car;
            s_heard[i].ms = cu_ms();
            return;
        }
}

static int cu_silent(uint32_t car, unsigned long long now)
{
    int i;
    for (i = 0; i < 8; i++)
        if (s_heard[i].car == car)
            return now - s_heard[i].ms > CU_SILENT_MS;
    return 0;
}

static void cu_controls(void)
{
    uint32_t car, stage, mode, n, i;
    cu_car cars[8];
    unsigned long long now = cu_ms();
    int me = -1, role;

    stage = CU_M32(CU_STAGE);
    if (!stage)
        return;
    mode = CU_M32(stage + 0x1B8u);
    if (!bo3_catchup_mode(mode) || !(mode == CU_MODE_RACE_ONLINE ? s_race : cu_setting()))
        return;

    car = CU_M32(g_ebx - CU_PHYS_CTL + CU_PHYS_CAR);
    n = CU_M32(CU_RACERS);
    if (n > 8u)
        n = 8u;
    for (i = 0; i < n; i++) {
        uint32_t c = CU_M32(CU_RACER_PTRS + 4u * i);
        if (c == car)
            me = (int)i;
        cars[i].place = (int16_t)CU_M16(c + CU_CAR_PLACE);
        cars[i].phase = CU_M32(c + CU_CAR_PHASE);
        cars[i].result = CU_M32(c + CU_CAR_RESULT);
        cars[i].silent = mode == CU_MODE_RACE_ONLINE && cu_silent(c, now);
    }
    role = bo3_catchup_role(cars, (int)n, me);
    if (role == CU_LEADER && !CU_M8(car + CU_CAR_LOCKED))
        CU_M8(g_ebx) &= (uint8_t)~CU_CTL_BOOST;
    else if (role == CU_LAST)
        CU_M32(car + CU_CAR_BAR) = CU_M32(car + CU_CAR_BAR_SIZE);
    else if (role == CU_BEHIND)
        CU_M32(car + CU_CAR_BAR) = CU_M32(car + CU_CAR_BAR_SIZE);
}

/* sub_000A3AA0, the game record into the race's settings: every copy runs it
 * at the race start (the host through quickplay.c, BO-384). The record may be
 * gone a frame later. */
static void cu_race(void)
{
    int on = bo3_catchup_params_on(cu_params());
    if (on != s_race)
        CU_LOG("online races: %s (the game's PARAMS %s)", on ? "on" : "off", cu_params());
    s_race = on;
    memset(s_heard, 0, sizeof s_heard);
}

/* ---- the game's PARAMS, on the host ---- */

/* the nine numbers are on the stack, about to be written as text: esp points
 * at their address */
static void cu_put(const char *what)
{
    uint32_t w = CU_M32(g_esp);
    int on = s_host && CU_M32(w + 4u * CU_PARAM_MODE) == 0;
    CU_M32(w + 4u * CU_PARAM_RULE) = (uint32_t)on;
    CU_LOG("%s: %s", what, on ? "on" : "off");
}

static void cu_create(void)
{
    int again, quick;
    bo3_quickplay_making(&again, &quick);
    s_host = bo3_catchup_new_game(again, s_host, quick, cu_setting());
    cu_put("this copy makes a game");
}

static void cu_update(void) { cu_put("this copy changes its game"); }

/* ---- the lobby's Options menu, on the host ---- */

static uint32_t cu_text(void)
{
    const char *t = s_host ? "CATCH-UP BOOST: ON" : "CATCH-UP BOOST: OFF";
    uint32_t i;
    if (!s_text) {
        PUSH32(g_esp, CU_HEAP_TAG);
        PUSH32(g_esp, CU_TEXT_UNITS * 2u);
        s_text = cu_call(sub_001D2879, 8u);
        if (!s_text)
            return 0;
    }
    for (i = 0; t[i]; i++)
        CU_M16(s_text + 2u * i) = (uint8_t)t[i];
    CU_M16(s_text + 2u * i) = 0;
    return s_text;
}

/* sub_0009FE30 has its rows (esi the screen, dl their number) and counts them
 * next */
static void cu_menu(void)
{
    uint32_t scr = g_esi, text, act[CU_MENU_ROWS];
    int n = CU_M8(scr + CU_SCR_NROWS), at, i;

    /* Single Race only, and there the title has six rows at most */
    if (n >= CU_MENU_ROWS || bo3_quickplay_host_game() || bo3_catchup_param(cu_params(), CU_PARAM_MODE) != 0)
        return;
    for (i = 0; i < n; i++)
        act[i] = CU_M32(scr + CU_SCR_ACTS + 4u * (uint32_t)i);
    at = bo3_catchup_menu_row(act, n);
    if (at < 0 || !(text = cu_text()))
        return;
    memmove((void *)CU_P(scr + CU_SCR_ROWS + 8u * (uint32_t)(at + 1)),
            (const void *)CU_P(scr + CU_SCR_ROWS + 8u * (uint32_t)at), 8u * (size_t)(n - at));
    memmove((void *)CU_P(scr + CU_SCR_ACTS + 4u * (uint32_t)(at + 1)),
            (const void *)CU_P(scr + CU_SCR_ACTS + 4u * (uint32_t)at), 4u * (size_t)(n - at));
    CU_M32(scr + CU_SCR_ROWS + 8u * (uint32_t)at) = text;
    CU_M32(scr + CU_SCR_ROWS + 8u * (uint32_t)at + 4u) = 0;
    CU_M32(scr + CU_SCR_ACTS + 4u * (uint32_t)at) = CU_MENU_ACT;
    n++;
    CU_M8(scr + CU_SCR_NROWS) = (uint8_t)n;
    g_edx = (g_edx & ~0xFFu) | (uint32_t)n;
}

/* sub_000A07F0: A on a row (ebx its action, edi the screen) */
static void cu_menu_press(void)
{
    if (g_ebx != CU_MENU_ACT)
        return;
    s_host = !s_host;
    CU_LOG("the host turns it %s", s_host ? "on" : "off");
    g_ecx = CU_SESSION;
    PUSH32(g_esp, g_edi + CU_SCR_REQUEST);
    cu_call(sub_001BC710, 4u);
    CU_M8(g_edi + CU_SCR_SEND) = 1;
}

int bo3_catchup_lobby_on(void) { return bo3_catchup_params_on(cu_params()); }

void bo3_catchup_start(void)
{
    recomp_patch_enable(CU_KEY, RENV_GAME_CATCHUP_BOOST);
    recomp_patch_on_mark("cu_controls", cu_controls);
    recomp_patch_on_mark("cu_heard", cu_heard);
    recomp_patch_on_mark("cu_race", cu_race);
    recomp_patch_on_mark("cu_create", cu_create);
    recomp_patch_on_mark("cu_update", cu_update);
    recomp_patch_on_mark("cu_menu", cu_menu);
    recomp_patch_on_mark("cu_menu_press", cu_menu_press);
}

#else

void bo3_catchup_start(void) { }
int  bo3_catchup_lobby_on(void) { return 0; }

#endif
