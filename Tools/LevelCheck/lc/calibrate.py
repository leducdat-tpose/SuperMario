"""Checks the movement model against the game: for every frame of the regression runs
(Saved/Automation/<test>.state and .rep, written by run_tests.py), one simulated step from the
logged state of the previous frame, with that frame's keys, must give the logged state.

Frames the model does not cover are skipped: another scene, another power form, a frame where an
automation action ran (teleport, setlevel...), or the player near an enemy, an item or a moving block
(their hits change the speed: stomps, bumps, power-ups). A multi-step check then runs the model
freely over stretches of plain movement and reports the largest drift.
"""

import os
import re

from . import physics
from .level import centred

KEY_LEFT, KEY_RIGHT, KEY_JUMP, KEY_RUN = 203, 205, 31, 30
LINE = re.compile(r"^(\d+) s=(-?\d+) p=([-\d.]+),([-\d.]+) v=([-\d.]+),([-\d.]+) st=(-?\d+) lv=(\d+) g=(\d)")


def read_states(path):
    states = {}
    with open(path, encoding="latin-1") as f:
        for line in f:
            m = LINE.match(line)
            if m:
                n = int(m.group(1))
                states[n] = dict(scene=int(m.group(2)), x=float(m.group(3)), y=float(m.group(4)),
                                 vx=float(m.group(5)), vy=float(m.group(6)), st=int(m.group(7)),
                                 lv=int(m.group(8)), g=m.group(9) == "1")
    return states


def read_replay(path):
    frames = {}
    with open(path, encoding="latin-1") as f:
        for line in f:
            parts = line.split()
            if len(parts) < 3 or not parts[0].isdigit():
                continue
            down, action = set(), False
            for p in parts[2:]:
                if p.startswith("D:") and p != "D:!":
                    down = {int(c) for c in p[2:].split(",") if c}
                if p.startswith("A:"):
                    action = True
            frames[int(parts[0])] = (down, action)
    return frames


def to_input(down):
    return physics.Input(left=KEY_LEFT in down, right=KEY_RIGHT in down, run=KEY_RUN in down, jump=KEY_JUMP in down)


def dynamic_boxes(level):
    """Things that move or react: the model has no answer for frames next to them."""
    boxes = [centred(x, y, 48, 48, "enemy") for _, x, y in level.enemies]
    boxes += [b for b in level.bumpables]
    return boxes


def near_dynamic(world, dyn, x, y, margin=40):
    l, t, r, b = world.player_box(x, y)
    for box in dyn:
        if box.l - margin < r and l < box.r + margin and box.t - margin < b and t < box.b + margin:
            return True
    return False


def run(level, scene_id, out_dir, form="small", tolerance=0.01, verbose=False):
    world = physics.World(level, form)
    dyn = dynamic_boxes(level)
    level_of_form = {"small": 1, "big": 2}[form]
    total = matched = 0
    worst = []
    for name in sorted(os.listdir(out_dir)):
        if not name.endswith(".rep"):
            continue
        test = name[:-4]
        state_path = os.path.join(out_dir, test + ".state")
        if not os.path.exists(state_path):
            continue
        states = read_states(state_path)
        replay = read_replay(os.path.join(out_dir, name))
        ax = max_vx = 0.0     # what the game keeps from the last held direction
        for n in sorted(states):
            cur, prev = states[n], states.get(n - 1)
            keys = replay.get(n)
            prev_keys = replay.get(n - 1, (set(), False))[0]
            ax_before, max_before = ax, max_vx
            if keys is not None:
                inp = to_input(keys[0])
                if inp.left or inp.right:
                    sign = 1.0 if inp.right else -1.0
                    max_vx = (physics.RUN_SPEED if inp.run else physics.WALK_SPEED) * sign
                    ax = (physics.ACCEL_RUN if inp.run else physics.ACCEL_WALK) * sign
            if prev is None or keys is None or keys[1] or replay.get(n - 1, (None, True))[1]:
                continue
            if cur["scene"] != scene_id or prev["scene"] != scene_id:
                continue
            if cur["lv"] != level_of_form or prev["lv"] != level_of_form or prev["st"] == -10 or cur["st"] == -10:
                continue
            if near_dynamic(world, dyn, prev["x"], prev["y"]):
                continue
            # Paused (the world did not tick) or just transformed (the box changed size).
            if (cur["x"], cur["y"], cur["vx"], cur["vy"]) == (prev["x"], prev["y"], prev["vx"], prev["vy"]) and (prev["vx"] or prev["vy"]):
                continue
            if any(states.get(k, cur)["lv"] != cur["lv"] for k in range(n - 90, n)):
                continue
            # The state before this step: the logged one, plus what the log does not show.
            s = physics.State(prev["x"], prev["y"], prev["vx"], prev["vy"], ax_before, max_before, True, prev["g"], KEY_JUMP in prev_keys)
            physics.step(world, s, to_input(keys[0]))
            if s.ax == 0.0:
                ax = 0.0      # stopped by the idle deceleration: the game drops the acceleration too
            err = max(abs(s.x - cur["x"]), abs(s.y - cur["y"]))
            total += 1
            if err <= tolerance:
                matched += 1
            else:
                worst.append((err, test, n, (prev["x"], prev["y"], prev["vx"], prev["vy"]), (cur["x"], cur["y"], cur["vx"], cur["vy"]), (s.x, s.y, s.vx, s.vy)))
    worst.sort(reverse=True)
    return total, matched, worst
