"""Makes the models and the store items. usage: models.py <models folder> <items folder>
The first gets what the mod's DLL loads, the second the items of the game's own store, whose id is
that folder's name. Metres, +x left, +y up, +z forward."""
import os, sys
import numpy as np
from meshkit import Part, write_mesh
import boards, bridge, machines, paving, pumper, road, sounds
from boards import BLACK, DARK, WOOD, WOOD2, PANEL, PLANK
STRAP, PALLET = (60, 62, 66), (178, 140, 92)
STAKES = {'cut': (225, 50, 35), 'fill': (50, 120, 240), 'fits': (70, 210, 90), 'edge': (60, 220, 255)}

# What lies in a pile, from the bottom up. Each layer is one row 3 m long (2 m for plywood), as many of them side by side as the pile is wide
PILES = {15: (2, [(300,), (300,), (200, 100), (100, 200), (50, 100, 100, 50)]), 30: (2, [(300,), (300,), (200, 100), (100, 200), (50, 100, 100, 50)]), 60: (1, [(200,)] * 4 + [(100, 100)] * 2)}
BARS, BAGS = {200: 24, 100: 12}, 16

def dunnage(p, w, zs, h=.05):
    for z in zs: p.box((0, h / 2, z), (w, h / 2, .045), WOOD2)

def pile(p, h):
    """Boards on two bearers, strapped. Gives the pile's half width, its height and its half length."""
    wide, layers = PILES[h]; t = PANEL if h == 60 else PLANK; gap = .006; y = .05; L = sum(layers[0]) / 200; W = (wide * h / 100 + (wide - 1) * gap) / 2
    dunnage(p, W + .02, (-L * .62, L * .62))
    for row in layers:
        for i in range(wide):
            x = -W + h / 200 + i * (h / 100 + gap); z = -L
            for l in row: boards.flat(p, h, l - .8 if len(row) > 1 else l, (x, y + t / 2, z + l / 200)); z += l / 100
        y += t + .001
    for z in (-L * .55, L * .55):
        p.box((0, y + .001, z), (W + .003, .0015, .016), STRAP)
        for s in (1, -1): p.box((s * (W + .002), (y + .05) / 2, z), (.0015, (y - .05) / 2 + .001, .016), STRAP)
    return W, y, L

def steel(p):
    """The bars in rows, wired together: 2 m ones, and 1 m ones end to end."""
    dunnage(p, .17, (-.62, .62)); step = .0225; per = 12; spots = [(r, i) for r in range(3) for i in range(per - r % 2)][:BARS[200] + BARS[100] // 2]
    for k, (r, i) in enumerate(spots):
        at = ((i - (per - 1) / 2 + .5 * (r % 2)) * step, .061 + r * step * .87)
        if r < 2 or k < BARS[200]: boards.rebar(p, 200, (*at, 0), ribs=False) if k < BARS[200] else [boards.rebar(p, 100, (*at, s * .502), ribs=False) for s in (1, -1)]
        else: [boards.rebar(p, 100, (*at, s * .502), ribs=False) for s in (1, -1)]
    for z in (-.85, -.30, .30, .85):
        w, lo, hi = .142, .050, .114; loop = [(-w, lo), (w, lo), (w, .075), (w - .028, hi), (-w + .028, hi), (-w, .075)]
        for a, b in zip(loop, loop[1:] + loop[:1]): p.tube((*a, z), (*b, z), .003, STRAP, 5)
    return .15, .115, 1.0

def cement(p):
    """Bags on a pallet, four to a layer."""
    for x in (-.36, 0, .36):
        for z in (-.46, 0, .46): p.box((x, .055, z), (.045, .040, .055), WOOD2)
    for x in (-.36, 0, .36): p.box((x, .0075, 0), (.050, .0075, .52), PALLET)
    for z in np.linspace(-.47, .47, 6): p.box((0, .105, z), (.41, .010, .055), PALLET)
    rng = np.random.default_rng(3); y = .115
    for layer in range(BAGS // 4):
        for x in (-.182, .182):
            for z in (-.258, .258): boards.bag(p, (x + rng.uniform(-.008, .008), y + boards.BAG[1], z + rng.uniform(-.006, .006)))
        y += 2 * boards.BAG[1] - .003
    return .41, y, .53

ITEM = '''# Written by tools/models.py: change it there. +x left, +y up, +z forward, the ground at y = 0.
name = "{title}"

[model]
file = "{name}.mesh"
color = [0.62, 0.65, 0.67]

[hooks]
bar = [0, 0.8, 0]
ear_x = 0.5
seat_radius = 0.05

[[body]]
name = "thing"
part = "body"
mass = {kg:.4g}
center_of_mass = {middle}
inertia_box = {inertia}
friction = 1.0
damping = {{ linear = 0.05, angular = 0.35 }}
shape = [
{shape}]

[[recovery]]
body = "thing"
side = "left"
at = {eye}
through = [1.0, 0.0, 0.0]
drawn = false
name = "lifting eye"
'''
MOD = '''format = 2
id = "{id}"
name = "Concrete & Asphalt"
author = "Phelms215"
version = 1
'''

def figures():
    v = lambda a: '[' + ', '.join('%.4g' % (x + 0) for x in a) + ']'; m = machines
    t = '# Written by tools/models.py: change it there. Metres in the frame of the item or the model: +x left, +y up, +z forward.\n\n'
    t += '[mixer]                       # the truck. The lip is on the body "chute", the drum turns by "drum_ram"\nlip = %s\npost = %s                      # what the chute swings about; the stream begins there\n\n' % (v(m.LIP), v(m.POST))
    t += '[paver]                       # where it lays; the middle of the floor of its hopper, and half of what lies in it when it is full, by its height\nscreed = %g\nhopper = %s\nheap = %s\n\n' % (paving.SCREED, v(paving.HOPPER), v(paving.HEAP))
    t += '[grinder]                     # the middle of its drum; on the body "belt" its foot and where it throws off\ndrum = %g\npost = %s\nbelt = %s\n\n' % (paving.DRUM, v(paving.POST), v(paving.BELT_END))
    t += pumper.figures()
    t += '[trailer]                     # both points are on the body "cradle", as it stands at rest. At drum_tip = pours_deg the drum is empty\nlip = %s\nmouth = %s\npours_deg = %d\n\n' % (v(m.SPOUT), v(m.MOUTH), m.REST + m.TIP_)
    t += '[board]                       # how thick a flat one is\nplank = %g\nplywood = %g\n\n' % (PLANK, PANEL)
    t += '[float]                       # held with its grip up by pitch_deg its blade lies flat; blade is the middle of the sole\nblade = %s\npitch_deg = %d\nhalf = [0.30, 0.09, 0.94]\n\n' % (v(boards.BLADE), boards.PITCH)
    t += '[screed]                      # its lower edge, and one of its two grips; the other is at -z\nsole = %g\ngrip = %s\nhalf = [0.022, 0.1, 1.0]\n\n' % (boards.SOLE, v(boards.GRIP))
    t += '[bag]\nhalf = %s\nkg = 25\n\n[bar]\nradius = 0.0102\nkg_m = 1.6\n' % v(boards.BAG)
    out = []
    for h, name in ((15, 'conc_boards_15cm'), (30, 'conc_boards_30cm'), (60, 'conc_plywood_60cm')):
        wide, layers = PILES[h]; all_ = [l for row in layers for l in row] * wide
        out += [(name, '%dx%d' % (h, l), all_.count(l)) for l in sorted(set(all_), reverse=True)]
    out += [('conc_rebar', 'rebar_%d' % l, n) for l, n in BARS.items()] + [('conc_cement', 'cement_bag', BAGS), ('conc_float', 'float', 1), ('conc_screed', 'screed', 1)] + road.PILES
    return t + bridge.figures() + road.figures() + ''.join('\n[[pile]]\nitem = "%s"\nboard = "%s"\ncount = %d\n' % o for o in out)

def main(models, store):
    for d in (models, store): os.makedirs(d, exist_ok=True)
    def save(folder, name, shape, *a):
        p = Part('body'); got = shape(p, *a); write_mesh(os.path.join(folder, name + '.mesh'), [p]); return got
    for h, l in boards.SIZES: save(models, f'board_{h}_{l}', boards.flat, h, l); save(models, f'form_{h}_{l}', boards.form, h, l)
    save(models, 'float', boards.float_); save(models, 'screed', boards.screed); save(models, 'cement_bag', boards.bag)
    for l in (100, 200): save(models, f'rebar_{l}', boards.rebar, l)
    save(models, 'wet_rough', boards.wet, 12, .018, boards.ROUGH, 7, 5); save(models, 'wet_stiff', boards.wet, 6, .006, boards.STIFF, 3, 8); save(models, 'wet_smooth', boards.wet, 1, 0, boards.SMOOTH, 0, 1)
    save(models, 'hard_rough', boards.wet, 12, .010, boards.HARD, 4, 6); save(models, 'hard_smooth', boards.wet, 1, 0, boards.HARD, 0, 1)
    for name, col in (('rough', boards.ROUGH), ('stiff', boards.STIFF), ('smooth', boards.SMOOTH), ('hard', boards.HARD)): save(models, 'tri_' + name, boards.corner, col)
    save(models, 'hard_side', lambda p: p.box((0, -.5, 0), (.5, .5, .5), boards.HARD))
    save(models, 'hose', pumper.hose); save(models, 'remote', pumper.remote)
    for i in (0, 1): save(models, f'flow_{i}', boards.flow, 21 + i)
    save(models, 'mix_hot', boards.wet, 12, .022, boards.MIX, 9, 41); save(models, 'mix_heap', boards.heap)
    for name, col in boards.ROADS.items(): save(models, 'road_' + name, boards.wet, 12, 0, col, 4, 42)
    for name in ('black', 'dark'): save(models, 'lump_' + name, boards.wet, 12, .016, boards.ROADS[name], 9, 43)
    for i in (0, 1): save(models, f'crumbs_{i}', boards.flow, 51 + i, boards.CRUMBS)
    save(models, 'nothing', lambda p: p.box((0, 0, 0), (.0005,) * 3, DARK))
    for name, col in STAKES.items(): save(models, 'stake_' + name, lambda p: p.box((0, 0, 0), (.5, .5, .5), col))
    road.models(save, models)
    with open(os.path.join(models, 'figures.toml'), 'w') as f: f.write(figures())

    ids = []; v = lambda a: '[' + ', '.join('%.4g' % x for x in a) + ']'
    def item(name, title, shape, kg, *a, solid=None, middle=None, inertia=None, eye=None, eyes=()):
        got = save(store, name, shape, *a)
        if solid is None: w, h, l = got; solid, middle, inertia, eye = [((w, h / 2, l), (0, h / 2, 0))], (0, h / 2, 0), (w, h / 2, l), (w, h * .8, 0)
        if solid == 'given': solid = got
        text = ITEM.format(name=name, title=title, kg=kg, middle=v(middle), inertia=v(inertia), eye=v(eye), shape=''.join('  { box = %s, at = %s },\n' % (v(b), v(c)) for b, c in solid))
        for n, e in enumerate(eyes): text += '\n' + text[text.index('[[recovery]]'):].split('\n\n')[0].rstrip().replace('at = ' + v(eye), 'at = ' + v(e)).replace('name = "lifting eye"', 'name = "lifting eye %d"' % (n + 2)) + '\n'
        with open(os.path.join(store, name + '.toml'), 'w') as f: f.write(text)
        ids.append(name)
    metres = lambda h: PILES[h][0] * sum(sum(r) for r in PILES[h][1]) / 100
    item('conc_boards_15cm', 'Form Boards 15 cm, 0.5 to 3 m', pile, metres(15) * .15 * PLANK * 500, 15)
    item('conc_boards_30cm', 'Form Boards 30 cm, 0.5 to 3 m', pile, metres(30) * .30 * PLANK * 500, 30)
    item('conc_plywood_60cm', 'Plywood Forms 60 cm, 1 and 2 m', pile, metres(60) * 9.5, 60)
    item('conc_rebar', 'Rebar, 1 and 2 m', steel, sum(l / 100 * n for l, n in BARS.items()) * 1.6)
    item('conc_cement', 'Cement, 16 bags of 25 kg', cement, 25 * BAGS + 15)
    lying = lambda shape, up: lambda p: (shape(p), p.tris.__setitem__(slice(None), [(*(tuple(np.add(q, (0, up, 0))) for q in t[:3]), *t[3:]) for t in p.tris]))[0]
    item('conc_float', 'Concrete Float', lying(boards.float_, .10), 5, solid=[((.29, .05, .09), (0, .07, .82)), ((.03, .05, .85), (0, .08, -.08))], middle=(0, .08, .2), inertia=(.15, .1, .8), eye=(.03, .12, 0))
    item('conc_screed', 'Screed, 2 m', lying(boards.screed, -boards.SOLE), 7, solid=[((.05, .09, 1.0), (0, .09, 0))], middle=(0, .05, 0), inertia=(.05, .08, 1.0), eye=(.02, .19, 0))
    machines.mixer(store); machines.trailer(store); pumper.pump(store); paving.paver(store); paving.grinder(store); ids.extend(('conc_mixer_truck', 'conc_mixer_trailer', 'conc_pump_truck', 'conc_paver', 'conc_grinder'))
    item('conc_batch_plant', 'Batch Plant, concrete and asphalt', machines.plant, 24000, solid='given', middle=(0, 2.2, 0), inertia=(7, 4, 3), eye=(2.9, 4.9, 0))
    bridge.items(item); road.items(item)
    sounds.make(store)
    with open(os.path.join(store, 'mod.toml'), 'w') as f: f.write(MOD.format(id=os.path.basename(os.path.abspath(store))) + ''.join(f'\n[[item]]\nid = "{n}"\nfile = "{n}.toml"\n' for n in ids))

if __name__ == '__main__':
    if len(sys.argv) != 3: sys.exit(__doc__)
    main(*sys.argv[1:])
