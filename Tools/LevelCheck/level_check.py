"""Level checker: can a level be played to the end, and what can the player reach?

    python Tools/LevelCheck/level_check.py SuperMario/scene01.txt             # report + picture
    python Tools/LevelCheck/level_check.py SuperMario/scene01.txt --verify    # + play the path in the game
    python Tools/LevelCheck/level_check.py --calibrate                        # model vs the regression runs

1. The movement model (lc/physics.py, ported from the game) explores every standing position the
   player can reach from the start (lc/search.py): coins touched, boxes hit from below, the goal.
2. A path to the goal (no box bumped on the way) is searched with A*.
3. --verify plays that path in the game through automation (keys injected, enemies removed) and
   reads the state log: the level passes when the player touches the goal without dying.
4. --calibrate replays the model step by step against the logs of Tools/Automation/run_tests.py
   (run it first): the share of steps it predicts to 0.01 px says how far the model can be trusted.

Not modelled yet: enemies, power-ups, the tail (flight), sitting and pipes, moving platforms. So
a "reachable" report is about the geometry for the small form, and the path is the proof that matters.
Writes Saved/LevelCheck/<scene>.png (reachable standing spots, coins, boxes, goal) and <scene>.txt.
"""

import argparse
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lc import calibrate, game, level as levelmod, physics, search  # noqa: E402

ROOT = game.ROOT
OUT = os.path.join(ROOT, "Saved", "LevelCheck")
HEADER = os.path.join(ROOT, "SuperMario", "Source", "Game", "Player", "PlayerCharacter.h")


def scene_id_of(scene_path):
    """The level's id in the game file's [SCENES] (mario-sample.txt)."""
    game_file = os.path.join(os.path.dirname(os.path.abspath(scene_path)), "mario-sample.txt")
    name = os.path.basename(scene_path)
    if os.path.exists(game_file):
        for line in open(game_file, encoding="latin-1"):
            parts = line.split()
            if len(parts) >= 2 and parts[1] == name and parts[0].isdigit():
                return int(parts[0])
    return None


def draw(lv, coverage, path_states, out_png):
    from PIL import Image, ImageDraw
    img = Image.new("RGB", (int(lv.width), int(lv.height)), (24, 24, 32))
    d = ImageDraw.Draw(img)
    for b in lv.solids:
        d.rectangle([b.l, b.t, b.r - 1, b.b - 1], fill=(90, 90, 100) if b.kind == "solid" else (60, 80, 130))
    for i, b in enumerate(lv.bumpables):
        d.rectangle([b.l, b.t, b.r - 1, b.b - 1], outline=(80, 200, 255) if i in coverage.bumped else (255, 80, 80))
    for (kx, ky, _), s in coverage.stands.items():
        feet = s.y + 6
        d.line([(s.x - 2, feet - 1), (s.x + 2, feet - 1)], fill=(60, 230, 90), width=2)
    for x, y in path_states:
        d.point((x, y), fill=(255, 255, 255))
    for i, c in enumerate(lv.coins):
        d.rectangle([c.l, c.t, c.r - 1, c.b - 1], outline=(255, 220, 0) if i in coverage.coins else (255, 60, 60))
    if lv.goal is not None:
        g = lv.goal
        d.rectangle([g.l - 2, g.t - 2, g.r + 1, g.b + 1], outline=(255, 0, 255), width=2)
    if lv.start:
        d.ellipse([lv.start[0] - 3, lv.start[1] - 3, lv.start[0] + 3, lv.start[1] + 3], outline=(255, 255, 255))
    img.save(out_png)


def check(args):
    physics.read_constants(HEADER)
    lv = levelmod.load(args.scene)
    if lv.start is None:
        print("no Player in [OBJECTS]")
        return 2
    world = physics.World(lv, args.form)
    start = physics.State(*lv.start)
    name = os.path.splitext(os.path.basename(args.scene))[0]
    os.makedirs(OUT, exist_ok=True)
    report = []

    t = time.time()
    path = search.explore(world, start, max_nodes=args.max_nodes, for_path=True)
    report.append("path to the goal: %s (%d positions searched, %.1fs)" % (
        "%d frames (%.1f s)" % (path.goal_frames, path.goal_frames * 0.016) if path.goal_path else "NOT FOUND",
        path.expanded, time.time() - t))

    t = time.time()
    cov = search.explore(world, start, max_nodes=args.max_nodes, for_path=False)
    report.append("reachable standing positions: %d (%.1fs%s)" % (
        len(cov.stands), time.time() - t, ", search cut at --max-nodes" if cov.expanded >= args.max_nodes else ""))
    report.append("coins reachable: %d / %d" % (len(cov.coins), len(lv.coins)))
    for i, c in enumerate(lv.coins):
        if i not in cov.coins:
            report.append("  coin not reached at (%.0f, %.0f)" % ((c.l + c.r) / 2, (c.t + c.b) / 2))
    report.append("boxes hit from below: %d / %d" % (len(cov.bumped), len(lv.bumpables)))
    for i, b in enumerate(lv.bumpables):
        if i not in cov.bumped and b.name.startswith("LuckyBox"):
            report.append("  %s not hit at (%.0f, %.0f)" % (b.name, (b.l + b.r) / 2, (b.t + b.b) / 2))
    if lv.pipes:
        report.append("pipes: %d, not modelled (entering one needs the big form sitting)" % len(lv.pipes))
    if lv.enemies:
        report.append("enemies: %d, not modelled" % len(lv.enemies))

    path_points = []
    if path.goal_path:
        s = start.copy()
        for inp in path.goal_path:
            physics.step(world, s, inp)
            path_points.append((s.x, s.y))
    png = os.path.join(OUT, name + ".png")
    draw(lv, cov, path_points, png)
    report.append("picture: %s (grey: solid, blue: one-way platforms, green: standing spots, white: the path, yellow / red: coins reached / not, "
                  "blue / red outline: boxes hit / not, magenta: goal)" % os.path.relpath(png, ROOT))

    passed = path.goal_path is not None
    if args.verify and path.goal_path:
        scene_id = scene_id_of(args.scene)
        text = game.script_for(path.goal_path, args.scene)
        code, script, state, log = game.run_script(text, OUT, name + "_path", args.config)
        ok, message = game.judge(lv, state, log, scene_id, {"small": 1, "big": 2}[args.form])
        report.append("in the game: %s - %s (script %s)" % ("PASS" if ok else "FAIL", message, os.path.relpath(script, ROOT)))
        passed = passed and ok and code == 0
    with open(os.path.join(OUT, name + ".txt"), "w") as f:
        f.write("\n".join(report) + "\n")
    print("\n".join(report))
    return 0 if passed else 1


def run_calibration(args):
    physics.read_constants(HEADER)
    lv = levelmod.load(args.scene)
    total, matched, worst = calibrate.run(lv, scene_id_of(args.scene), os.path.join(ROOT, "Saved", "Automation", "tests"), args.form)
    if total == 0:
        print("no frames to compare: run Tools/Automation/run_tests.py first")
        return 1
    print("steps compared: %d, predicted to 0.01 px: %d (%.1f%%)" % (total, matched, 100.0 * matched / total))
    for err, test, n, prev, cur, sim in worst[:args.show]:
        print("  %.3f px  %s frame %d  game %s  model %s" % (err, test, n, tuple(round(v, 3) for v in cur), tuple(round(v, 3) for v in sim)))
    return 0 if matched >= 0.95 * total else 1


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("scene", nargs="?", default=os.path.join(ROOT, "SuperMario", "scene01.txt"))
    p.add_argument("--form", choices=sorted(physics.FORMS), default="small")
    p.add_argument("--verify", action="store_true", help="play the path in the game")
    p.add_argument("--calibrate", action="store_true", help="compare the model with the regression logs")
    p.add_argument("--max-nodes", type=int, default=40000)
    p.add_argument("--config", default="Debug")
    p.add_argument("--show", type=int, default=10)
    args = p.parse_args()
    return run_calibration(args) if args.calibrate else check(args)


if __name__ == "__main__":
    sys.exit(main())
