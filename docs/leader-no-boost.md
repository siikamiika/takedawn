# No boost for the leader (`game.leader_no_boost`)

A handicap for races: a player in 1st place cannot boost until someone passes
them. Overlay Game page, "No boost for the leader"; `settings.toml` `[game]
leader_no_boost`; `RECOMP_GAME_LEADER_NO_BOOST=1`. Off by default; a change
is live.

- Players only. Rivals boost as they always did, in 1st place too.
- 1st place overall. In split screen, with a rival in the lead, both players
  can boost.
- Races only: one-player Race (its one-rival form too), World Tour's other
  event with five rivals, split-screen Race, online Single Race. Not Road
  Rage, Burning Lap or Crash.
- Online each copy holds back its own player only: everyone who plays has to
  switch it on, and nothing tells the others who has.
- A boost that is running when the player takes the lead ends as if the
  button was let go. The boost bar still fills and keeps what it has.
- The title sorts the places twice a second, so the change can come up to
  half a second after a pass.
- North American disc only (below).

## How it works

`sub_00117F90` turns a player's pad into the controls byte of the car's
physics (+0x13FC); bit 4 is the boost. At `0x1180E9` every way of setting the
bit has joined. A mark there calls `src/game/leadboost.c`, which clears the
bit for the leader, and the title does what it does without the button.

| Address (NTSC-U) | What |
|---|---|
| car + 0x10D0 | int16, the place, 1 = first |
| car + 0x119C | the boost object (below) |
| physics + 0x13FC | the controls byte; bit 4 the boost |
| physics + 0x1580 | the player car |
| `0x73A19C`, `0x73A1A8` | the number of cars racing, and their pointers |
| `[0x4D5370]` + 0x1B8 | the stage's mode object |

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
that writes it is `0x18E8EA` in `sub_0018E890`: it sorts all the cars by
progress and numbers them from 1, whenever its counter (`0x735550` + 0x18,
0 to 29, docs/rival-marker.md) is 0. So it is live, twice a second.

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

The setting is for the four in bold. A list of the modes it works in, not
of those it does not, so an unknown mode plays as shipped.

## How it is made

Why the button and not something else:

- Emptying the bar, or making `sub_0017A5B0` refuse, needs a second change to
  end a boost that is running.
- Writing +0x52 or +0x53 goes behind the title's back.
- With the bit cleared the title does both itself, in its own order, with its
  own minimum time and end of boost.

The parts, in this repository:

| File | What |
|---|---|
| `config/patches.json` | the mark `lb_controls` at `0x1180E9` |
| `src/game/leadboost.c` | the mark's function; registers the setting and the mark |
| `src/game/leadboost.h` | the rule alone: mode, place, number of cars |
| `src/game/main.c` | the call of `bo3_leadboost_start` |
| `tests/leadboost/` | the rule's test |

and in the toolkit (`../xboxrecomp`), which owns the settings:

| File | What |
|---|---|
| `src/platform/recomp_env.h` | `RECOMP_GAME_LEADER_NO_BOOST` |
| `src/overlay/xbox_settings.h`, `.c` | the setting `game.leader_no_boost` |
| `src/overlay/overlay_ui.cpp` | the row on the Game page |
| `tests/overlay_settings/` | its default, name and variable |
| `docs/runtime/overlay.md` | its line in the table |

A build needs both. A mark changes nothing in the guest by itself: in the
generated code it is one call, after the instruction at its address:

    loc_001180E9: ;
        PUSH32(esp, 0);
        RECOMP_PATCH_MARK("lb_controls"); /* patch 0x001180E9, mark */

The function leaves at once unless bit 4 is set and the setting is on. It
leaves a boost alone whose release the title ignores (+0x11F1): without the
bit but with no way to stop, such a boost would be half on.

## Checked

Linux, Vulkan, headless, driven by a pad script that holds the accelerator and the
boost. A script beside it read each car's place and boosting byte from the
running game's memory (`g_xbox_mem_offset` + the address) and kept the bars
full, so an empty bar could not be the reason for a car that does not boost.

As driven, nothing forced but the bars, split-screen Race (`0x4D4E54`), 6 cars:

| Setting | Samples in 1st, boosting | Samples in 1st, not boosting | Boosts started in other places |
|---|---|---|---|
| on | 0 | 199 | 47 |
| off | 149 | 66 | 49 |

With it off a boost went on for up to 4.5 s after the player took the lead.
With it on the running boost ended as the place became 1, and the next one
started when the place was lost.

Online Single Race (`0x4D4F14`), two copies on one machine over the LAN lobby
(`RECOMP_DEBUG=onlinebot`), both with the same setting, the bars kept full,
the places as driven:

| Setting | Copy | In 1st, boosting | In 1st, not | Behind, boosting | Behind, not |
|---|---|---|---|---|---|
| on | host | 0 | 97 | 6113 | 329 |
| on | guest | 0 | 6418 | 110 | 11 |
| off | host | 67 | 5 | 6150 | 331 |
| off | guest | 4437 | 2019 | 85 | 12 |

With the place written as 1 all the time, setting on:

| Mode | Result |
|---|---|
| split-screen Road Rage (`0x4D4EA0`) | boosts as usual (28 started): the mode is left alone |
| one-player Race (`0x4D4B40`) | 94 short boosts, none over 0.50 s, about one a second |
| one-player Race, the sort's counter held as well | no boost at all; the same run with the setting off: 10 started |

The short boosts were the test's own doing: each time the title sorts, the
car has its real place, 6th, until the script writes again; a step in between
starts a boost, and the title's minimum time keeps it up. With the counter
held the title does not sort, and there are none.

Not checked: World Tour's `0x4D4BD8`, the one-rival race, an online race over
the internet or with more than two players, the row in the overlay on a
screen.

## The PAL discs

The mode objects' addresses on the two PAL discs are not known, so
`config/pal` and `config/pal-ensv` have no such mark, `leadboost.c` is empty
there, and the overlay shows no row. To add them: port the mark with
`tools/region/port_config.py` (docs/pal.md), find the four mode objects at
the twins of the addresses in the table above, and give every address in
`leadboost.c` and `leadboost.h` its three values (`BO3_VA`, `src/game/region.h`).
