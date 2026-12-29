"""Runs a found path in the game itself (automation, no real keyboard) and reads the result back.

The path becomes a script: the same start as the regression scripts (title, world map, level 1),
then "clearenemies" (the model has no enemies), a wait until the player stands, then one press /
release per key change of the path and waits in between, and "expect_coverage
Mario.RandomGadget". The run passes when the game itself reports the goal collected (the coverage
line of its log, not a box test on logged positions), with no death and no change of form before it.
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
expect_coverage Mario.RandomGadget"""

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
    out_dir = os.path.abspath(out_dir)     # the game runs in SuperMario/
    os.makedirs(out_dir, exist_ok=True)
    script = os.path.join(out_dir, name + ".txt")
    state = os.path.join(out_dir, name + ".state")
    log = os.path.join(out_dir, name + ".log")
    with open(script, "w", newline="\n") as f:
        f.write(script_text)
    code = subprocess.run([find_exe(config), "--script", script, "--statelog", state, "--log", log, "--hidden"],
                          cwd=GAME_DIR, timeout=timeout).returncode
    return code, script, state, log


def judge(level, state_path, log_path, scene_id, form_level=1):
    """(passed, message): the game reported the goal collected, no death and no change of form."""
    states = read_states(state_path)
    log = open(log_path, encoding="latin-1").read() if os.path.exists(log_path) else ""
    collected = re.search(r"\[COVERAGE\] Mario\.RandomGadget (\d+)", log)
    first = None
    for n in sorted(states):
        s = states[n]
        if s["scene"] != scene_id:
            continue
        if first is None:
            first = n
        if s["st"] == -10:
            return False, "the player died at frame %d (%.1f, %.1f)" % (n, s["x"], s["y"])
        if s["lv"] != form_level and n > first:
            return False, "the form changed at frame %d (level %d): the model does not cover it" % (n, s["lv"])
    if collected and int(collected.group(1)) > 0:
        return True, "the game collected the goal (coverage Mario.RandomGadget %s)" % collected.group(1)
    inside = [states[n] for n in sorted(states) if states[n]["scene"] == scene_id]
    where = "(%.1f, %.1f)" % (inside[-1]["x"], inside[-1]["y"]) if inside else "?"
    errors = "; ".join(l.strip() for l in log.splitlines() if "[ERROR]" in l)
    return False, "the goal was not collected; last position in the level %s %s" % (where, errors)
