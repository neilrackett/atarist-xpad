<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- SPDX-FileCopyrightText: 2026 Neil Rackett -->

# The example games

[← Back to the README](../README.md)

Seven games that read nothing but Xpad, so they play the same on any
provider. Every one is in `GAMES.ZIP` on the
[latest release](https://github.com/neilrackett/atarist-xpad/releases/tag/latest).
They run in low resolution, so they need a colour monitor, and without
a provider they say how to install one and exit.

Xpong has [a page of its own](xpong.md). The other six were example
games of MD/SideBlaster (formerly MD/Sidepad), which hooked the IKBD's
joystick and mouse vectors. Here, the joystick became the left stick
and the mouse the right, and games that had one player gained a second
pad where it made sense.

In every game, select goes back, from a game to the title and from the
title to the desktop, and so does Escape on the keyboard. South or
start starts a game. A one button joystick, through `XPADJOY`, plays
them all.

## Xpad Invaders (`INVADERS.TOS`)

Space Invaders for one player, or two side by side.

| Control                    | Does                                                  |
| -------------------------- | ----------------------------------------------------- |
| left stick, d-pad          | move your cannon, as far as the stick is pushed       |
| south, east, right shoulder or trigger | fire; hold it to fire whenever your last shot has gone |

A second player joins at any time by pressing fire on another pad, and
gets a yellow cannon. The two share the lives and the score.

Rumble: a tap when your shot hits, a thump when your cannon is hit, and
a long one when the invasion lands.

## Xroids (`XROIDS.TOS`)

Asteroids, twin stick, for one player.

| Control                    | Does                                                  |
| -------------------------- | ----------------------------------------------------- |
| left stick, d-pad          | left and right turn, as fast as the stick is pushed; up thrusts |
| right trigger              | thrust, as hard as it is pulled                       |
| right stick                | aim: the ship turns to face it, and fires when it does |
| south, east, right shoulder | fire; hold it to keep firing                         |

Rumble: the heavy motor while you thrust, as hard as you thrust, a tap
when a rock breaks, and a thump when you lose the ship.

## Breakpad (`BREAKPAD.TOS`)

Breakout, for one player.

| Control                    | Does                                                  |
| -------------------------- | ----------------------------------------------------- |
| left stick, d-pad          | move the paddle, as fast as the stick is pushed       |
| right stick                | put the paddle where the stick points, like a paddle controller |
| south, east, shoulders     | launch the ball; it also goes by itself               |

Whichever stick moved last is in charge, so a resting right stick
never holds the paddle in the middle while the left one is used. The
right stick springs back, though, so letting go of it while it is in
charge brings the paddle back to the middle.

Rumble: a tap for each brick and when the ball hits the paddle, a thump
when the ball is lost, and a long one at the end of the game.

## Landing Pad (`LANDPAD.TOS`)

A lunar lander, for one player. Touch down gently, upright and slowly,
on a green pad to refuel and fly on.

| Control                    | Does                                                  |
| -------------------------- | ----------------------------------------------------- |
| left stick, d-pad          | rotate, as fast as the stick is pushed                |
| right trigger              | thrust, as hard as it is pulled, burning fuel to match |
| up, south                  | thrust; up on the stick as far as it is pushed        |

Rumble: the engine on the heavy motor, as hard as it burns, a tap on a
good landing, and a thump on a crash.

## Launchpad (`LAUNCHPD.TOS`)

Missile Command, for one player, or two together. Launch interceptors
at the incoming missiles before they reach your cities.

| Control                    | Does                                                  |
| -------------------------- | ----------------------------------------------------- |
| left stick, d-pad          | move your crosshair steadily, as far as it is pushed  |
| right stick                | sweep your crosshair quickly, as the mouse once did   |
| south, east, right shoulder or trigger | launch an interceptor at your crosshair |

A second player joins at any time by pressing fire on another pad, and
gets a green crosshair. The two defend the same cities from the same
launch pad, and share its ammo and the score.

Rumble: a tap when you launch, a thump for everyone when a city is
destroyed, and a long one when the last one goes.

## Xwinder (`XWINDER.TOS`)

Snake for one player, or two against each other.

| Control                    | Does                                                  |
| -------------------------- | ----------------------------------------------------- |
| left stick, d-pad          | steer; a stick turns the way it is pushed furthest    |
| south, start               | ready, join, and start a round                        |

On the title, the first pad to press south or start is player 1, and a
second pad pressing south joins as player 2. With two, the first snake
to crash loses the round, two crashing at once is a draw, and the wins
are counted until you go back to the title.

Rumble: a tap when you eat an apple, a thump when your snake crashes,
and a long buzz for the winner of a round.

## Known limitations

- A player whose pad goes away keeps their cannon, crosshair or snake
  until the game ends. In Landing Pad, start or south on another pad
  takes over.
- A pad without analogue sticks has only what its d-pad gives: no right
  stick aiming in Xroids, positioning in Breakpad or fast sweep in
  Launchpad.

## Writing your own

The six share [`examples/common`](../examples/common): `xinput.h` turns
pads into presses, sticks with a deadzone and a d-pad fallback, and
triggers with a digital fallback, and is host tested by
`test/xinput.c`. `xgame.h` finds the provider, reads every pad once a
frame and sends rumble through Xpong's `rumble.h`, which stops every
motor it starts. Each game is one C file.
