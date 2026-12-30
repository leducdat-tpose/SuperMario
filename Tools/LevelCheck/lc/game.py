"""Runs a found path in the game itself (automation, no real keyboard) and reads the result back.

The path becomes a script: the same start as the regression scripts (title, then the world map),
the world map route to the level (found from its [PATHOVERWORLD] nodes), then "clearenemies" (the model has no enemies), a wait until the player stands, then one press /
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

# The regression scripts' start: the title, then the world map (Tools/Automation/*.txt).
TITLE = """wait 60
hold W 2            # title -> world map
wait 90"""
ENTER = """hold S 2            # enter the level
wait 2
clearenemies
wait {settle}
expect_coverage Mario.RandomGadget"""
DIRECTION_KEYS = ("UP", "DOWN", "RIGHT", "LEFT")     # the order of a node's fields


def _sections(path):
    section = None
    for raw in open(path, encoding="latin-1"):
        line = raw.split("#", 1)[0].strip()
        if line.startswith("["):
            section = line
        elif line:
            yield section, line.split()


def world_map_route(scene_path):
    """The keys that walk the world map from its first node to the node that opens this level."""
    scenes = {n[2]: n[1] for sec, n in _sections(os.path.join(GAME_DIR, "mario-sample.txt"))
              if sec == "[SCENES]" and len(n) >= 3}
    level = next((name for name, f in scenes.items() if f == os.path.basename(scene_path)), None)
    if level is None or "WorldMap" not in scenes:
        raise SystemExit("%s is not a level of mario-sample.txt" % scene_path)
    # By the node's id field, as ULevel::GetCurrentPath; a move adds its offset to the current id.
    nodes = {int(n[0]): ([int(v) for v in n[3:7]], n[7]) for sec, n in _sections(os.path.join(GAME_DIR, scenes["WorldMap"]))
             if sec == "[PATHOVERWORLD]" and len(n) >= 8}
    seen, queue = {0: []}, [0]
    while queue:
        i = queue.pop(0)
        if nodes[i][1] == level:
            return seen[i]
        for key, step in zip(DIRECTION_KEYS, nodes[i][0]):
            j = i + step
            if step and j in nodes and j not in seen:
                seen[j] = seen[i] + [key]
                queue.append(j)
    raise SystemExit("no world map route to %s" % level)


def prelude(scene_path, settle_frames=60):
    lines = [TITLE]
    for key in world_map_route(scene_path):
        lines += ["hold %s 2" % key, "wait 20"]
    lines.append(ENTER.format(settle=settle_frames))
    return "\n".join(lines)


KEYS = (("left", "LEFT"), ("right", "RIGHT"), ("run", "A"), ("jump", "S"))


def script_for(path, scene_path, settle_frames=60, tail_frames=420):
    lines = [prelude(scene_path, settle_frames)]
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
