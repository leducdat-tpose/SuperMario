"""Builds level 2 ("Canyon Run"), an original layout drawn with the tiles of tileset 1.

    python Tools/LevelDesign/build_level2.py      # writes SuperMario/scene02.txt and scene02_map.txt

The layout is described below with a few primitives (terrain heights, pipes, blocks, objects);
this file is its source, the two outputs are generated. Check it with
    python Tools/LevelCheck/level_check.py SuperMario/scene02.txt --verify

Grid: 200 columns x 27 rows of 16 px. The base ground's top tile is row 24 (its top edge y = 376).
A height h means the terrain's top tile is row 24 - h. A tile at column c, row r is centred on
(c*16, r*16), and objects use the same grid.

Rules the builder checks (the game's tile loader needs them):
- a run of terrain tops is at least 2 tiles wide (a platform has a begin and an end tile);
- a terrain's side tiles are solid ("ground"), so a raised step is a wall, not a ghost.
"""

import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
GAME = os.path.join(ROOT, "SuperMario")
COLS, ROWS, BASE = 200, 27, 24

# Tiles of tileset 1 (scene_1_texture.png, 20 per row; see Content/Maps/tileset_1.collision).
SKY = 1
TOP_BEGIN, TOP_MIDDLE, TOP_END = 89, 90, 91        # terrain top: one solid platform
FILL_LEFT, FILL, FILL_RIGHT = 93, 94, 95           # terrain below the top: sides solid
PIPE_TOP = (8, 9)
PIPE_BODY = (11, 12)
BLOCK = 97                                         # a solid blue block
PINK = (13, 14, 15)                                # one-way floating platforms
GREEN = (31, 32, 33)
CLOUD = (26, 27)                                   # a cloud with no collision role (24 is solid)

height = [None] * COLS          # terrain height per column (None: a pit)
tiles = [[SKY] * COLS for _ in range(ROWS)]
objects = []                    # (class, x, y, extra...)
plants = []                     # listed before StaticGeometry, like level 1: the pipe tiles then
                                # get a later order key and are drawn over a sunk plant


def ground(c0, c1, h):
    for c in range(c0, c1 + 1):
        height[c] = h


def top_row(c):
    return BASE - height[c]


def surface_y(c):
    """y of the top edge of column c's terrain."""
    return top_row(c) * 16 - 8


def obj(cls, c, r, *extra):
    objects.append((cls, c * 16, r * 16) + extra)


def walker(cls, c):
    """An enemy dropped one tile above the terrain of column c."""
    objects.append((cls, c * 16, surface_y(c) - 16, 1))


def pipe(c, h, plant=None):
    """A pipe 2 tiles wide, h tiles tall, standing on the terrain of column c (and c+1)."""
    base = top_row(c)
    for i in range(h):
        r = base - 1 - i
        pair = PIPE_TOP if i == h - 1 else PIPE_BODY
        tiles[r][c], tiles[r][c + 1] = pair
    if plant:
        plants.append((plant, c * 16 + 8, (base - h) * 16 + 10, 1))


def floating(c0, c1, r, kind):
    for c in range(c0, c1 + 1):
        tiles[r][c] = kind[0] if c == c0 else kind[2] if c == c1 else kind[1]


def blocks(c0, c1, r):
    for c in range(c0, c1 + 1):
        tiles[r][c] = BLOCK


def coins(c0, c1, r):
    for c in range(c0, c1 + 1):
        obj("Coin", c, r)


# ---------------------------------------------------------------- the layout, left to right
# A. Start: flat ground, a row of boxes to learn bumping, one Goomba.
ground(0, 23, 0)
obj("LuckyBox", 10, 20)
obj("LuckyBoxMushroom", 11, 20)
obj("LuckyBox", 12, 20)
coins(10, 12, 18)
walker("Goomba", 19)
# B. A first short pit (3 tiles), then stairs up to a plateau with a pipe on it.
ground(27, 31, 0)
ground(32, 33, 1)
ground(34, 35, 2)
ground(36, 45, 3)
pipe(41, 2, "PiranhaPlantNoShoot")
objects.append(("Spiker", 37 * 16, surface_y(37) - 16, 1))   # guards the plateau, turns at its edge
coins(37, 39, 17)
# C. Down again; a field of pipes, a Goomba between them.
ground(46, 60, 0)
pipe(49, 2)
walker("Goomba", 52)
pipe(55, 3, "PiranhaPlant")
# D. A wide pit crossed on two pink platforms (a running jump to the first one).
floating(63, 65, 20, PINK)
floating(68, 70, 18, PINK)
coins(63, 65, 18)
coins(68, 70, 16)
objects.append(("Buzzer", 66 * 16 + 8, 13 * 16, 40, -1))     # high over the gap: stomp it or ignore it
# E. Bricks with a hidden mushroom, a Koopa on the ground.
ground(73, 95, 0)
for c in range(78, 85):
    obj("LuckyBoxMushroom" if c == 81 else "Brick", c, 20)
coins(79, 83, 17)
walker("Koopas", 89)
objects.append(("Hopper", 93 * 16, surface_y(93) - 16))
# F. A 4-tile pit, then hills: up two steps, down two steps.
ground(100, 105, 0)
ground(106, 109, 2)
ground(110, 113, 4)
ground(114, 117, 2)
ground(118, 140, 0)
objects.append(("Spiker", 111 * 16, surface_y(111) - 16, -1))  # on the hill top: jump over it
walker("Goomba", 122)
# G. An optional climb on green platforms above the ground, with coins on top.
floating(128, 131, 20, GREEN)
floating(134, 137, 17, GREEN)
coins(134, 137, 15)
# H. A pit crossed on two pillars.
ground(144, 145, 2)
ground(148, 149, 3)
coins(148, 149, 18)
objects.append(("Buzzer", 146 * 16 + 8, 17 * 16, 32, 1))     # in the way between the pillars: time the jump
# I. Ground with a tall pipe, a ParaGoomba and a Koopa.
ground(151, 177, 0)
walker("ParaGoomba", 156)
pipe(162, 3, "PiranhaPlant")
walker("Koopas", 170)
objects.append(("Hopper", 175 * 16, surface_y(175) - 16))
blocks(166, 168, 20)
coins(166, 168, 18)
# J. A block staircase to the goal.
for i, c in enumerate(range(179, 184)):
    for r in range(BASE - 1 - i, BASE):
        tiles[r][c] = BLOCK
ground(178, 199, 0)
obj("RandomGadget", 194, 20)
# K. A wall at the right end, and the portal before it: after the goal the player walks right on
# their own into it, and it opens the next level (the world map), as in level 1.
for r in range(0, BASE):
    tiles[r][199] = BLOCK
# Portal X Y R B: the game centres the box on X,Y with size (R-X, B-Y); this one is 16x32 against
# the wall, its bottom 8 px below the ground's top (as in level 1).
objects.append(("Portal", 199 * 16 - 16, surface_y(198) - 8, 199 * 16, surface_y(198) + 24, 0))
# Clouds, for the look only.
# Rows 14-15: the camera shows rows 14 and below unless the player climbs (cameraFollowUp).
for c, r in ((6, 15), (25, 14), (58, 15), (92, 14), (122, 15), (152, 14), (174, 15), (188, 14)):
    tiles[r][c], tiles[r][c + 1] = CLOUD


def build_terrain():
    for c in range(COLS):
        h = height[c]
        if h is None:
            continue
        for r in range(top_row(c), ROWS):
            if tiles[r][c] != SKY and tiles[r][c] not in CLOUD:
                continue        # a pipe or a block already there
            tiles[r][c] = FILL

    def is_terrain(r, c):
        return 0 <= c < COLS and height[c] is not None and r >= top_row(c)

    for r in range(ROWS):
        c = 0
        while c < COLS:
            if is_terrain(r, c) and r == top_row(c):
                c1 = c
                while c1 + 1 < COLS and is_terrain(r, c1 + 1) and r == top_row(c1 + 1):
                    c1 += 1
                if c1 == c:
                    raise SystemExit("terrain top at column %d row %d is 1 tile wide" % (c, r))
                for k in range(c, c1 + 1):
                    if tiles[r][k] == FILL:
                        tiles[r][k] = TOP_BEGIN if k == c else TOP_END if k == c1 else TOP_MIDDLE
                c = c1 + 1
                continue
            if is_terrain(r, c) and tiles[r][c] == FILL:
                if not is_terrain(r, c - 1):
                    tiles[r][c] = FILL_LEFT
                elif not is_terrain(r, c + 1):
                    tiles[r][c] = FILL_RIGHT
            c += 1


def write():
    build_terrain()
    with open(os.path.join(GAME, "scene02_map.txt"), "w", newline="\r\n") as f:
        for row in tiles:
            f.write(" ".join(str(t) for t in row) + " \n")
    left_wall = ["Brick\t-8\t%d" % y for y in range(0, BASE * 16, 16)]
    body = [
        "# Level 2 \"Canyon Run\": generated by Tools/LevelDesign/build_level2.py - edit that, not this.",
        "[GAMEMODE]",
        "# class\tnext level (after death or the goal)",
        "PlatformerGameMode\tWorldMap",
        "",
        "[ASSETS]",
    ] + ["Content/Flipbooks/" + a for a in (
        "Mario", "Brick", "Coin", "Goomba", "Cloud", "Mushroom", "Koopas", "LuckyBox", "PiranhaPlant",
        "FireBall", "SuperLeaf", "HiddenButton", "Effects", "WorldMap", "Hud", "RandomGadget",
        "Hopper", "Spiker", "Buzzer")] + [
        "",
        "#filePath\tmapWidth\tmapHeight\ttileWidth\ttileHeight\ttexID\ttexWidth\ttexHeight\tcollision",
        "[TILEMAP]",
        "scene02_map.txt\t%d\t%d\t16\t16\t30\t320\t96\tContent/Maps/tileset_1.collision" % (COLS * 16, ROWS * 16),
        "",
        "[LEVEL]",
        "cameraMaxX\t%d" % (COLS * 16 - 321),
        "cameraFollowUp\t60\t%d" % (BASE * 16 - 8 - 153),
        "killY\t440",
        "",
        "[OBJECTS]",
        "# class\tx\ty\textra fields per class",
    ] + ["\t".join(str(v) for v in o) for o in plants] + [
        "StaticGeometry\t0\t0",
        "Player\t48\t%d\t1" % (BASE * 16 - 8 - 24),
    ] + left_wall + ["\t".join(str(v) for v in o) for o in objects] + [
        "Hud\t150\t185",
        "SceneFadeIn\t150\t89",
    ]
    with open(os.path.join(GAME, "scene02.txt"), "w", newline="\r\n") as f:
        f.write("\n".join(body) + "\n")
    print("wrote scene02.txt (%d objects) and scene02_map.txt (%dx%d)" % (len(objects), COLS, ROWS))


if __name__ == "__main__":
    write()
