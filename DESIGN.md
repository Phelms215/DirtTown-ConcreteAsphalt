# Concrete & Asphalt: how it is built

A mod of its own. It needs Hand Tools (floats, screed and boards are carried through its SDK). Economy and Planner are used when they are there, through their SDKs. Nothing of `core/` is linked in; code is taken over from `core/concrete` where it is good. Native C++ only, no scripts, nothing that needs "extended luau". The style, layout and tests are those of `hand-tools/`: `src/game` (access to the game), `src/mix` (pure logic, tested without the game), `src/*.cpp` (what joins them), `sdk/`, `docs/`, `tools/` (Python that makes models and items), `mod/`, `test/`.

## Tried in the game already
- A board with its braces is ONE loose piece with a wedge as its cross-section (`game::AddBar`): it stands by itself, does not move when a player walks over it or stands on it, can be lifted, and is saved by the game. 0.15 to 0.60 m high, 0.6 to 2.4 m long.
- `shared/game/machine.h` reads joints, bodies and levers of a truck and drives its rams without its script, also with nobody in it. Spawned machines are called `delivered_<item>`.

## Never
Boards, tools, rebar and bags are never vehicles. No menus of "press here, then go there": things are carried, stood up, poured, smoothed.

## Boards: a form of any size and shape
- Sizes: plank 15 cm high, 0.5 / 1 / 2 / 3 m long; wide plank 30 cm high, 1 / 2 / 3 m; plywood 60 cm high, 1 / 2 m. Bought as piles. All lengths are whole ground cells (0.25 m).
- In the arms a board is a flat loose piece. A see-through picture shows where it will stand: on the lines between ground cells, square to them, its end meeting the end of a board near it, its top level with that one. E stands it there. The braces are on the side of the player. R tapped is a quarter turn, R held turns it slowly to any angle; from then on it keeps that direction. A board askew cuts the cells it goes through: a cell belongs to the side its middle is on, and the slab's edge is drawn and laid straight along the board.
- With empty hands at a standing board, E takes it down again: a flat board in the arms. Not while wet concrete leans on it.
- Refused, with the reason: ground under the board out of level by more than half of its height; something in the way (say what).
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

- Pump truck: `mix::Pump` decides what the levers may do (no arm before the legs stand, nothing into the truck, the cab or the ground) and folds it up. `trucks.cpp` drives the rams with that. The hose is not a body: the mod draws it, and its end is where the concrete comes out. Its hopper is filled by a mixer truck whose chute hangs over it, by itself, because nobody can sit in both.

## Parts of a bridge
- What there is, is data (`tools/bridge.py` writes `[[part]]` and `[[part_seat]]` into `figures.toml`; other mods say `AddPart`). A part goes onto a type of seat and has seats of its own. Beams and barriers have two feet and lie on two seats. A panel of deck goes onto no seat but onto a span, which is worked out from the beams (`mix/bridge.h`).
- They are machine items without wheels, so a crane lifts them with the game's own chain, and they do not count toward the 20 machines. One that stands is held (`game::Hold`), not joined. What stands is in our own save, and is put up again after loading.
- A pier is two of the old caps 4 m apart, so old saves and the cap's seats stay as they are. An end is two abutments 4 m apart. No part is heavier than 8 t.
- One drives on the parts' own boxes: a wheel of the game rolls on any body, and one that is held does not give way. The box of a deck panel is as high as the road will be from the first moment, and its concrete is only drawn, so nothing changes under a wheel when it sets. That concrete is in `Part::m3`, not in the ground: a cell of ground has one height, and here that is the river's.
- All parts of one line are worked out from the first footing: the others go exactly 4, 10 or 15 m from it. `test/bridge.cpp` rolls a wheel over the real boxes, on slopes and at angles.
- The slab behind an abutment is there because ground next to a wall is never quite level and may slump. It lies on the abutment and on the ground 3 m behind, and takes away the ground that is in its way.
- No asphalt on the deck: hot mix and asphalt are ground here. The paver stops when its screed is over a bridge.

## Asphalt
- Our own paver (`conc_paver`, the old id), our own grinder (`conc_grinder`), our own look. Nothing of any other paving mod is in here.
- The game's asphalt does not flow, and we do not change that. Hot mix is to the game loose gravel, so beds, blades and buckets move it by themselves. `mix::Hot` knows which gravel is hot, cell by cell, and `asphalt.cpp` which bed has how much of it. It becomes ground of the game's own asphalt when a roller has been over it twice (15 % thinner) or when it went cold (6 % thinner, and it looks rough).
- No mix appears or vanishes. What leaves a bed goes into a hopper that is near enough, or is looked for on the ground round the truck (`Hot::Drop`, `Hot::Watch`). That a truck tips is seen by its bed getting emptier: the game does not tell us how high the bed is.
- The materials of a map are not edited in its file (`[[site_edit]]`). A save is tied to the map's file by a number we cannot work out, so it is not known whether saves would survive that. The color of old asphalt is changed in memory only (`game::Tint`). New asphalt is a thin surface that we draw over it: black, dark, gray, gone.
- Another mod that changes the game's asphalt would fight with this. We look for it by name in the mods folder, say so, and leave the color alone.
- Grindings: 1.2 m3 from 1 m3 of road, loose gravel in the bed. At the plant up to 30 % of new mix is made of them, and mix with that much in it costs a quarter less (`asphalt::Charged`).
- Roads count by what lies on the ground, so it does not matter who laid it.

## Lines
- Paint is no ground and no body. A line is one way over the map (`mix::paint::Stroke`), however long it is: one row in the save with only its corners. What is drawn is worked out from that and from the road's height, in pieces of 48 m, and only within 220 m of the player.
- Each line remembers how high the road was every half meter when it was painted (not in the save: taken anew after loading). Where the top of the asphalt or concrete is another by more than 15 mm, or gone, the line is cut. Dirt on the road is not the road, so it only covers paint. A few hundred places are looked at in each tick, all of them right before the game's own save.
- Nothing knows what a lane is. The striper follows a way at a distance (`paint::Find`): of the plan, of a road of the plan, or a line that is there.
- It is drawn 14 mm over the ground, and a little more far off: new asphalt is drawn 8 mm over it.
- The mod writes rows it does not know in a save file back as they are, from this version on.

## Jersey barriers
- One that stands is a loose piece (`game::AddBar`, a trapezoid), because a row has hundreds and the game saves and sleeps them by itself, and machines are few and dear. A chain of the game goes only to a machine's eye. So on a hook it is the item `conc_jersey`: `jersey.cpp` changes one into the other in the same place, and back once it has lain free for a second.
- The clamp holds with two of the game's own chains, 0.5 m long, from its beam to two eyes inside the concrete. They are saved by the game. The pads are only drawn.
- Near a row it is pushed gently while it hangs (`game::Push`), never moved. Exactly into line it goes when it becomes a loose piece again.

## Several people, one site
All state belongs to a place, a board, a truck: never "the" truck. Any truck with concrete can fill any form.

## For other mods: `sdk/concrete.h`
`Wet(site, x, z)`: is it wet here, how deep, how old. `Stand(site, x, z, radius)`: a pole stands here; the concrete closes round it, and `Holds(...)` says when it holds. `Slabs(...)`: what has been built (cells, m2, thickness, finish, reinforced). `Pour(...)`: concrete from another mod's machine. Poles themselves are the Power mod's. `Painted(strip)` and `Barriers(strip)`: how much of a road has its lines and its barriers. Scenarios gets the same two numbers as `concrete.paint` and `concrete.barriers`.
