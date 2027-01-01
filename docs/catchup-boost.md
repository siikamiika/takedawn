# Catch-up boost (`game.catchup_boost`)

Keeps races close. In a race

- the player who **leads cannot boost** until someone passes them,
- the boost of the player who is **last never runs out**.

Off by default. Offline each player sets it for their own game; online the
host sets it for everyone. North American disc only ([below](#the-pal-discs)).

## Using it

**One player and split screen.** Overlay Game page, "Catch-up boost";
`settings.toml` `[game] catchup_boost`; `RECOMP_GAME_CATCHUP_BOOST=1`. A change
is live.

**Online.** The host's game has the rule or has it not, and every player in it
gets the same, whatever their own setting says.

- A game made with CREATE GAME starts with the host's own setting.
- The host changes it in the game lobby: Options (Y), CATCH-UP BOOST: ON / OFF.
  A switches it, the title sends the game's settings as after any change, and
  the lobby comes back. Only the host has the row, and only in Single Race.
- While it is on, the lobby's top line says CATCH-UP BOOST IS ON, 3 s in every
  9, to everyone in the lobby.
- It is fixed at the race start. The game made again after the race keeps it.
- QUICK PLAY games never have it, and no row: their players did not choose it.
- The overlay's setting does not change a game that is already made.

**Everyone needs a build that has it.** A copy without it (Takedawn 0.3.1 and
older) plays in such a game as if nothing was set, and nothing tells the
others. A copy with the older `game.leader_no_boost` follows its own setting,
not the host's. That old key is not read any more.

## What it does exactly

- Players only. Rivals boost as they always did, in 1st and in last place too.
- Places count over all cars. In split screen with a rival in the lead both
  players can boost; with a rival in last place nobody gets the endless boost.
- With two cars, one cannot boost and the other always can.
- Cars that are out do not count (a player who left, an eliminated car, a copy
  not heard of for 5 s). Alone on the road, a player has the normal boost.
- Races only: one-player Race (its one-rival form too), World Tour's other
  event with five rivals, split-screen Race, online Single Race. Not Road
  Rage, Burning Lap or Crash.
- A boost that is running when the player takes the lead ends as if the button
  was let go. The leader's bar still fills and keeps what it has.
- The title sorts the places twice a second, so a change can come up to half a
  second after a pass.

## How it works

### In the race

`sub_00117F90` turns a player's pad into the controls byte of the car's
physics (+0x13FC); bit 4 is the boost. At `0x1180E9` every way of setting the
bit has joined. The mark `cu_controls` there calls `src/game/catchup.c`. For the
leader it clears the bit, and the title does what it does without the button.
For the last player it sets what is in the boost bar to the bar's size, each
time the title reads the pad.

It leaves a leader's boost alone whose release the title ignores (+0x11F1):
without the bit but with no way to stop, such a boost would be half on.

Online each copy runs this for its own player only: the other cars come from
their own copies. So every copy has to know the rule.

| Address (NTSC-U) | What |
|---|---|
| car + 0x10D0 | int16, the place, 1 = first |
| car + 0x10D8 | the result, once the race is over for the car: 1 = finished |
| car + 0x119C | the boost object (below) |
| car + 0x134C | the phase: 2 racing, 3 over |
| physics + 0x13FC | the controls byte; bit 4 the boost |
| physics + 0x1580 | the player car |
| `0x73A19C`, `0x73A1A8` | the number of cars racing, and their pointers |
| `[0x4D5370]` + 0x1B8 | the stage's mode object |
| another player's object + 0x6F0 | that player's car |

### From the host to everyone

A game on the lobby server has `PARAMS`, nine numbers that hold its mode,
track, laps and so on:

    PARAMS=-1622913024,0,0,16842788,50331648,-994224003,0,0,1,
                         |                                  |
                         mode, 0 = Single Race              the catch-up boost

The title builds the nine numbers on its stack (`sub_001BAAF0` for `gcre`, a new
game; `sub_001BC480` for `gset`, a changed one) and copies only eight into them;
the ninth is always 0. On the way in it parses nine (`sub_001B8EF0`) and uses
eight. So the ninth is free, and it goes where the track goes: the server
stores and sends `PARAMS` as it is, to every player, those who join later
included. Nothing in the server or the protocol is new. Bit 0 is the rule; the
other bits are free and are sent as 0.

| Mark | At | What |
|---|---|---|
| `cu_create` | `0x1BAB65` | the host makes a game: what the rule is (`bo3_catchup_new_game`), and into the ninth number |
| `cu_update` | `0x1BC4F5` | the host changes its game (track, laps, the row below): into the ninth number again |
| `cu_race` | `0xA3AB4` | `sub_000A3AA0`, the game record into the race's settings: every copy takes the rule from the record here. The guests run it when the record says that the race is on, the host with its start (`src/game/quickplay.c`, BO-384) |
| `cu_heard` | `0x102997` | a car's state from another player came in |

The rule is taken at the race start because every copy drops its lobby
connection then, and the record with it.

### The lobby's Options menu

`sub_0009FE30` builds the menu in the lobby screen object: up to seven rows of a
text pointer and two flags (+0x1288, 8 bytes each), each one's action (+0x12C0)
and their number (+0x12DC). In Single Race the title uses six at most. The mark
`cu_menu` (`0xA0111`) puts ours under GAME OPTIONS, the row that only the host
has, with the action 7.

`sub_000A07F0` takes the A press. It knows the actions 0 to 6 and ignores any
other, so the mark `cu_menu_press` (`0xA0899`) has the 7 to itself. It fills the
screen's request (+0x12E0) from the record and sets the byte at +8, which is how
the title's own game options page says "send this": the lobby's frame
(`sub_0009EE60` at `0x9F17F`) sends it, waits for the server and opens the lobby
again.

## How it was found

All of it from the reader's own `default.xbe`: `./regen.sh --disasm` leaves
the listing (`build/xr/disasm/asm/text.asm`), the strings with the code that
uses them (`strings.json`) and the call graph (`functions.json`).

### The boost

1. `strings.json` has the title's tuning names. "Minimum Boost Time
   (seconds)", "Minimum Boost Recovery Time (seconds)", "Boost Bar sizes" and
   "Boost Rate" are all used by `sub_0017A0F0`, which ties each name to a
   variable: `0x3F72DC`, `0x3F72E0`, `0x3F72E4`, `0x3F7304`.
2. The functions right after it read those variables, all through one object.
   What each does with the fields gives their meaning:

   | Function | What it does |
   |---|---|
   | `sub_0017A3C0` | sets the object up |
   | `sub_0017A530` | adds boost, up to the bar's size |
   | `sub_0017A5B0` | starts a boost: refuses while one runs, with too little in the bar, or before the recovery time is over |
   | `sub_0017A480` | drains the bar; ends the boost when a stop was asked for and the minimum time is over, or the bar is empty |

   | Field | In the car | What |
   |---|---|---|
   | +0x34, +0x38 | +0x11D0, +0x11D4 | the bar's size, what is in it |
   | +0x24, +0x28 | +0x11C0, +0x11C4 | when the last boost started, ended |
   | +0x52 | +0x11EE | boosting |
   | +0x53 | +0x11EF | asked to stop |
   | +0x55 | +0x11F1 | the button's release is ignored |

3. `functions.json` has two callers of `sub_0017A5B0`. Both pass car + 0x119C.
   `sub_00117F90` reads the pad: a player. `sub_00105340`, under
   `sub_00104D30`, is the AI's. `sub_00117F90` itself jumps to
   `sub_00104D30` when the car's "AI drives" byte (+0x27D8, known from
   `src/game/autopilot.c`) is set. So a change in the pad's path cannot reach
   a rival.

The end of the pad's path is what the setting uses:

    001180D7  or    byte ptr [ebx], 4        ; the boost bit, from the button
                                             ; or a boost that is held on
    ...
    001180E9  push  0                        ; every path is here: THE MARK
    ...
    001180F7  test  byte ptr [ebx], 4
    00118106  je    0x11811B
    00118114  call  0x17A5B0                 ; held, not boosting: start
    ...
    00118129  mov   byte ptr [eax+0x11EF], 1 ; not held, boosting: stop

### The place

`src/game/autopilot.c` already knew car + 0x10D0 as the placing in the
results. Whether it is right during a race was the question. The one place
that writes it is `0x18E8EA` in `sub_0018E890`: it sorts all the cars and
numbers them from 1, whenever its counter (`0x735550` + 0x18, 0 to 29,
docs/rival-marker.md) is 0. So it is live, twice a second.

The comparison (`sub_00194200`) puts finished cars first, then those whose
byte +0x19A8 says that they still take part, then by progress. No car ever
leaves the list, and `0x73A19C` stays what it was at the start. So the last
number is not always the last player's:

| What happened | What the title does with the car |
|---|---|
| it crossed the line | phase (+0x134C) 3, result (+0x10D8) 1 |
| its player left, it was eliminated, its time ran out | `sub_0018E050`: phase 3, another result; the number stays by progress |
| its player's copy died, or the network did | nothing: phase 2, the link still "up" (seen for 70 s) |

`bo3_catchup_role` (`catchup.h`) therefore counts the cars ahead and behind
and leaves out those of the last two rows. For the third one the mark
`cu_heard` notes when each player's car was last heard of; 5 s without a word
and it is out, until the next one.

### The mode

That sort runs whatever the mode, so 1st place means nothing in Road Rage
and is all there is in Burning Lap. The front end stores the mode object when
it sets an event up; the event's type picks it, and the number of rivals
stored beside it helps to tell them apart:

| Object | Set at | Rivals | Mode | Known from |
|---|---|---|---|---|
| `0x4D4B40` | `0x5F0FB`, `0x5F514` | 5, or 1 | **Race** | seen in a run |
| `0x4D4BD8` | `0x5F124` | 5 | **World Tour's other five-rival event**, by its shape probably Eliminator | the code only |
| `0x4D4E54` | `0x5F846` | up to 4 | **split-screen Race** | docs/split-screen.md, seen in a run |
| `0x4D4C28` | `0x5F13A`, `0x5F605` | 3 | Road Rage | the code only |
| `0x4D4B8C` | `0x5F150`, `0x5F5D0` | 0 | Burning Lap | the code only |
| `0x4D4C9C` | `0x5F15C`, `0x5F6BE` | 0 | Crash | the code only |
| `0x4D4EA0` | `0x5F918` | | split-screen Road Rage | docs/split-screen.md, seen in a run |
| `0x4D4F14` | `0x5FDFC` | | **online Single Race** | the code: picked by the online mode code, 0 (`src/game/onlinebot.c` has the codes) |
| `0x4D4F78`, `0x4D4FFC`, `0x4D5070`, `0x4D50E4` | `0x5FE3E` on | | online Road Rage, Team Crush, Double Impact, Party Crash (codes 1 to 4) | the same |

The rule is for the four in bold. A list of the modes it works in, not of
those it does not, so an unknown mode plays as shipped.

### Why the button and not something else

- Emptying the bar, or making `sub_0017A5B0` refuse, needs a second change to
  end a boost that is running.
- Writing +0x52 or +0x53 goes behind the title's back.
- With the bit cleared the title does both itself, in its own order, with its
  own minimum time and end of boost.

## The parts

In this repository:

| File | What |
|---|---|
| `config/patches.json` | the seven marks, all named `cu_` |
| `src/game/catchup.c` | the marks' functions; registers the setting and the marks |
| `src/game/catchup.h` | the rules alone: mode, who leads and who is last, `PARAMS`, a new game's rule, the menu row's place |
| `src/game/quickplay.c` | `bo3_quickplay_making`: is the game being made a QUICK PLAY one, or the last race's again |
| `src/game/online.c`, `lobbystatus.c`, `statustext.c` | the lobby's top line |
| `src/game/main.c` | the call of `bo3_catchup_start` |
| `src/game/onlinebot.c` | `TAKEDAWN_ONLINEBOT_CATCHUP=1`: the test navigator's host switches it in the lobby |
| `tests/catchup/`, `tests/lobbystatus/` | the rules' and the line's tests |

and in the toolkit (`../xboxrecomp`), which owns the settings:

| File | What |
|---|---|
| `src/platform/recomp_env.h` | `RECOMP_GAME_CATCHUP_BOOST` |
| `src/overlay/xbox_settings.h`, `.c` | the setting `game.catchup_boost` |
| `src/overlay/overlay_ui.cpp` | the row on the Game page |
| `tests/overlay_settings/` | its default, name and variable |
| `docs/runtime/overlay.md` | its line in the table |

A build needs both, and the code generated from the disc has to be made again
(`regen.sh`; the Dockerfile does it) when a mark is added or moved. A mark
changes nothing in the guest by itself: in the generated code it is one call,
after the instruction at its address.

The log says what happened, on every copy:

    [CATCHUP] this copy makes a game: off
    [CATCHUP] the host turns it on
    [CATCHUP] this copy changes its game: on
    [CATCHUP] online races: on (the game's PARAMS ...,0,0,1,)

## Checked

Linux, Vulkan, headless, on a build with this code (the QUICK PLAY game, the two
races in a row and the frames on one without `cu_heard`, otherwise the same). Online: two copies on one
machine against a lobby server of this repository, driven by the test navigator
(`RECOMP_DEBUG=onlinebot`) to the lobby, then by a pad script that holds the
accelerator and the boost. A script read each player's place, boosting byte
(car + 0x11EE) and bar from the running game about 30 times a second. It kept the
bar of a player in 1st full, so that an empty bar could not be the reason for not
boosting, and left the others alone.

Online Single Race (`0x4D4F14`), 90 s, both players together:

| The host's rule | The guest's own setting | Boosts started in 1st | Boosts started in 2nd | Samples in 2nd with a full bar |
|---|---|---|---|---|
| on, switched on in the lobby | on | 0 | 57 | 3332 of 3462 |
| off | on | 39 | 8 | 92 of 2980 |

- The bar of the last player drops now and then: to 93 % at the least, for 3.9 s
  each time, then it is full again. Most likely a crash, where the title does
  not read the pad.
- The host's setting on, the guest's off: on for both, without touching the menu.
- Both settings on, a QUICK PLAY game: off for both.
- The guest's process killed in the race: after that the host, in 1st and alone,
  boosts again (11 boosts started in 1st).
- Two races to the finish with the AI driving, back in one lobby after each:
  the rule stayed on.
- On the frames: the row in the Options menu, CATCH-UP BOOST IS ON in the top
  line of both copies, and it comes to a lobby with a guest already in it.
- The lobby server sends the ninth number on as it is.

One-player Race (`0x4D4B40`), six cars, the setting alone; the 1st place forced
by a high lap count in the car (+0x1420):

| Setting | Boosts started in 1st | Boosts started in 6th | Samples in 6th with a full bar |
|---|---|---|---|
| on | 0 | 8 | 1092 of 1092 |
| off | 14 | 2 | 25 of 99 |

Not checked: more than two players online, a race over the internet, the
community server, a player who leaves the race from the pause menu, split screen
and World Tour's `0x4D4BD8` with this version, the row in the overlay on a
screen, the Windows build.

## The PAL discs

The mode objects' addresses on the two PAL discs are not known, so
`config/pal` and `config/pal-ensv` have none of the marks, `catchup.c` is empty
there, and the overlay shows no row. A PAL copy in an NTSC-U host's game plays
without the rule. To add them: port the marks with `tools/region/port_config.py`
(docs/pal.md), find the four mode objects at the twins of the addresses in the
table above, and give every address in `catchup.c` and `catchup.h` its three
values (`BO3_VA`, `src/game/region.h`).
