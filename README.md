# Concrete & Asphalt for Dirt Town

Stand up form boards in any shape you like, pour concrete into them, level it, smooth it, and wait for it to set. With a mixer truck, a towed
mixer for the small jobs, a batch plant, and a paver for the roads. Other mods can use the concrete too: see [the SDK](docs/sdk.md).

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Install [Hand Tools](https://github.com/Phelms215/DirtTown-HandTools). This mod needs it.
3. Put `ConcreteAsphalt-0.1.1.zip` in the game's `mods` folder as it is, or unpack it there.
4. Start the game. Everything is at the station.

For single player: in multiplayer it does nothing.

Made for Dirt Town 0.2.0 (`8bc760ee0dcf`). On another version it stays off and says so in `mods/modloader.log`, until it is updated.

## Using it
The keys are those of Hand Tools: `E` works, `R` smooths or turns. The card at the bottom says what they do.

**1. Boards.** Spawn a pile at the station. It comes apart where it comes to rest. Pick a board up the way you pick up a rock. A frame shows where it will
stand: green when it can, red when something is wrong. `R` turns it, `E` stands it there. Its ends meet the boards next to it. The braces are on
your side, the concrete goes on the other. Look at a standing board with empty hands: the card says whether the form is closed and how much
it takes, and `E` takes the board down again.

**2. Rebar**, if you want it. Carry a bar over the form, `R` turns it, `E` lays it. It has to be in before the concrete.

**3. Pour.** The lowest board is the brim, and the concrete runs level in the form by itself. On open ground it makes a heap.

| | |
|---|---|
| **Mixer truck** | 7 m3. `R` fills it within 16 m of a batch plant, `J` and `L` swing the chute, `E` pours. It stops when the form is full. Any number of trucks can pour into one form |
| **Towed mixer** | 0.35 m3. Throw gravel at its mouth with the shovel, and carry bags of cement to it: four bags for a full drum. After 40 seconds it is mixed. Stand at its mouth with empty hands and hold `E` to tip it |
| **Wheelbarrow** | Fill it under a chute or the towed mixer, and tip it at the edge of the form |

**4. Level.** Lay the screed across the form. Hold `E` and walk backwards, so it goes over your own steps. It takes off what is too high.

**5. Smooth.** A minute after pouring the concrete is firm enough for the float. Hold `R` and move it over the concrete. After eight minutes it is too hard. Boots and wheels leave
marks in wet concrete.

**6. Wait** ten minutes. The boards stay until the concrete is hard. A slab counts when it is at least 5 cm thick and its form was filled.

**Asphalt.** The paver takes 12 m3 at a batch plant with `R`. `E` lays it, 3 m wide, while you drive. With Planner, a planned road is built once the ground
there is covered, whoever covered it.

## Settings
In `mod_configs\concrete.ini` in the game's folder. The game picks up a change within a second.

| | | |
|---|---|---|
| `minutes until concrete sets` | `10` | |
| `minutes in the truck` | `20` | how long concrete stays good in a drum, and asphalt in the paver |

## With other mods
**Economy**: a load costs money at the plant, and finished slabs and roads count for contracts. Without it a load is free. **Planner**: planned roads
are marked as built.

## Your files
Boards and tools are loose pieces in your save. Wet concrete, bars and what is in the trucks are kept in the `concrete\sites` folder of your Dirt Town
profile (`%APPDATA%\Dirt Town\<number>`), one file for each save. Hard concrete is ground, and stays when you take the mod out.

## Building
Windows with WSL, the Visual Studio 2022 Build Tools, Python 3 with numpy, and g++ for the tests.
```
test/run.sh                                  # tries all that does not need the game
./build.sh                                   # build/concrete is the mod
./build.sh zip                               # and the download
DIRT_TOWN="/mnt/c/.../Dirt Town" ./build.sh install
```
`src/mix` knows nothing of the game and is what the tests try. `src/game` is the only part that does.

## Licence
MIT, see [LICENSE](LICENSE). What it is built with: [THIRD_PARTY.md](THIRD_PARTY.md).
