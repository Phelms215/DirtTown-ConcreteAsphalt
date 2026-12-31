# Concrete & Asphalt for Dirt Town

Stand up form boards in any shape you like, pour concrete into them, level it, smooth it, and wait for it to set. With a mixer truck, a towed
mixer for the small jobs, a pump truck for where the chute does not reach, a batch plant, footings and columns for bridges, and hot asphalt for the roads: haul it in any dump truck, lay it with the paver, roll it, and take it off again with the
grinder. Other mods can use the concrete too: see [the SDK](docs/sdk.md).

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Install [Hand Tools](https://github.com/Phelms215/DirtTown-HandTools) 0.2.0 or newer. This mod needs it.
3. Put `ConcreteAsphalt-0.2.1.zip` in the game's `mods` folder as it is, or unpack it there.
4. Start the game. Everything is at the station.

For single player: in multiplayer it does nothing.

Made for Dirt Town 0.2.0 (`8bc760ee0dcf`). On another version it stays off and says so in `mods/modloader.log`, until it is updated.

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

### Footings, columns and caps
The first parts for bridges. Decks and beams will come later: these are what they will stand on.

A crane sets them. Hook a part by the eye on its top and bring it over its place: it goes on by itself, stands, and the chain comes off.

| | goes on |
|---|---|
| **Bridge footing**, 1.6 x 1.6 m, 2.8 t | level ground. Set it down where you want it |
| **Bridge column**, 2.5 m, 2.4 t | a footing, a hard slab, or another column |
| **Bridge cap**, 3.6 m, 3.9 t | a column |
| **Column form**, 2.5 m, 0.4 t | where a column goes. Hang the pump's hose over it and fill it: 1.6 m3. When the concrete is hard, stand at its foot and press `E`: the form comes off and a column stands there |

To take a part away, hook it and pull. It comes off when nothing stands on it and there is no wet concrete in it.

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

Do not use this together with **Paving: native asphalt edition**. Both change the game's asphalt. When both are in, a message says so.

## Settings
In `mod_configs\concrete.ini` in the game's folder. The game picks up a change within a second.

| | | |
|---|---|---|
| `minutes until concrete sets` | `10` | |
| `minutes in the truck` | `20` | how long concrete stays good in a drum, and asphalt in a bed, in the paver and on the ground |
| `load at the plant` | `G` | in a dump truck at a batch plant |
| `rollers` | `compactor, roller` | machines that roll asphalt: any whose name has one of these words in it |
| `minutes until new asphalt is gray` | `30` | |
| `pump legs down` and the other keys of the remote control | as in the cab | |
| `our own color for asphalt` | `yes` | a darker gray for old asphalt. `no` keeps the game's |

## With other mods
**Economy**: a load costs money at the plant, and finished slabs and roads count for contracts. Without it a load is free. **Planner**: planned roads
are marked as built.

## Your files
Boards and tools are loose pieces in your save. Wet concrete, bars, hot asphalt, which bridge parts stand, and what is in the trucks are kept in the `concrete\sites` folder of your Dirt Town
profile (`%APPDATA%\Dirt Town\<number>`), one file for each save. Hard concrete and rolled asphalt are ground, and stay when you take the
mod out. Bridge parts do not: they are items of this mod. Asphalt that is still hot then stays as gravel.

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
