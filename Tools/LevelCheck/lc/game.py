"""Runs a found path in the game itself (automation, no real keyboard) and reads the result back.

The path becomes a script: the same start as the regression scripts (title, world map, level 1),
then "clearenemies" (the model has no enemies), a wait until the player stands, then one press /
release per key change of the path and waits in between. The game writes a state log; the run
passes when the player touches the goal box and the level ends without a death.
"""

import os
import re
import subprocess

from .calibrate import read_states

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
GAME_DIR = os.path.join(ROOT, "SuperMario")

# The regression scripts' way into level 1 (Tools/Automation/*.txt).
PRELUDE = """wait 60
hold W 2            # title -> world map
wait 90
hold RIGHT 2
wait 20
hold UP 2
wait 20
hold S 2            # enter level 1
wait 2
clearenemies
wait {settle}
"""

KEYS = (("left", "LEFT"), ("right", "RIGHT"), ("run", "A"), ("jump", "S"))


def script_for(path, settle_frames=60, tail_frames=420):
    lines = [PRELUDE.format(settle=settle_frames)]
    held = {name: False for name, _ in KEYS}
    run_length = 0
    for inp in path:
        changes = []
        for name, key in KEYS:
            want = getattr(inp, name)
            if want != held[name]:
                changes.append(("press " if want else "release ") + key)
                held[name] = want
        if changes and run_length:
            lines.append("wait %d" % run_length)
            run_length = 0
        lines.extend(changes)
        run_length += 1
    if run_length:
        lines.append("wait %d" % run_length)
    for name, key in KEYS:
        if held[name]:
            lines.append("release " + key)
    lines.append("wait %d" % tail_frames)
    lines.append("quit")
    return "\n".join(lines) + "\n"


def find_exe(config="Debug"):
    return os.path.join(ROOT, "x64", config, "SuperMario.exe")


def run_script(script_text, out_dir, name, config="Debug", timeout=300):
    os.makedirs(out_dir, exist_ok=True)
    script = os.path.join(out_dir, name + ".txt")
    state = os.path.join(out_dir, name + ".state")
    log = os.path.join(out_dir, name + ".log")
    with open(script, "w", newline="\n") as f:
        f.write(script_text)
    code = subprocess.run([find_exe(config), "--script", script, "--statelog", state, "--log", log, "--hidden"],
                          cwd=GAME_DIR, timeout=timeout).returncode
    return code, script, state, log


def judge(level, state_path, log_path, scene_id, form_size=(13, 12)):
    """(passed, message): the goal touched in the level, and no death before it."""
    states = read_states(state_path)
    w, h = form_size
    g = level.goal
    lives = None
    for n in sorted(states):
        s = states[n]
        if s["scene"] != scene_id:
            continue
        if s["st"] == -10:
            return False, "the player died at frame %d (%.1f, %.1f)" % (n, s["x"], s["y"])
        l, t = s["x"] - w // 2, s["y"] - h // 2
        if g is not None and g.l <= l + w and l <= g.r and g.t <= t + h and t <= g.b:
            return True, "goal touched at frame %d (%.1f, %.1f)" % (n, s["x"], s["y"])
    last = states[max(states)] if states else None
    where = "(%.1f, %.1f)" % (last["x"], last["y"]) if last and "x" in last else "?"
    errors = ""
    if os.path.exists(log_path):
        errors = "; ".join(l.strip() for l in open(log_path, encoding="latin-1") if "[ERROR]" in l)
    return False, "the goal was not reached; last position %s %s" % (where, errors)
