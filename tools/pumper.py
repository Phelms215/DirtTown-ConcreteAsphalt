"""The concrete pump truck: three arms that lie folded over the truck, a hopper at the tail that a mixer truck backs up to, and the remote control
one works it with. It has no script: the mod's own code reads its levers and drives its rams. models.py calls it.

Zero of every joint is the boom folded for driving. The numbers here go into figures.toml, and src/mix/pump.h reckons with them."""
import math
from meshkit import Part, write_mesh
from kit import *
from boards import side
import heavy
from machines import write, running_
V = lambda *a: np.array(a, float)
UP_, IN = (0, 1, 0), (1, 0, 0)
PIPE, RUBBER = (186, 60, 40), (34, 35, 37)

PZ, PY, STEP, ARM = .20, 2.85, .21, (6.6, 6.2, 5.9)                          # the turntable's middle; the first arm's pin; half of what one arm lies over the other; from pin to pin
TUR = (0, 1.80, PZ)
Y1, Y2, Y3 = PY, PY + 2 * STEP, PY + 4 * STEP                                # the middle lines of the arms as they lie
Z1, Z2, Z3 = PZ - ARM[0], PZ - ARM[0] + ARM[1], PZ - ARM[0] + ARM[1] - ARM[2]      # the pin of the second arm, that of the third, and where the hose hangs
PIN1, PIN2 = V(0, PY + STEP, Z1), V(0, PY + 3 * STEP, Z2)
TIP = V(0, Y3, Z3)
HOPPER, REMOTE = V(0, .98, -6.93), V(1.66, 1.42, -5.60)                      # the middle of its mouth; where the remote control hangs
PAD, LX, LY, LEAN, STROKE = (.36, .03, .42), 1.28, .47, .35, .88             # the legs, as on the crane trucks of Lines & Power
LDIR = (LEAN, -math.sqrt(1 - LEAN ** 2))
CALM = 'damping = { linear = 0.0, angular = 0.85 }\n'                         # calms the sway of the arms

def arm(p, y, z0, z1, wide, high, x_pipe, col):
    """An arm from z0 to z1 about the height y, with a stripe and the pipe beside it on its two brackets."""
    m, h = (z0 + z1) / 2, abs(z1 - z0) / 2
    p.cbox((0, y, m), (wide, high, h), col, .04, 2)
    for s in (1, -1): p.box((s * (wide + .003), y, m), (.004, high * .42, h * .86), ORANGE)
    s = 1 if x_pipe > 0 else -1
    p.tube((x_pipe, y, z0), (x_pipe, y, z1), .062, PIPE, 14)
    for t in (.12, .5, .88):
        z = z0 + (z1 - z0) * t; p.box(((x_pipe + s * wide) / 2, y, z), (abs(x_pipe - s * wide) / 2, .035, .045), DARK); p.tube((x_pipe, y, z - .03), (x_pipe, y, z + .03), .078, DARK, 14)

def cheeks(p, zy, x, t, col):
    """Two plates, one on each side."""
    for s in (1, -1): p.prism(zy, s * x - t, s * x + t, col)

def pump(out):
    parts = []
    def part(*a, **k): q = Part(*a, **k); parts.append(q); return q
    b = part('body'); heavy.chassis(b, part, TUR)
    # ---- on the bed: the two cylinders that push the concrete, the water box between them, the tank for the oil, and the pipe forward to the turntable
    for s in (1, -1):
        b.tube((s * .30, 1.66, -6.05), (s * .30, 1.66, -3.55), .135, STEEL, 20); b.tube((s * .30, 1.66, -3.25), (s * .30, 1.66, -1.45), .085, DARK, 16)
        for z in (-5.9, -4.8, -3.7): b.tube((s * .30, 1.66, z - .04), (s * .30, 1.66, z + .04), .160, DARK, 20)
        b.box((s * .30, 1.49, -2.35), (.05, .05, .07), DARK); b.box((s * .30, 1.485, -4.8), (.06, .045, .07), DARK)
    b.cbox((0, 1.70, -3.40), (.52, .25, .15), ORANGE, .03, 0); b.cbox((0, 1.62, -1.32), (.50, .18, .13), DARK, .03, 0)
    b.cbox((-.82, 1.80, -2.05), (.24, .36, .62), WHITE, .05, 2); b.tube((-.82, 2.15, -2.35), (-.82, 2.21, -2.35), .06, DARK, 14)
    b.cbox((.84, 1.72, -1.95), (.22, .28, .52), BLUE, .05, 2); b.tube((.84, 1.99, -2.2), (.84, 2.06, -2.2), .06, DARK, 14)
    b.tube((0, 1.62, -6.10), (0, 1.62, -5.95), .10, DARK, 16)
    b.tube((.70, 1.56, -5.9), (.70, 1.56, -.62), .070, PIPE, 14); b.tube((.70, 1.56, -5.9), (0, 1.62, -6.08), .070, PIPE, 14); b.tube((0, 1.62, -6.08), (0, 1.32, -6.42), .085, DARK, 14); b.tube((0, 1.32, -6.42), (0, .70, -6.62), .085, DARK, 14); b.tube((.70, 1.56, -.62), (.34, 1.62, -.30), .070, PIPE, 14)
    for z in (-5.4, -4.2, -3.0, -1.0): b.box((.70, 1.465, z), (.05, .03, .05), DARK); b.tube((.70, 1.56, z - .03), (.70, 1.56, z + .03), .088, DARK, 14)
    # what the folded arms rest on
    for s in (1, -1): b.prism([(-4.62, 1.44), (-4.38, 1.44), (-4.44, 2.62), (-4.56, 2.62)], s * .62 - .035, s * .62 + .035, DARK)
    b.box((0, 2.64, -4.5), (.70, .025, .10), DARK); b.box((0, 2.672, -4.5), (.24, .012, .09), RUBBER)
    # ---- the hopper, with its grate, on two beams behind the bumper
    HY, HZ = HOPPER[1], HOPPER[2]; lo, hi = (.46, .16), (.86, .43)
    for s in (1, -1): b.box((s * .45, .86, -6.36), (.055, .07, .20), DARK)
    rim = lambda w, y, d: [V(-w, y, HZ - d), V(w, y, HZ - d), V(w, y, HZ + d), V(-w, y, HZ + d)]
    A, B, C = rim(lo[0], .40, lo[1]), rim(hi[0], HY - .20, hi[1]), rim(hi[0], HY, hi[1])
    a_, b_, c_ = rim(lo[0] - .02, .43, lo[1] - .02), rim(hi[0] - .03, HY - .20, hi[1] - .03), rim(hi[0] - .03, HY, hi[1] - .03)
    for i in range(4):
        j = (i + 1) % 4
        b.quad(A[j], A[i], B[i], B[j], ORANGE); b.quad(B[j], B[i], C[i], C[j], ORANGE)                                          # outside
        b.quad(a_[i], a_[j], b_[j], b_[i], GREY); b.quad(b_[i], b_[j], c_[j], c_[i], GREY); b.quad(C[j], C[i], c_[i], c_[j], DARK)      # inside, and the rim
    b.quad(A[0], A[1], A[2], A[3], DARK); b.quad(a_[3], a_[2], a_[1], a_[0], DARK)
    for i in range(9): x = -.72 + i * .18; b.box((x, HY - .05, HZ), (.009, .012, hi[1] - .031), STEEL)
    for z in (-.20, .20): b.box((0, HY - .072, HZ + z), (hi[0] - .031, .009, .009), STEEL)
    b.tube((-.80, .72, HZ), (.80, .72, HZ), .035, STEEL, 10)
    for i in range(5): x = -.56 + i * .28; b.box((x, .72 + .07 * (-1) ** i, HZ), (.022, .09, .03), DARK)                            # what stirs it
    b.box((0, HY + .035, HZ - hi[1] - .012), (hi[0], .10, .010), RUBBER)                                                          # a flap at the back: the chute splashes
    for s in (1, -1): b.box((s * (hi[0] + .004), HY - .10, HZ), (.004, .05, hi[1] - .03), YELLOW)
    # the box the remote control hangs in, and levers for the legs
    b.cbox(REMOTE - (.02, 0, 0), (.035, .15, .21), DARK, .02, 1); b.box((REMOTE[0] + .018, REMOTE[1] + .165, REMOTE[2]), (.006, .012, .17), YELLOW)

    # ---- the legs
    M = ''
    for n, (s, z) in heavy.LEGS.items():
        foot = V(s * LX, LY, z); up = -V(s * LDIR[0], LDIR[1], 0); p = part('leg_' + n, foot, 'body')
        p.tube(foot + (0, .06, 0), foot + up * 1.02, .075, STEEL, 14); p.cbox(foot + (0, .03, 0), PAD, YELLOW, .01, 1); p.cbox(foot + (0, .09, 0), (.10, .05, .10), DARK, .02, 1)
        M += body('leg_' + n, 160, [box(PAD, (s * LX, LY + .03, z)), box((.07, .38, .07), (s * (LX - .15), LY + .52, z))], tuple(foot), 'bears = true\n')
        M += joint('leg_' + n, 'slider', 'chassis', 'leg_' + n, foot, (s * LDIR[0], LDIR[1], 0), 0, STROKE)
    # ---- the turntable
    t = part('turret', TUR, 'body'); t.tube(TUR, V(*TUR) + (0, .10, 0), .54, WHITE, 32)
    cheeks(t, [(PZ - .52, 1.90), (PZ + .42, 1.90), (PZ + .20, PY + .16), (PZ - .16, PY + .16), (PZ - .24, PY - .15)], .31, .035, WHITE)
    t.cbox((0, 2.10, PZ + .10), (.275, .20, .22), DARK, .03, 0); t.tube((-.40, PY, PZ), (.40, PY, PZ), .085, STEEL, 20)
    for s in (1, -1): t.box((s * .348, 2.12, PZ - .04), (.004, .05, .34), ORANGE)
    RB, RR = V(0, 2.02, PZ - .38), V(0, PY - .27, PZ - 2.55); t.tube(RB - (.27, 0, 0), RB + (.27, 0, 0), .055, STEEL, 14)
    t.tube((.44, 1.92, PZ), (.44, PY, PZ), .062, PIPE, 14); t.tube((.44, PY, PZ), (.33, PY, PZ), .062, PIPE, 14); t.box((.385, 2.35, PZ), (.04, .04, .05), DARK)
    # ---- the arms. Each ends short of its pin: the brackets go on to it, so there is room to unfold
    a = part('arm_a', (0, PY, PZ), 'turret'); arm(a, Y1, PZ - .10, Z1 + .30, .19, .165, .36, WHITE); a.box((0, PY - .20, PZ - 2.55), (.07, .10, .15), DARK)
    a.cbox((0, PY, PZ - .02), (.20, .15, .16), DARK, .05, 0)
    cheeks(a, [(Z1 + .75, PY - .13), (Z1 + .75, PY + .13), (Z1 + .14, PIN1[1] + .11), (Z1 - .11, PIN1[1] + .11), (Z1 - .11, PIN1[1] - .11), (Z1 + .16, PY - .13)], .215, .022, DARK)
    a.tube(PIN1 - (.27, 0, 0), PIN1 + (.27, 0, 0), .060, STEEL, 16); a.tube((.36, Y1, Z1 + .32), (.36, PIN1[1], Z1), .062, PIPE, 14)
    c = part('arm_b', PIN1, 'arm_a'); arm(c, Y2, Z1 + .30, Z2 - .30, .145, .13, .36, OFFWHITE)
    cheeks(c, [(Z1 + .75, Y2 - .10), (Z1 + .75, Y2 + .10), (Z1 + .20, Y2 + .10), (Z1 - .10, PIN1[1] + .09), (Z1 - .10, PIN1[1] - .10), (Z1 + .10, PIN1[1] - .10)], .165, .018, DARK)
    cheeks(c, [(Z2 - .75, Y2 - .10), (Z2 - .75, Y2 + .10), (Z2 - .14, PIN2[1] + .09), (Z2 + .10, PIN2[1] + .09), (Z2 + .10, PIN2[1] - .09), (Z2 - .16, Y2 - .10)], .165, .018, DARK)
    c.tube(PIN2 - (.21, 0, 0), PIN2 + (.21, 0, 0), .050, STEEL, 16); c.tube((.36, PIN1[1], Z1), (.36, Y2, Z1 + .32), .062, PIPE, 14); c.tube((.36, Y2, Z2 - .32), (.36, PIN2[1], Z2), .062, PIPE, 14)
    d = part('arm_c', PIN2, 'arm_b'); arm(d, Y3, Z2 - .30, Z3 + .12, .11, .10, .36, WHITE)
    cheeks(d, [(Z2 - .70, Y3 - .08), (Z2 - .70, Y3 + .08), (Z2 - .20, Y3 + .08), (Z2 + .09, PIN2[1] + .08), (Z2 + .09, PIN2[1] - .09), (Z2 - .10, PIN2[1] - .09)], .128, .015, DARK)
    d.tube((.36, PIN2[1], Z2), (.36, Y3, Z2 - .32), .062, PIPE, 14); d.tube((.36, Y3, Z3 + .14), (0, Y3, Z3), .062, PIPE, 14); d.tube((0, Y3 + .05, Z3), (0, Y3 - .16, Z3), .070, DARK, 14)
    lift_ = np.linalg.norm(RR - RB); BA, RO = .72 * lift_, .80 * lift_
    part('lift_barrel', RB, 'turret').tube(RB, RB + (0, 0, BA), .105, DARK, 20); part('lift_rod', RR, 'arm_a').tube(RR, RR + (0, 0, RO), .060, STEEL, 16)

    # ---- the item
    M = heavy.bodies(17500).replace('shape = [\n', 'shape = [\n  %s,\n  %s,\n  %s,\n' % (box((.62, .15, .62), (0, 1.58, PZ)), box((.86, .24, .43), (0, .72, HZ)), box((.52, .24, 2.40), (0, 1.66, -3.75))), 1) + M
    M += body('turret', 1500, [box((.52, .05, .52), (0, 1.86, PZ)), box((.34, .45, .34), (0, 2.42, PZ))], TUR, CALM)
    M += body('arm_a', 750, [box((.19, .17, ARM[0] / 2 - .1), (0, Y1, (PZ + Z1) / 2))], (0, PY, PZ), CALM) + body('arm_b', 480, [box((.15, .13, ARM[1] / 2 - .2), (0, Y2, (Z1 + Z2) / 2))], tuple(PIN1), CALM)
    M += body('arm_c', 280, [box((.12, .10, ARM[2] / 2 - .15), (0, Y3, (Z2 + Z3) / 2))], tuple(PIN2), CALM)
    M += joint('slew', 'hinge', 'chassis', 'turret', TUR, UP_, -175, 175) + joint('arm_a', 'hinge', 'turret', 'arm_a', (0, PY, PZ), IN, 0, 84)
    M += joint('arm_b', 'hinge', 'arm_a', 'arm_b', PIN1, (-1, 0, 0), 0, 178) + joint('arm_c', 'hinge', 'arm_b', 'arm_c', PIN2, IN, 0, 178)
    M += '[[pump]]\nname = "hydraulics"\nengine = "engine"\n\n'
    for n in heavy.LEGS: M += ram('leg_' + n, .30, 380000, deg=False, pump='hand')
    M += ram('slew', 7, 200000, 180000, pump='hand') + ram('arm_a', 6, 900000, 130000, pump='hand') + ram('arm_b', 10, 260000, 30000, pump='hand') + ram('arm_c', 12, 70000, 3500, pump='hand') + running_()
    for a_ in (('pump', 'Pump / stop', 'toggle', 'E'), ('wash', 'Wash the hopper out', 'press', 'R'), ('legs', 'Legs', 'axis', 'Delete / Insert', ('up', 'down')), ('slew', 'Turn the boom', 'axis', 'J / L', ('right', 'left')),
               ('arm_a', 'First arm up / down', 'axis', 'I / K', ('down', 'up')), ('arm_b', 'Second arm out / in', 'axis', 'Up / Down', ('in', 'out')), ('arm_c', 'Third arm out / in', 'axis', 'Right / Left', ('in', 'out')),
               ('fold', 'Fold the boom up', 'press', 'P')): M += control(*a_)
    finish(out, 'conc_pump_truck', 'Concrete Pump Truck, 19 m', parts, M)

def finish(out, item, title, parts, M):
    import machines
    was = machines.HEAD                                                         # the lift ram is drawn on the turntable, so that is a second frame of its picture
    try: machines.HEAD = was.replace('frames = [{ body = "chassis" }]', 'frames = [{ body = "chassis" }, { body = "turret" }]'); machines.finish(out, item, title, parts, M)
    finally: machines.HEAD = was
    text = open(f'{out}/{item}.toml').read(); assert 'pump = "pump"' in text
    open(f'{out}/{item}.toml', 'w').write(text.replace('pump = "pump"', 'pump = "hydraulics"'))      # "pump" is the switch in the cab
    with open(f'{out}/{item}_rig.toml', 'a') as f: f.write('[[pinned_ram]]\nbarrel = "lift_barrel"\nrod = "lift_rod"\nframe = 1\nup = "x"\n')

def hose(p):
    """A piece of the hose, 1 m along z: the mod draws it bent, piece by piece."""
    p.tube((0, 0, -.5), (0, 0, .5), .5, RUBBER, 12)
def remote(p):
    """The box with the sticks, as it is held: 0 is its middle, its front toward +z."""
    p.cbox((0, 0, 0), (.15, .055, .10), ORANGE, .02, 0); p.box((0, .058, .005), (.13, .004, .08), BLACK)
    for x in (-.085, -.03, .03, .085): p.tube((x, .06, .02), (x, .105, .02), .006, STEEL, 8); p.tube((x, .10, .02), (x, .125, .02), .013, BLACK, 10)
    p.tube((-.10, .06, -.05), (-.10, .078, -.05), .014, RED, 12); p.box((.07, .064, -.05), (.05, .003, .014), LAMP)
    for s in (1, -1): p.tube((s * .175, 0, -.075), (s * .175, 0, .075), .013, DARK, 10); [p.box((s * .162, 0, z), (.014, .012, .012), DARK) for z in (-.07, .07)]
    p.tube((.13, .05, .085), (.13, .16, .085), .005, BLACK, 6)

def figures():
    v = lambda a: '[' + ', '.join('%.4g' % (x + 0) for x in a) + ']'
    return '[pump]                        # the boom, folded: the pin of the first arm (y, z), from pin to pin, half of what one arm lies over the next. The hose hangs from "tip" on the body "arm_c"\n' \
           'pivot = %s\narm = %s\nstep = %g\ntip = %s\nhopper = %s\nremote = %s\nfoot = %s\nfoot_z = %s\nlean = %s\n\n' % (v((PY, PZ)), v(ARM), STEP, v(TIP - (0, .16, 0)), v(HOPPER), v(REMOTE), v((LX, LY)), v((.70, -4.98)), v((LDIR[0], -LDIR[1])))
