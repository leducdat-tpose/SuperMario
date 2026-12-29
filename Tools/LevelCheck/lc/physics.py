"""The player's movement, step by step, as the game runs it (16 ms fixed steps).

Ported from APlayerCharacter (SetState, Tick, MarioDecelerate, OnCollisionHit), the controller's
held-key handling (APlatformerPlayerController::ProcessHeldInput, OnPressed / OnReleased "Jump")
and FCollisionSystem::Process / SweptAABB. One step, in the game's order:
  1. held keys set the state (walk / run / idle: MaxVx, Accel.X);
  2. key events: Jump pressed (on a platform: vy = -0.5, or -0.6 at running speed), Jump released
     (rising: vy += 0.25);
  3. Tick: vy += ay*dt, vx += ax*dt; idle decelerates by |ax|*36 per step; the signed clamp
     (|vx| > |MaxVx| -> vx = MaxVx); "on platform" is cleared, then move and collide.

Doubles instead of the game's floats: positions can drift by a fraction of a pixel over a long run,
which is why a path found here is always checked by replaying it in the game itself.
Not modelled: enemies, items moving, power-ups, the tail (flight, swing), shells, sitting.
"""

from dataclasses import dataclass

DT = 16.0
WALK_SPEED = 0.1
RUN_SPEED = 0.2
ACCEL_WALK = 0.0002
ACCEL_RUN = 0.00025
DECEL = 36.0
JUMP_SPEED = 0.5
JUMP_RUN_SPEED = 0.6
GRAVITY = 0.002
PUSH = 0.4          # FCollisionSystem::BlockPushFactor

FORMS = {"small": (13, 12), "big": (14, 24)}


def read_constants(header_path):
    """Overrides the constants above from PlayerCharacter.h, so a tuning change is picked up."""
    import re
    names = {"MARIO_WALKING_SPEED": "WALK_SPEED", "MARIO_RUNNING_SPEED": "RUN_SPEED",
             "MARIO_ACCEL_WALK_X": "ACCEL_WALK", "MARIO_ACCEL_RUN_X": "ACCEL_RUN",
             "MARIO_DECEL_RUN_X": "DECEL", "MARIO_JUMP_SPEED_Y": "JUMP_SPEED",
             "MARIO_JUMP_RUN_SPEED_Y": "JUMP_RUN_SPEED", "MARIO_GRAVITY": "GRAVITY"}
    found = {}
    with open(header_path, encoding="latin-1") as f:
        for line in f:
            m = re.match(r"\s*#define\s+(\w+)\s+([-\d.]+)f?\b", line)
            if m and m.group(1) in names:
                found[names[m.group(1)]] = float(m.group(2))
    globals().update(found)
    return found


@dataclass
class Input:
    left: bool = False
    right: bool = False
    run: bool = False
    jump: bool = False      # held; press and release are derived from the previous step


@dataclass
class State:
    x: float
    y: float
    vx: float = 0.0
    vy: float = 0.0
    ax: float = 0.0
    max_vx: float = 0.0
    idle: bool = True
    on_platform: bool = False
    jump_held: bool = False
    dead: bool = False

    def copy(self):
        return State(self.x, self.y, self.vx, self.vy, self.ax, self.max_vx, self.idle,
                     self.on_platform, self.jump_held, self.dead)


class World:
    """The level's blocking boxes in a coarse grid, for the sweeps."""
    CELL = 64

    def __init__(self, level, form="small"):
        self.level = level
        self.w, self.h = FORMS[form]
        self.grid = {}
        for box in level.solids:
            for cx in range(int(box.l // self.CELL), int(box.r // self.CELL) + 1):
                for cy in range(int(box.t // self.CELL), int(box.b // self.CELL) + 1):
                    self.grid.setdefault((cx, cy), []).append(box)

    def player_box(self, x, y):
        l = x - (self.w // 2)
        t = y - (self.h // 2)
        return l, t, l + self.w, t + self.h

    def nearby(self, l, t, r, b):
        seen = []
        ids = set()
        for cx in range(int(l // self.CELL), int(r // self.CELL) + 1):
            for cy in range(int(t // self.CELL), int(b // self.CELL) + 1):
                for box in self.grid.get((cx, cy), ()):
                    if id(box) not in ids:
                        ids.add(id(box))
                        seen.append(box)
        return seen


def swept(ml, mt, mr, mb, dx, dy, s):
    """FCollisionSystem::SweptAABB: (t, nx, ny), t = -1 for no collision."""
    sl, st, sr, sb = s.l, s.t, s.r, s.b
    bl = ml if dx > 0 else ml + dx
    bt = mt if dy > 0 else mt + dy
    br = mr + dx if dx > 0 else mr
    bb = mb + dy if dy > 0 else mb
    if br < sl or bl > sr or bb < st or bt > sb:
        return -1.0, 0.0, 0.0
    if dx == 0 and dy == 0:
        return -1.0, 0.0, 0.0
    dx_entry = dx_exit = dy_entry = dy_exit = 0.0
    if dx > 0:
        dx_entry, dx_exit = sl - mr, sr - ml
    elif dx < 0:
        dx_entry, dx_exit = sr - ml, sl - mr
    if dy > 0:
        dy_entry, dy_exit = st - mb, sb - mt
    elif dy < 0:
        dy_entry, dy_exit = sb - mt, st - mb
    if dx == 0:
        tx_entry, tx_exit = -9999999.0, 99999999.0
    else:
        tx_entry, tx_exit = dx_entry / dx, dx_exit / dx
    if dy == 0:
        ty_entry, ty_exit = -99999999999.0, 99999999999.0
    else:
        ty_entry, ty_exit = dy_entry / dy, dy_exit / dy
    if (tx_entry < 0.0 and ty_entry < 0.0) or tx_entry > 1.0 or ty_entry > 1.0:
        return -1.0, 0.0, 0.0
    t_entry = tx_entry if tx_entry > ty_entry else ty_entry
    t_exit = tx_exit if tx_exit < ty_exit else ty_exit
    if t_entry > t_exit:
        return -1.0, 0.0, 0.0
    if tx_entry > ty_entry:
        return t_entry, (-1.0 if dx > 0 else 1.0), 0.0
    return t_entry, 0.0, (-1.0 if dy > 0 else 1.0)


def step(world, s, inp, hits=None):
    """One 16 ms step. hits, if given, collects (box, nx, ny) of the blocking hits."""
    if s.dead:
        return s
    # 1. held keys
    if inp.right or inp.left:
        sign = 1.0 if inp.right else -1.0
        if inp.run:
            s.max_vx, s.ax = RUN_SPEED * sign, ACCEL_RUN * sign
        else:
            s.max_vx, s.ax = WALK_SPEED * sign, ACCEL_WALK * sign
        s.idle = False
    else:
        s.idle = True
    # 2. events
    if inp.jump and not s.jump_held:
        s.idle = False      # the state is JUMP this step
        if s.on_platform:
            s.vy = -JUMP_RUN_SPEED if abs(s.vx) >= RUN_SPEED - 0.0001 else -JUMP_SPEED
    elif not inp.jump and s.jump_held:
        s.idle = False      # RELEASE_JUMP
        if s.vy < 0:
            s.vy += JUMP_SPEED / 2
    s.jump_held = inp.jump
    # 3. tick
    s.vy += GRAVITY * DT
    s.vx += s.ax * DT
    if s.vx != 0 and s.idle:
        d = abs(s.ax) * DECEL
        if s.vx > 0:
            s.vx -= d
            if s.vx < 0:
                s.vx, s.ax = 0.0, 0.0
        else:
            s.vx += d
            if s.vx > 0:
                s.vx, s.ax = 0.0, 0.0
    if abs(s.vx) > abs(s.max_vx):
        s.vx = s.max_vx
    s.on_platform = False
    if world.level.kill_y is not None and s.y > world.level.kill_y:
        s.dead = True
        return s
    _move_and_collide(world, s, hits)
    return s


def _move_and_collide(world, s, hits):
    dx, dy = s.vx * DT, s.vy * DT
    ml, mt, mr, mb = world.player_box(s.x, s.y)
    candidates = world.nearby(min(ml, ml + dx) - 1, min(mt, mt + dy) - 1, max(mr, mr + dx) + 1, max(mb, mb + dy) + 1)
    events = []
    for box in candidates:
        t, nx, ny = swept(ml, mt, mr, mb, dx, dy, box)
        if 0.0 <= t <= 1.0 and (box.kind != "oneway" or (nx == 0 and ny == -1)):
            events.append([t, nx, ny, box, False])
    if not events:
        s.x += dx
        s.y += dy
        return
    events.sort(key=lambda e: e[0])

    def nearest(fx, fy):
        ix = iy = None
        mx = my = 1.0
        for i, e in enumerate(events):
            if e[4]:
                continue
            if e[0] < mx and e[1] != 0 and fx:
                mx, ix = e[0], i
            if e[0] < my and e[2] != 0 and fy:
                my, iy = e[0], i
        return ix, iy

    def hit(e):
        if hits is not None:
            hits.append((e[3], e[1], e[2]))
        if e[2] != 0:
            s.vy = 0.0
            if e[2] < 0:
                s.on_platform = True
        if e[1] != 0:
            s.vx = 0.0

    def resweep(i):
        events[i][4] = True
        bl, bt, br, bb = world.player_box(s.x, s.y)
        t, nx, ny = swept(bl, bt, br, bb, s.vx * DT, s.vy * DT, events[i][3])
        events.append([t, nx, ny, events[i][3], False])

    cx, cy = nearest(True, True)
    x, y = s.x, s.y
    if cx is not None and cy is not None:
        if events[cy][0] < events[cx][0]:
            y += events[cy][0] * dy + events[cy][2] * PUSH
            s.x, s.y = x, y
            hit(events[cy])
            resweep(cx)
            cx2, _ = nearest(True, False)
            if cx2 is not None:
                x += events[cx2][0] * dx + events[cx2][1] * PUSH
                hit(events[cx2])
            else:
                x += dx
        else:
            x += events[cx][0] * dx + events[cx][1] * PUSH
            s.x, s.y = x, y
            hit(events[cx])
            resweep(cy)
            _, cy2 = nearest(False, True)
            if cy2 is not None:
                y += events[cy2][0] * dy + events[cy2][2] * PUSH
                hit(events[cy2])
            else:
                y += dy
    elif cx is not None:
        x += events[cx][0] * dx + events[cx][1] * PUSH
        y += dy
        hit(events[cx])
    elif cy is not None:
        x += dx
        y += events[cy][0] * dy + events[cy][2] * PUSH
        hit(events[cy])
    else:
        x += dx
        y += dy
    s.x, s.y = x, y
