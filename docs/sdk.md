# Concrete & Asphalt SDK

One C header, [`sdk/concrete.h`](../sdk/concrete.h). With it your mod can ask where concrete is wet, set a pole in it, see the slabs that were
built, pour concrete out of a machine of its own, and add parts for bridges. [`sdk/example`](../sdk/example/example.cpp) does all of it in a hundred lines.

## Start
Copy `concrete.h` into your mod. Call `ConcreteBind()` from your first tick, not from `DllMain`. It gives null when Concrete & Asphalt is not
installed or is off: carry on without it. Do not put it in `requires` unless your mod is no use alone.
```cpp
static const ConcreteApi* concrete;
static void Tick(uintptr_t site) {
    static bool joined = false;
    if (!joined) { joined = true; concrete = ConcreteBind(); }
    if (!concrete) return;
    ...
}
```
Call everything from the game's main thread. Lengths are metres, times are seconds.

## How it works
The ground is made of cells a quarter metre wide. Wet concrete is not ground: the mod keeps it cell by cell and draws it, and one can walk and
drive into it. When it has set, each cell becomes ground of the game's own material `concrete`. So hard concrete is found the way any ground is,
and `Wet` answers only for what is still soft.

A form is any place that boards, or ground as high as they are, close all round. Nothing says "this is a form": put boards there, and it is.

## What there is
| | |
|---|---|
| `Wet(site, x, z, out)` | 1 when the concrete here is wet: how deep, how old, how long until it is hard, how it was finished |
| `Stand(site, x, z, radius)` | a pole stands here. Gives its number, the same one for the same place |
| `Holds(pole, deep)` | `CONCRETE_LOOSE`, `CONCRETE_SETTING` or `CONCRETE_HOLDS` |
| `Gone(pole)` | the pole was taken away |
| `Slabs(site, out, most)` | the slabs of this map: size, thickness, how much is smooth, how much has rebar |
| `Cells(slab, out, most)` | the cells of one slab |
| `Changes()` | goes up whenever a slab is another |
| `Pour(site, x, z, m3, age)` | concrete comes down here. Gives how much was taken |
| `AddPart(kind)` | version 2: one more kind of bridge part |
| `Parts(site, out, most)` | version 2: the bridge parts that stand |
| `PartChanges()` | version 2: goes up whenever one more stands, one comes off, or a form fills |

`Slabs` and `Cells` give how many there are. Ask with null and 0 first, then with room for that many.

## Poles
A pole holds when every cell it stands in and touches has hard concrete, 0.30 m of it on average. Dig a hole, stand the pole in it, say `Stand`, and
let the player pour. Until `Holds` says so, keep the pole up yourself. Poles are not saved: say `Stand` again after a map was opened. What
counts is the concrete in the ground, so a pole that held before holds at once.

## Slabs
A slab with `finished` is at least 5 cm thick on average, and at least 90 % of its form was filled. Others are concrete too, but do not count as built.
A slab that gets a second layer stays one slab. Heaps on open ground are none.

## Pouring
`Pour` first offers the concrete to a wheelbarrow that stands there, then to the form, then to the ground. In a form it runs level by itself. Pour small
amounts often, 0.01 to 0.05 m3 every quarter of a second, and it looks like a stream. When it takes less than you gave, keep the rest.

## Bridge parts
A part is an item of yours with one body, named `thing`, and a `[[recovery]]` point for the hook. `onto` says which seats it goes onto, and `seats` where
the next part goes onto yours. A crane brings one within reach of a free seat, and it is set there, held, and the chain comes off. It comes off again when a
crane pulls harder than its weight and nothing stands on it. What stands is saved by Concrete & Asphalt: say `AddPart` in your first tick, also after a map
was opened. Call it only when `version` is 2 or more.

Our footing and our columns have a seat `column`. Our cap has three seats `beam` on its top, 1.35 m apart. Nothing of ours goes on those yet.

## The version
`ConcreteBind` asks for the version of the header you built with. A newer mod keeps answering older headers.
