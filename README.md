# Frogger Neo

A Frogger homebrew for the Neo Geo Pocket Colour, by **Studio So Not Kansai**.

Built with the ameliandev NGPC framework and cc900/tulink toolchain.

There are three different ROMS to choose from, sorry I couldn't make a decision. Portrait arcade version. The fill the screen regular version. Plus the Coleco VFD Atomic Table Top version (yes I am stupid).

---
| ![Title screen](screenshots/title.png) |  ![frogger-neo](screenshots/frogger-neo.png)|
| ![frogger-arcade](screenshots/frogger-arcade.png) |  ![frogger-vfd](screenshots/frogger-vfd.png)|

---

## How to Play

Guide your frog from the bottom of the screen to one of the five lily pad homes at the top.

**Controls**

| Button | Action |
|--------|--------|
| D-pad  | Move frog (one tile per press) |
| A      | Start game / confirm |
| B      | Return to title screen |

**Scoring**

| Action | Points |
|--------|--------|
| Move forward one row | 10 |
| Reach a lily pad home | 50 |
| Fill all 5 homes | 200 bonus |
| Collect a fly | 200 bonus |

---

## The Screen

```
[ Home lily pads × 5                    ]   ← Row 0
[ Grass                                  ]
[ River — 6 lanes                        ]   ← Logs and turtles move here
[ Median grass                           ]
[ Road — 4 active lanes                  ]   ← Vehicles move here
[ Grass / frog start                     ]   ← Row 15
[ Score · Pond · Timer · Lives           ]   ← HUD
```

---

## River

Ride logs and turtles to cross safely — touching the water is instant death.

- **Logs** move continuously. In early ponds they are wide; later ponds use shorter logs requiring more precise jumps.
- **Turtles** animate between two frames. From Pond 3 onward they periodically **submerge** — if you are riding one when it dives, you drown. The dive interval gets shorter on higher ponds.
- All objects wrap seamlessly from one edge of the screen to the other.

---

## Road

Avoid the vehicles. Every active lane has traffic.

| Vehicle | Appearance |
|---------|------------|
| Racing car | White with blue and red stripes |
| Truck | Brown cab (with a sports car on the flatbed — it's a feature) |

---

## Fly Bonus

Occasionally a fly appears on one of the empty lily pad homes. Land on that home to collect it for **+200 points**. The fly spawns more frequently on higher ponds.

---

## Pond Progression

The game has 10 ponds. Completing Pond 10 wraps back to Pond 1 with your score intact.

| Pond | Speed | Log width | Turtle dive |
|------|-------|-----------|-------------|
| 1    | 1     | Wide      | Never       |
| 2    | 1     | Wide      | Never       |
| 3    | 1     | Medium    | Slow        |
| 4    | 2     | Medium    | Slow        |
| 5    | 2     | Medium    | Medium      |
| 6    | 2     | Narrow    | Medium      |
| 7    | 3     | Narrow    | Fast        |
| 8–10 | 3–4   | Narrow    | Very fast   |

---

## HUD

```
00190 P03 [======]  🐸🐸🐸
^score ^pond ^timer  ^lives
```

- **Score** — 5-digit running total
- **Pond** — current pond number (P01–P10)
- **Timer** — counts down each pond; running out costs a life
- **Lives** — shown as frog sprites; you start with 3

---

## Secret

There is a Konami code. You know what to do.

---

## Known Limitations

- Hi-score is session-only (resets on power off). Flash save is stubbed pending BIOS vector confirmation.
- Sound effects are present but may need tuning by ear — parameters are based on known-working values from another NGPC project.

---

## Building

Requires the ameliandev NGPC devkit and cc900/tulink toolchain under Wine on Linux (or natively on Windows). The `library.inc` Z80 sound driver binary must be present in `common/`.

```bash
make clean && make && make run
```

Output: `bin/frogger.ngp`

---

## Credits

Sprites ripped from the original Frogger arcade by Konami Digital Entertainment.  
Original arcade rip by GaryCXJk, re-ripped by 125scratch.  
This is a fan project — not for commercial distribution.

Developed by **Studio So Not Kansai**.
