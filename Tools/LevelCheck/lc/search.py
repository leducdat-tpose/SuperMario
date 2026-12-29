"""Where the player can go: a search over standing positions with the movement model.

From every standing position the search tries a fixed set of moves (walk or run a few steps,
jump with the button held for a short, medium or long time, straight up, left or right, the
direction kept in the air) and follows each one step by step until the player stands again (or
falls out of the level). Standing positions are merged by x (2 px), y and speed (0.02 px/ms), so the
search ends. Every step taken is kept, so a path can be turned into the exact keys of a replay.

What is recorded along the way: standing positions, coins touched, boxes hit from below, the goal.
For a path to the goal the moves that bump a box are left out (a box can release a power-up that
changes the player's size), and enemies are not modelled at all.
"""

import heapq

from . import physics
from .physics import Input

MAX_FRAMES = 180


def moves():
    out = []
    for d in (-1, 0, 1):
        for run in ((False, True) if d else (False,)):
            held = Input(left=d < 0, right=d > 0, run=run)
            if d:
                out.append(("walk", held, 8, 0))
            for hold in (1, 10, 30):
                out.append(("jump", held, 0, hold))
    return out


MOVES = moves()


def key_of(s, coarse=False):
    if coarse:
        return (int(round(s.x / 4.0)), round(s.y), int(round(s.vx / 0.05)))
    return (int(round(s.x / 2.0)), round(s.y, 1), int(round(s.vx / 0.02)))


class Result:
    def __init__(self):
        self.stands = {}          # key -> State
        self.coins = set()        # indexes into level.coins
        self.bumped = set()       # indexes into level.bumpables
        self.goal_frames = None
        self.goal_path = None     # list of Input (one per step) from the start
        self.expanded = 0


def run_move(world, s, move, on_frame):
    """Follows one move; returns (end state, inputs) or None if the player died or never stood."""
    kind, held, walk, hold = move
    inputs = []
    s = s.copy()
    airborne = False
    for f in range(MAX_FRAMES):
        if kind == "walk":
            inp = Input(held.left, held.right, held.run, False)
        else:
            inp = Input(held.left, held.right, held.run, f < hold)
        hits = []
        physics.step(world, s, inp, hits)
        inputs.append(inp)
        if s.dead:
            return None
        if not on_frame(s, hits):
            return None
        if not s.on_platform:
            airborne = True
        elif kind == "walk" and f + 1 >= walk:
            return s, inputs
        elif kind == "jump" and airborne and f >= hold:
            return s, inputs
    return None


def explore(world, start, max_nodes=200000, for_path=False):
    """Best-first over standing positions by frames from the start. for_path: moves that bump a
    box are not taken (the path to the goal must not depend on what a box releases)."""
    coarse = not for_path
    level = world.level
    res = Result()
    s = start.copy()
    settle = []
    for _ in range(MAX_FRAMES):
        physics.step(world, s, Input())
        settle.append(Input())
        if s.on_platform:
            break
    parents = [(None, settle)]          # node id -> (parent id, inputs from the parent)
    def h(st):
        # A* for the path: frames to run to the goal's x at full speed (never more than needed).
        if not for_path or level.goal is None:
            return 0
        g = level.goal
        dist = max(0.0, g.l - (st.x + world.w), st.x - g.r)
        return dist / (physics.RUN_SPEED * physics.DT)

    queue = [(len(settle) + h(s), len(settle), 0, s)]
    best = {key_of(s, coarse): len(settle)}
    goal = None
    while queue and res.expanded < max_nodes:
        _, frames, nid, node = heapq.heappop(queue)
        k = key_of(node, coarse)
        if best.get(k, 1 << 30) < frames:
            continue
        res.stands[k] = node
        res.expanded += 1
        for move in MOVES:
            touched = {"bump": False, "goal": False}

            def on_frame(st, hits):
                l, t, r, b = world.player_box(st.x, st.y)
                for i, c in enumerate(level.coins):
                    if i not in res.coins and c.l < r and l < c.r and c.t < b and t < c.b:
                        res.coins.add(i)
                g = level.goal
                if g is not None and g.l <= r and l <= g.r and g.t <= b and t <= g.b:
                    touched["goal"] = True
                for box, nx, ny in hits:
                    if ny > 0 and box.name in BUMP_NAMES:
                        touched["bump"] = True
                        for i, bb in enumerate(level.bumpables):
                            if bb is box:
                                res.bumped.add(i)
                return not touched["goal"]

            out = run_move(world, node, move, on_frame)
            if for_path and touched["bump"]:
                continue
            if touched["goal"]:
                inputs = _inputs_until_goal(world, node, move)
                if res.goal_frames is None or frames + len(inputs) < res.goal_frames:
                    res.goal_frames = frames + len(inputs)
                    goal = (nid, inputs)
                continue
            if out is None:
                continue
            end, inputs = out
            nk = key_of(end, coarse)
            nf = frames + len(inputs)
            if nf < best.get(nk, 1 << 30):
                best[nk] = nf
                parents.append((nid, inputs))
                heapq.heappush(queue, (nf + h(end), nf, len(parents) - 1, end))
        if for_path and goal is not None:
            break       # A*: the first path found is the one to replay (short, not proven shortest)
    if goal is not None:
        chain = [goal[1]]
        nid = goal[0]
        while nid is not None:
            parent, inputs = parents[nid]
            chain.append(inputs)
            nid = parent
        res.goal_path = [inp for part in reversed(chain) for inp in part]
    return res


BUMP_NAMES = ("LuckyBox", "LuckyBoxMushroom", "Brick", "GoldBrick")


def _inputs_until_goal(world, s, move):
    g = world.level.goal
    found = []
    kind, held, walk, hold = move
    s = s.copy()
    for f in range(MAX_FRAMES):
        inp = Input(held.left, held.right, held.run, (kind == "jump" and f < hold))
        physics.step(world, s, inp)
        found.append(inp)
        l, t, r, b = world.player_box(s.x, s.y)
        if g.l <= r and l <= g.r and g.t <= b and t <= g.b:
            break
    return found
