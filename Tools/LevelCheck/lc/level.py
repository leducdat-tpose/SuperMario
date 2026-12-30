"""Reads a scene file the way ULevel does: the tile map and its collision table, the objects that
block, the player start, the goal, the coins and the boxes to bump.

Boxes are (left, top, right, bottom) in pixels, like FBox2D. The placement rules follow the game:
- a ground tile at column j, row i is an AGround at (j*16, i*16) with a centred 16x16 box;
- a platform run (begin .. end tiles on one row) is an APlatform placed at its begin tile, its box
  starts half a tile left and up of that point; it is one-way from above, except a run that ends
  with a "platform-end-oneway" tile, which the game makes solid (APlatform::Init bInHard);
- objects are centred on their position with the integer-half rule of UBoxComponent.
"""

import os
import re
from dataclasses import dataclass, field


@dataclass
class Box:
    l: float
    t: float
    r: float
    b: float
    kind: str = "solid"      # solid, oneway, coin, goal, bumpable
    name: str = ""

    def overlaps(self, o):
        return self.l < o.r and o.l < self.r and self.t < o.b and o.t < self.b


def centred(x, y, w, h, kind, name=""):
    l = x - (int(w) // 2)
    t = y - (int(h) // 2)
    return Box(l, t, l + w, t + h, kind, name)


# Objects that block the player, with their box sizes (see each class's *_BBOX_* macros).
SOLID_OBJECTS = {
    "Brick": (16, 16),
    "GoldBrick": (16, 16),
    "LuckyBox": (16, 16),
    "LuckyBoxMushroom": (16, 16),
}
# Not solid: the hidden button (its box is off until a brick reveals it) and the teleport, a
# non-blocking trigger (sitting on it moves the player; ATeleport bBlocking = false).
BUMPABLE = {"LuckyBox", "LuckyBoxMushroom", "Brick", "GoldBrick"}
ENEMIES = {"Goomba", "ParaGoomba", "Koopas", "ParaKoopas", "PiranhaPlant", "PiranhaPlantNoShoot",
           "Hopper", "Spiker", "Buzzer"}


@dataclass
class Level:
    path: str
    width: int = 0
    height: int = 0
    kill_y: float = None
    solids: list = field(default_factory=list)   # Box (solid or oneway)
    coins: list = field(default_factory=list)
    bumpables: list = field(default_factory=list)
    goal: Box = None
    start: tuple = None
    enemies: list = field(default_factory=list)   # (class, x, y) - not simulated
    pipes: list = field(default_factory=list)     # (box, window, destination)


def _sections(lines):
    section = None
    for raw in lines:
        line = raw.split("#", 1)[0].rstrip("\r\n")
        if not line.strip():
            continue
        m = re.match(r"^\s*\[(\w+)\]\s*$", line)
        if m:
            section = m.group(1)
            continue
        yield section, line.split("\t") if "\t" in line else line.split()


def load_collision_table(path):
    roles = {}
    with open(path, encoding="latin-1") as f:
        for raw in f:
            line = raw.split("#", 1)[0].split()
            if len(line) >= 2 and line[0].lstrip("-").isdigit():
                roles[int(line[0])] = line[1]
    return roles


def load(scene_path):
    game_dir = os.path.dirname(os.path.abspath(scene_path))
    level = Level(scene_path)
    with open(scene_path, encoding="latin-1") as f:
        entries = list(_sections(f))
    for section, tok in entries:
        tok = [t.strip() for t in tok if t.strip()]
        if not tok:
            continue
        if section == "TILEMAP":
            map_file, w, h, tw, th = tok[0], int(tok[1]), int(tok[2]), int(tok[3]), int(tok[4])
            level.width, level.height = w, h
            roles = load_collision_table(os.path.join(game_dir, tok[8])) if len(tok) > 8 else {}
            _load_tiles(level, os.path.join(game_dir, map_file), w // tw, h // th, roles)
        elif section == "LEVEL" and tok[0] == "killY":
            level.kill_y = float(tok[1])
        elif section == "OBJECTS":
            _add_object(level, tok)
    return level


def _load_tiles(level, map_path, cols, rows, roles):
    with open(map_path, encoding="latin-1") as f:
        grid = [[int(n) for n in line.split()] for line in f if line.strip()]
    begin = None        # kept across rows, like ULevel::LoadObjectsFromMap
    for i in range(min(rows, len(grid))):
        length = 0
        for j in range(min(cols, len(grid[i]))):
            role = roles.get(grid[i][j])
            if role is None:
                continue
            if role == "ground":
                level.solids.append(centred(j * 16.0, i * 16.0, 16, 16, "solid", "Ground"))
            elif role == "platform-begin":
                begin = (j * 16.0, i * 16.0)
                length += 1
            elif role == "platform-middle":
                length += 1
            elif role in ("platform-end", "platform-end-oneway"):
                length += 1
                bx, by = begin if begin is not None else (0.0, 0.0)
                kind = "solid" if role == "platform-end-oneway" else "oneway"
                l, t = bx - 8.0, by - 8.0
                level.solids.append(Box(l, t, l + 16.0 * length, t + 16.0, kind, "Platform"))
                length = 0


def _add_object(level, tok):
    name = tok[0]
    try:
        x, y = float(tok[1]), float(tok[2])
    except (IndexError, ValueError):
        return
    if name in SOLID_OBJECTS:
        w, h = SOLID_OBJECTS[name]
        box = centred(x, y, w, h, "solid", name)
        level.solids.append(box)
        if name in BUMPABLE:
            level.bumpables.append(box)
    elif name == "Teleport":
        box = centred(x, y, 32, 16, "trigger", name)
        n = [float(v) for v in tok[3:9]] if len(tok) >= 9 else None
        level.pipes.append((box, tuple(n[:4]) if n else None, tuple(n[4:]) if n else None))
    elif name == "Platform" and len(tok) >= 6:
        cw, ch, length = float(tok[3]), float(tok[4]), int(tok[5])
        l, t = x - cw / 2, y - ch / 2
        level.solids.append(Box(l, t, l + cw * length, t + ch, "oneway", "Platform"))
    elif name == "Coin":
        level.coins.append(centred(x, y, 10, 16, "coin", "Coin"))
    elif name == "RandomGadget":
        level.goal = centred(x, y, 16, 16, "goal", "RandomGadget")
    elif name == "Player":
        level.start = (x, y)
    elif name in ENEMIES:
        level.enemies.append((name, x, y))
