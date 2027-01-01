"""The flags Staff draws, and the crate on a truck that brings goods. usage: models.py <folder> [<the example mod's>]"""
import math, sys
import numpy as np
from meshkit import Part, write_mesh
WHITE, DARK = (235, 235, 230), (45, 45, 48)
def flag(name, col, sign):
    p = Part('body'); p.tube((0, 0, 0), (0, 3.4, 0), .035, WHITE, 10); p.tube((0, 3.4, 0), (0, 3.48, 0), .06, col, 10); p.tube((0, 0, 0), (0, .16, 0), .28, DARK, 16, .12)
    for i in range(6):                                             # the cloth, in folds
        x0, x1 = .04 + i * .22, .04 + (i + 1) * .22; z0, z1 = (.05 if i % 2 else 0), (0 if i % 2 else .05); c = col if i % 2 else tuple(int(v * .88) for v in col); lo, hi = 2.42 + .02 * i, 3.34 - .02 * i
        p.convex([[(x0, lo, z0 - .008), (x1, lo + .02, z1 - .008), (x1, hi - .02, z1 - .008), (x0, hi, z0 - .008)], [(x0, lo, z0 + .008), (x1, lo + .02, z1 + .008), (x1, hi - .02, z1 + .008), (x0, hi, z0 + .008)]], c)
    for s in (-1, 1): sign(p, s)
    write_mesh(f'{sys.argv[1]}/staff_flag_{name}.mesh', [p])
def shape(p, s, pts): p.convex([[(x, y, s * .06) for x, y in pts], [(x, y, s * .075) for x, y in pts]], (250, 250, 245))
def crate(p, s): shape(p, s, [(.46, 2.66), (.94, 2.66), (.94, 3.1), (.46, 3.1)])
def down(p, s): shape(p, s, [(.62, 3.12), (.78, 3.12), (.78, 2.88), (.62, 2.88)]); shape(p, s, [(.5, 2.88), (.9, 2.88), (.7, 2.6)])
def up(p, s): shape(p, s, [(.62, 2.62), (.78, 2.62), (.78, 2.86), (.62, 2.86)]); shape(p, s, [(.5, 2.86), (.9, 2.86), (.7, 3.14)])
def gate(p, s): shape(p, s, [(.44, 2.62), (.54, 2.62), (.54, 3.12), (.44, 3.12)]); shape(p, s, [(.86, 2.62), (.96, 2.62), (.96, 3.12), (.86, 3.12)])
flag('delivery', (62, 150, 84), crate); flag('gate', (52, 110, 200), gate); flag('loading', (222, 172, 40), up); flag('tipping', (196, 62, 48), down)
p = Part('body'); wood, dark = (176, 138, 92), (128, 98, 62)
for x in (-.5, 0, .5): p.box((x, .05, 0), (.06, .05, .6), dark)
for z in (-.5, -.25, 0, .25, .5): p.box((0, .12, z), (.6, .02, .08), wood)
p.box((0, .5, 0), (.54, .36, .54), wood)
for x in (-.5, .5):
    for z in (-.5, .5): p.box((x, .5, z), (.06, .37, .06), dark)
for y in (.2, .8):
    for z in (-.555, .555): p.box((0, y, z), (.54, .05, .012), dark)
    for x in (-.555, .555): p.box((x, y, 0), (.012, .05, .54), dark)
write_mesh(f'{sys.argv[1]}/staff_crate.mesh', [p])
# the flat deck a hooklift truck carries: its front edge at z = 0, its floor .26 up
p = Part('body'); L = 5.3; steel, edge, boards = (52, 58, 66), (196, 62, 48), (150, 116, 78)
for x in (-.42, .42): p.box((x, .06, -L / 2), (.06, .12, L / 2 - .02), steel)
for i in range(8): p.box((0, .15, -.2 - i * (L - .4) / 7), (1.18, .035, .05), steel)
for i in range(9): p.box((-1.04 + i * .26, .225, -L / 2), (.122, .035, L / 2 - .05), boards)
for x in (-1.24, 1.24): p.box((x, .19, -L / 2), (.05, .08, L / 2), edge)
for z in (-.03, -L + .03): p.box((0, .19, z), (1.19, .08, .03), edge)
write_mesh(f'{sys.argv[1]}/staff_deck.mesh', [p])
# a worker on foot, 1.8 m with the hard hat: src/work/guest.cpp places the five parts. An arm hangs down from its shoulder, a forearm from its elbow
vest, stripe, jeans, boots, skin, hat, shirt = (236, 98, 28), (226, 228, 196), (52, 66, 96), (72, 52, 38), (206, 160, 128), (242, 196, 44), (70, 82, 94)
p = Part('body')
for x in (-.1, .1):
    p.cbox((x, .05, .03), (.055, .05, .14), boots, .03, 2); p.cbox((x, .13, -.02), (.06, .05, .065), boots, .03, 1)
    p.tube((x * 1.05, .17, -.02), (x * .95, .5, 0), .062, jeans, 10, .07); p.tube((x * .95, .5, 0), (x * .9, .9, 0), .07, jeans, 10, .09)
p.cbox((0, .93, 0), (.17, .08, .105), jeans, .04, 1); p.cbox((0, 1.0, 0), (.175, .02, .11), (40, 34, 30), .04, 1)
p.cbox((0, 1.21, 0), (.185, .2, .115), vest, .05, 1); p.convex([[(-.185, 1.41, -.1), (.185, 1.41, -.1), (.185, 1.41, .1), (-.185, 1.41, .1)], [(-.08, 1.5, -.06), (.08, 1.5, -.06), (.08, 1.5, .06), (-.08, 1.5, .06)], [(-.185, 1.41, .1), (.185, 1.41, .1), (.08, 1.5, .06), (-.08, 1.5, .06)], [(-.185, 1.41, -.1), (.185, 1.41, -.1), (.08, 1.5, -.06), (-.08, 1.5, -.06)], [(.185, 1.41, -.1), (.185, 1.41, .1), (.08, 1.5, .06), (.08, 1.5, -.06)], [(-.185, 1.41, -.1), (-.185, 1.41, .1), (-.08, 1.5, .06), (-.08, 1.5, -.06)]], vest)
p.cbox((0, 1.12, 0), (.188, .025, .118), stripe, .05, 1)
for x in (-.11, .11): p.box((x, 1.28, 0), (.024, .125, .118), stripe)
p.tube((0, 1.48, 0), (0, 1.56, .01), .055, skin, 10); p.tube((0, 1.55, .01), (0, 1.69, .01), .085, skin, 12, .09); p.box((0, 1.62, .105), (.014, .022, .02), skin)
p.tube((0, 1.685, .01), (0, 1.7, .01), .125, hat, 14); p.tube((0, 1.7, .01), (0, 1.77, .01), .112, hat, 14, .085); p.tube((0, 1.77, .01), (0, 1.8, .01), .085, hat, 14, .04); p.cbox((0, 1.69, .12), (.08, .007, .05), hat, .03, 1)
parts_ = [p]
for name, s in (('l', 1), ('r', -1)):
    a = Part('arm_' + name); a.at = np.array((s * .25, 1.43, 0), float); a.tube((s * .25, 1.45, 0), (s * .25, 1.14, 0), .058, shirt, 10, .05)
    f = Part('fore_' + name); f.at = np.array((s * .25, 1.14, 0), float); f.tube((s * .25, 1.15, 0), (s * .25, .93, 0), .046, skin, 10, .036); f.cbox((s * .25, .885, 0), (.032, .05, .042), (196, 176, 120), .02, 1)
    parts_ += [a, f]
write_mesh(f'{sys.argv[1]}/staff_worker.mesh', parts_)
# a stop/slow paddle for the example mod: held 1.15 m up its staff
if len(sys.argv) > 2:
    p = Part('body'); p.tube((0, -1.1, 0), (0, .62, 0), .016, WHITE, 8)
    oct_ = [(math.cos(math.radians(22.5 + 45 * i)) * .245, .84 + math.sin(math.radians(22.5 + 45 * i)) * .245) for i in range(8)]
    for z0, z1, c, k in ((.004, .012, (196, 34, 36), 1), (-.012, -.004, (238, 128, 30), 1)): p.convex([[(x, y, z0) for x, y in oct_], [(x, y, z1) for x, y in oct_]] + [[(*oct_[i], z0), (*oct_[(i + 1) % 8], z0), (*oct_[(i + 1) % 8], z1), (*oct_[i], z1)] for i in range(8)], c)
    p.box((0, .84, .014), (.15, .035, .002), WHITE); p.box((0, .84, -.014), (.15, .035, .002), DARK)      # a bar for the words
    write_mesh(f'{sys.argv[2]}/staff_example_paddle.mesh', [p])
