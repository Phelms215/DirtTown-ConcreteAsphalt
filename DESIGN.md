# Concrete & Asphalt: how it is built

A mod of its own. It needs Hand Tools (floats, screed and boards are carried through its SDK). Economy and Planner are used when they are there, through their SDKs. Nothing of `core/` is linked in; code is taken over from `core/concrete` where it is good. Native C++ only, no scripts, nothing that needs "extended luau". The style, layout and tests are those of `hand-tools/`: `src/game` (access to the game), `src/mix` (pure logic, tested without the game), `src/*.cpp` (what joins them), `sdk/`, `docs/`, `tools/` (Python that makes models and items), `mod/`, `test/`.

## Tried in the game already
- A board with its braces is ONE loose piece with a wedge as its cross-section (`game::AddBar`): it stands by itself, does not move when a player walks over it or stands on it, can be lifted, and is saved by the game. 0.15 to 0.60 m high, 0.6 to 2.4 m long.
- `shared/game/machine.h` reads joints, bodies and levers of a truck and drives its rams without its script, also with nobody in it. Spawned machines are called `delivered_<item>`.

## Never
Boards, tools, rebar and bags are never vehicles. No menus of "press here, then go there": things are carried, stood up, poured, smoothed.

## Boards: a form of any size and shape
- Sizes: plank 15 cm high, 0.5 / 1 / 2 / 3 m long; wide plank 30 cm high, 1 / 2 / 3 m; plywood 60 cm high, 1 / 2 m. Bought as piles. All lengths are whole ground cells (0.25 m).
- In the arms a board is a flat loose piece. A see-through picture shows where it will stand: on the lines between ground cells, square to them, its end meeting the end of a board near it, its top level with that one. E stands it there, R turns it. The braces are on the side of the player; R goes round all four ways.
- With empty hands at a standing board, E takes it down again: a flat board in the arms. Not while wet concrete leans on it.
- Refused, with the reason: ground under the board out of level by more than a third of its height; something in the way (say what).
- Forms are not objects. `mix::Region` floods from the point where concrete lands, over ground cells, and may not cross a line where a board stands, nor climb ground higher than the lowest board's top. Closed: it is a form of whatever shape. Not closed within 60 m: it is open ground.

## Concrete that is wet
- Wet concrete is NOT ground. It is kept by us, cell by cell (volume, age, finish), drawn as a surface, and becomes the game's hard concrete only when it has set. So it is soft until then: boots and wheels go into it.
- In a form it runs level. On open ground it slumps into a heap, about 1 in 8, and also hardens there.
- Too thin a layer (under 5 cm on average, or under 90 % of the form's height for a slab that is to count) is never a finished pad. The same pad poured twice counts once.
- Ages: workable, then stiff (from 50 % of the setting time), then set. Setting time is a setting, 10 minutes, the same words as in Hand Tools.
- Finish: fresh concrete is rough. The screed (long straight board, dragged across) takes it level with the boards' tops and moves the surplus; the float smooths cells within its reach while held and moved. Rough cells set 0 to 12 mm uneven, floated ones dead level. Floating only does something between 10 % and 80 % of the setting time.
- Rebar: bars carried in and laid in the form before the pour, on a grid. They are kept data and drawn, not solid. A slab knows how much of it is reinforced. Bars stick out of nothing: refused outside a form.
- Wet and rough cells, bars, ages: saved beside the player's save in the way of Hand Tools' `Store` (two states: now, and at the game's own save).

## Where it comes from
- Mixer truck (7 m3) and batch plant: from `core`, through the machine link. Pours into forms, wheelbarrows (Hand Tools `Spill`), and on the ground.
- Towed mixer (350 L): the old model on the game's new hitch (`[tow_eye]`, as `infra_wire_trailer`). Cement bags are loose pieces; gravel goes in with the shovel; the drum turns; it is tipped by hand (a ram with `pump = "hand"`).
- Asphalt: the paver we have stays as a stand-in, through the machine link, until the user finds one made by somebody else. No more work goes into it. Roads count by what lies on the ground, so it does not matter who laid it.

## Several people, one site
All state belongs to a place, a board, a truck: never "the" truck. Any truck with concrete can fill any form.

## For other mods: `sdk/concrete.h`
`Wet(site, x, z)`: is it wet here, how deep, how old. `Stand(site, x, z, radius)`: a pole stands here; the concrete closes round it, and `Holds(...)` says when it holds. `Slabs(...)`: what has been built (cells, m2, thickness, finish, reinforced). `Pour(...)`: concrete from another mod's machine. Poles themselves are the Power mod's.
