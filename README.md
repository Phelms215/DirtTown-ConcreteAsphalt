# Concrete & Asphalt for Dirt Town

Stand up form boards in any shape you like, pour concrete into them, level it, smooth it, and wait for it to set. With a mixer truck, a towed
mixer for the small jobs, a pump truck for where the chute does not reach, a batch plant, whole bridges for two lanes, and hot asphalt for the roads: haul it in any dump truck, lay it with the paver, roll it, and take it off again with the
grinder. Then paint the lines on it, and set jersey barriers between the old road and the new one. Other mods can use the concrete too: see [the SDK](docs/sdk.md).

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Install [Hand Tools](https://github.com/Phelms215/DirtTown-HandTools) 0.2.1 or newer. This mod needs it.
3. Put `ConcreteAsphalt-0.3.0.zip` in the game's `mods` folder as it is, or unpack it there.
4. Start the game. Everything is at the station.

For single player: in multiplayer it does nothing.

Made for Dirt Town 0.2.0 (`8bc760ee0dcf`) and its staging5 version (`d92831bb5c11`). On another version it stays off and says so in `mods/modloader.log`, until it is updated.

## Using it
The keys are those of Hand Tools: `E` works, `R` smooths or turns. The card at the bottom says what they do.

**1. Boards.** Spawn a pile at the station. It comes apart where it comes to rest. Pick a board up the way you pick up a rock. A frame shows where it will
stand: green when it can, red when something is wrong. Tap `R` for a quarter turn, or hold it to turn the board slowly to any angle. `E` stands it there. Once you turned it, it keeps that direction and no longer turns with you. Its ends meet the boards next to it, at any angle. The braces are on
your side, the concrete goes on the other. Look at a standing board with empty hands: the card says whether the form is closed and how much
it takes, and `E` takes the board down again.

**2. Rebar**, if you want it. Carry a bar over the form, `R` turns it like a board, `E` lays it. It has to be in before the concrete.

**3. Pour.** The lowest board is the brim, and the concrete runs level in the form by itself. On open ground it makes a heap.

| | |
|---|---|
| **Mixer truck** | 7 m3. `R` fills it within 16 m of a batch plant, `J` and `L` swing the chute, `E` pours. It stops when the form is full. Any number of trucks can pour into one form |
| **Towed mixer** | 0.35 m3. Throw gravel at its mouth with the shovel, and carry bags of cement to it: four bags for a full drum. The bags come on a pallet that stays whole, so a truck or a crane can move it: `E` with empty hands takes one off, `E` with a bag puts it back. After 40 seconds it is mixed. Stand at its mouth with empty hands and hold `E` to tip it |
| **Pump truck** | Reaches 7 to 18 m from its boom's turntable. See below |
| **Wheelbarrow** | Fill it under a chute or the towed mixer, and tip it at the edge of the form |

**4. Level.** Lay the screed across the form. Hold `E` and walk backwards, so it goes over your own steps. It takes off what is too high.

**5. Smooth.** A minute after pouring the concrete is firm enough for the float. Hold `R` and move it over the concrete. After eight minutes it is too hard. Boots and wheels leave
marks in wet concrete.

**6. Wait** ten minutes. The boards stay until the concrete is hard. A slab counts when it is at least 5 cm thick and its form was filled.

### The pump truck
**1.** Park it where it is flat and put the legs down with `Delete`. Nothing moves before it stands on all four.

**2.** Unfold the boom: `I` and `K` move the first arm, the up and down arrows the second, the right and left arrows the third, `J` and `L` turn it. It stops by itself
before it hits the truck or the ground. `P` folds it up again. `Insert` takes the legs up, once it is folded.

**3.** Back a mixer truck up to the hopper at its tail, the chute over the hopper. While the pump runs, the mixer truck feeds it by itself.

**4.** `E` pumps. Or get out, take the remote control from the left rear corner of the truck, and work all of it from where you see the hose: the same keys, up to 45 m away.
Hang it back on the truck when you are done.

Wash the hopper out with `R` in the cab before what is left in it gets hard.

### Bridges
A two-lane bridge goes up part by part with a crane. Hook a part by the eye on its top and bring it over its place: it goes on by itself,
stands, and the chain comes off. When it does not go on, a line tells you what is missing. Long parts have three eyes: take the middle one, or the two outer
ones with two chains.

| | goes on |
|---|---|
| **Footing**, 1.6 x 1.6 m, 2.8 t | level ground |
| **Column**, 2.5 m, 2.4 t, or 1 m, 1 t | a footing, a hard slab, or another column |
| **Column form**, 2.5 m, 0.4 t | where a column goes. Hang the pump's hose over it and fill it: 1.6 m3. When the concrete is hard, stand at its foot and press `E`: the form comes off and a column stands there |
| **Cap**, 3.6 m, 3.9 t | a column |
| **Abutment**, 4 m, 7 t | a footing at the bank |
| **Beam**, 10 m, 5.2 t, or 15 m, 7.8 t | two caps, or a cap and an abutment |
| **Deck panel**, 8.6 x 2.5 m, 6.8 t | four beams |
| **Barrier**, 5 m, 2.2 t | the edge of the deck, across two panels |
| **Approach slab**, 4 x 3 m, 5.7 t | the back of an abutment and the ground behind it |

From bank to bank:

1. **Footings.** Two side by side, 4 m from middle to middle, at each bank and under each pier. From pier to pier it is 10 or 15 m, as long as the beams. Set one
   down within half a meter of where it belongs and it goes right there. The two of a pair have to be level.
   At a bank the underside of the footing is 2.25 m under the road. Under a pier with one long column it is 4.77 m, with two 7.27 m, with a short one 1 m more.
2. **Abutments** on the footings at the banks. **Columns and caps** on the others. Fill up behind the abutments and press the ground down.
3. **Beams.** Four to a span: one on the outer seat on each side, and two between. There may be 5 % of slope from one end to the other.
4. **Deck panels**, side by side: four on 10 m, six on 15 m.
5. **Concrete** on top, 1.4 m3 for each panel, from the pump's hose or straight down a mixer truck's chute. It runs on to the next panel by itself. You can
   drive on the panels before that, too: the road does not get any higher.
6. **Barriers** along both edges, from the end of a span on. Before the concrete or after it.
7. **Approach slabs**, two at each end, when the road behind is done: they bed themselves in, level with the bridge and with the road.

Between the barriers there are 7.8 m: two lanes of 3.6 m and a little beside them. The deck is a concrete road. The paver lays no asphalt on it, so let the
asphalt end where the slab begins. A bridge for four lanes is two of these, side by side.

To take a part away, hook it and pull. It comes off when nothing stands on it. A deck panel with concrete on it stays.

With [Planner](https://github.com/Phelms215/DirtTown-Planner) there is a **Bridge, 2 lanes** under "Concrete & Asphalt". Lay it from bank to bank. Say how many
spans it has, how long the first and the last are, and how long those between. Where the road is still to be filled up to the bridge, say how much. It shows
the bridge, how many columns each pier takes, how much to dig or fill for each footing, and the list of parts with their price. A footing set down within a
meter of its place in the plan goes right there.

### Asphalt

**1. Load.** Stop any dump truck within 16 m of a batch plant and press `G`. It fills until the bed is full, or until you press `G` again. The asphalt
stays hot for 20 minutes.

**2. Lay.** Back the truck up to the hopper of the paver and raise the bed. The hopper takes 12 m3; what does not fit stays
in the bed and runs in while it paves, as long as the bed is up and at the hopper. In the paver `E` lays, and it only lays while you
drive. Its top speed is the speed it lays at, so hold the key down. Without a truck, `R` fills the hopper at the plant.

| Paver | |
|---|---|
| `L` / `J` | wider, narrower: 2.5 to 5 m |
| `K` / `I` | thicker, thinner: 4 to 15 cm once it is rolled |

You can also tip it on the ground and spread it with a blade or a bucket.

**3. Roll** it twice with the game's roller while it is hot. Then it is the game's own asphalt. What goes cold before that gets hard too, but rough. New
asphalt is black and turns gray in half an hour.

**4. Grind** an old road off. Drive a dump truck under the end of the belt, with the grinder behind it. In the grinder `E` starts and stops, `K` and `I` set
how deep (2 to 20 cm), `J` and `L` swing the belt. When the truck is full it stops. Without a truck the grindings fall on the ground.

Take grindings, and asphalt that went cold in the bed, back to the plant and press `G`. With Economy they make your next asphalt cheaper.

With Planner, a planned road is built once the ground there is covered, whoever covered it. Asphalt counts when it is rolled or hard.

### Lines on the road
The **line striper** is a thing you push, not a vehicle. Pick it up the way you pick up a board, and it stands on its wheels in front of you. It paints on asphalt, on
hard concrete and on the deck of a bridge.

Tap `R` for the next line, hold `E` and walk. A line goes on where it ended when you start near its end.

| | |
|---|---|
| **Yellow, double** / **broken** / **solid and broken** | the middle of a two-way road. The solid line of the last one is on your right |
| **White edge line** | 15 cm wide, the others 10 |
| **White lane line, broken** | 3 m of line, 9 m of gap. So is the yellow one |
| **Stop bar** | 45 cm wide. Walk across the lane |
| **Arrows**: straight on, left, right, straight on and left or right | stand before the place and hold `E` until it is done. A frame shows where it goes |
| **Take paint off** | hold `E` and walk along an old line, or over an arrow |

**Straight lines.** The striper follows what is there: first a line of your plan, then a planned road or a line you painted, at the distance you begin with. Near 3.60 m or the edge of a
planned road it takes exactly that. The card says what it follows. Hold `R` to push it freely, and again to follow.

A new striper has 20 liters of each color. More comes on pallets of six pails: stand next to the striper with a pail and press `E`. A pail makes 330 m of edge line, 250 m of double yellow, or 2 km of a broken line.

Paint is gone where the road is milled, dug up or paved over. Dirt on the road does not take it off.

With Planner there are six lines under "Concrete & Asphalt". Click along a planned road and the line keeps its distance from the middle, round bends too. The hologram goes away
once the line is painted, and comes back when the paint is gone. Arrows cannot be planned.

### Jersey barriers
3 m long, 81 cm high, 1.8 t. The shop has them one by one and as a bundle of four. Set the bundle down where you need it, and `E` cuts the straps. Each barrier then stands by itself.

**With the barrier clamp.** Hook the clamp by the eye on its top to a crane or an excavator. Lower it over a barrier, a leg on each side, and press `G` in the seat: it grips. Set the barrier down and press `G`
again. It does not open while the barrier is in the air. On foot `E` does the same.

**With a chain.** Press `E` at a barrier that stands: it gets three eyes on its top. Hook the one in the middle, or the two outer ones with two chains.

**In a row.** Bring a barrier near the end of a row. A frame shows where it goes, and it turns and moves into line by itself while it hangs. Set it down, take the clamp or the chain off, and it stands end to end with
the last one. Two of them can turn up to 10 degrees to each other, enough for any bend of a road.

They stand on the deck of a bridge too. The bridge barrier of 5 m is another thing and stays as it is.

Do not use this together with **Paving: native asphalt edition**. Both change the game's asphalt. When both are in, a message says so.

## Settings
In `mod_configs\concrete.ini` in the game's folder. The game picks up a change within a second.

| | | |
|---|---|---|
| `minutes until concrete sets` | `10` | |
| `minutes in the truck` | `20` | how long concrete stays good in a drum, and asphalt in a bed, in the paver and on the ground |
| `load at the plant` | `G` | in a dump truck at a batch plant |
| `barrier clamp` | `G` | in the seat of the machine that has the clamp on its hook |
| `rollers` | `compactor, roller` | machines that roll asphalt: any whose name has one of these words in it |
| `minutes until new asphalt is gray` | `30` | |
| `pump legs down` and the other keys of the remote control | as in the cab | |
| `our own color for asphalt` | `yes` | a darker gray for old asphalt. `no` keeps the game's |

## With other mods
**Economy**: a load costs money at the plant, and finished slabs and roads count for contracts. Without it a load is free. **Planner**: planned roads
are marked as built, and so are planned lines once they are painted. **Scenarios**: a contract can ask for painted lines (`concrete.paint`) and for meters of barrier (`concrete.barriers`).

## Your files
Boards, tools and jersey barriers are loose pieces in your save. Wet concrete, bars, hot asphalt, painted lines, the paint in a striper, which bridge parts stand, and what is in the trucks are kept in the `concrete\sites` folder of your Dirt Town
profile (`%APPDATA%\Dirt Town\<number>`), one file for each save. Hard concrete and rolled asphalt are ground, and stay when you take the
mod out. Bridge parts, barriers and lines do not: they belong to this mod. Asphalt that is still hot then stays as gravel.

Go back to an older save and the site is as it was then: what belongs to your last ten saves, and to one a day for a month, is in `kept` there, 200 MB at most. If the mod's items are missing for a while, what was in your trucks and which parts stood waits until they are back.

## Building
Windows with WSL, the Visual Studio 2022 Build Tools, Python 3 with numpy, and g++ for the tests.
```
test/run.sh                                  # tries all that does not need the game
./build.sh                                   # build/concrete is the mod
./build.sh zip                               # and the download
DIRT_TOWN="/mnt/c/.../Dirt Town" ./build.sh install
```
`src/mix` knows nothing of the game and is what the tests try. `src/game` is the only part that does.

## License
MIT, see [LICENSE](LICENSE). What it is built with: [THIRD_PARTY.md](THIRD_PARTY.md).
