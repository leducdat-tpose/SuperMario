"""Regression tests for SuperMario.

For every script in Tools/Automation/*.txt:
  1. run it with --record and --statelog,
  2. replay the recording with --statelog; the two state logs must be identical,
  3. compare the state log with Tools/Automation/golden/<name>.state and report the first frame
     that differs.

It also runs the engine self-tests (SuperMario.exe --selftest).

Usage (from the repository root):
  python Tools/Automation/run_tests.py                 # run all tests (Debug build)
  python Tools/Automation/run_tests.py tail_attack     # only some scripts
  python Tools/Automation/run_tests.py --update        # accept the current results as golden
  python Tools/Automation/run_tests.py --config Release --twice   # also run each script twice
  python Tools/Automation/run_tests.py --verbose       # dump every object at the first difference
Exit code 0 when everything passes.
"""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GAME_DIR = ROOT / "SuperMario"          # the game loads its assets relative to this folder
SCRIPTS = ROOT / "Tools" / "Automation"
GOLDEN = SCRIPTS / "golden"
OUT = ROOT / "Saved" / "Automation" / "tests"


# Game windows stay hidden (--hidden) unless --show is given.
SHOW_WINDOWS = False


def run_game(exe, args, timeout):
    if not SHOW_WINDOWS and "--selftest" not in args:
        args = args + ["--hidden"]
    result = subprocess.run([str(exe)] + args, cwd=GAME_DIR, timeout=timeout)
    return result.returncode


def frame_lines(path):
    """Frame lines of a state log (object lines of a full log are ignored for comparisons)."""
    if not path.exists():
        return []
    return [line for line in path.read_text().splitlines() if not line.startswith("  o ")]


def first_difference(a_lines, b_lines):
    """Index of the first differing line, or None when equal."""
    for i, (a, b) in enumerate(zip(a_lines, b_lines)):
        if a != b:
            return i
    if len(a_lines) != len(b_lines):
        return min(len(a_lines), len(b_lines))
    return None


def describe(a_lines, b_lines, index, a_name, b_name):
    a = a_lines[index] if index < len(a_lines) else "<missing>"
    b = b_lines[index] if index < len(b_lines) else "<missing>"
    return f"first difference at line {index + 1}\n      {a_name}: {a}\n      {b_name}: {b}"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("names", nargs="*", help="script names without .txt (default: all)")
    parser.add_argument("--update", action="store_true", help="write the results as the new golden logs")
    parser.add_argument("--config", default="Debug", choices=["Debug", "Release"])
    parser.add_argument("--timeout", type=int, default=180)
    parser.add_argument("--show", action="store_true", help="show the game windows (default: hidden, --hidden)")
    parser.add_argument("--twice", action="store_true",
                        help="run each script a second time; the logs must match (catches uninitialised state)")
    parser.add_argument("--verbose", action="store_true",
                        help="write full per-object state logs and show the objects that differ")
    options = parser.parse_args()

    global SHOW_WINDOWS
    SHOW_WINDOWS = options.show
    exe = ROOT / "x64" / options.config / "SuperMario.exe"
    if not exe.exists():
        print(f"missing {exe}; build the solution first")
        return 2

    scripts = sorted(SCRIPTS.glob("*.txt"))
    if options.names:
        scripts = [s for s in scripts if s.stem in options.names]
    OUT.mkdir(parents=True, exist_ok=True)
    GOLDEN.mkdir(parents=True, exist_ok=True)

    failures = 0
    if not options.names or "selftest" in options.names:
        log = OUT / "selftest.log"
        code = run_game(exe, ["--selftest", "--log", str(log)], options.timeout)
        results = [l for l in log.read_text().splitlines() if l.startswith(("PASS", "FAIL"))] if log.exists() else []
        summary = "; ".join(results) if results else "no log"
        print(f"{'PASS' if code == 0 else 'FAIL':7} selftest ({summary})")
        if code != 0:
            failures += 1
            for line in log.read_text().splitlines() if log.exists() else []:
                if line.startswith("FAIL ") or line.startswith("  "):
                    print("    " + line)

    for script in scripts:
        name = script.stem
        state = OUT / f"{name}.state"
        replay = OUT / f"{name}.rep"
        replay_state = OUT / f"{name}.replay.state"
        problems = []

        state_flag = "--statelog-full" if options.verbose else "--statelog"
        code = run_game(exe, ["--script", str(script), "--record", str(replay), state_flag, str(state),
                              "--log", str(OUT / f"{name}.log")], options.timeout)
        if code != 0:
            problems.append(f"script run exited with {code}")
        code = run_game(exe, ["--replay", str(replay), state_flag, str(replay_state),
                              "--log", str(OUT / f"{name}.replay.log")], options.timeout)
        if code != 0:
            problems.append(f"replay run exited with {code}")

        lines = frame_lines(state)
        replay_lines = frame_lines(replay_state)
        log_text = (OUT / f"{name}.log").read_text() if (OUT / f"{name}.log").exists() else ""
        if "[ERROR]" in log_text:
            problems.append("script log has errors: " + "; ".join(l for l in log_text.splitlines() if "[ERROR]" in l))

        index = first_difference(lines, replay_lines)
        if index is not None:
            problems.append("replay differs from the script run, " + describe(lines, replay_lines, index, "script", "replay"))

        if options.twice:
            second = OUT / f"{name}.second.state"
            run_game(exe, ["--script", str(script), state_flag, str(second),
                           "--log", str(OUT / f"{name}.second.log")], options.timeout)
            second_lines = frame_lines(second)
            index = first_difference(lines, second_lines)
            if index is not None:
                problems.append("second run differs, " + describe(lines, second_lines, index, "first", "second"))

        if options.verbose and problems:
            problems.append("per-object logs: " + str(state.relative_to(ROOT)))

        golden = GOLDEN / f"{name}.state"
        if options.update:
            golden.write_text("\n".join(lines) + "\n")
        elif not golden.exists():
            problems.append(f"no golden log (run with --update to create {golden.relative_to(ROOT)})")
        else:
            golden_lines = frame_lines(golden)
            index = first_difference(golden_lines, lines)
            if index is not None:
                problems.append("differs from golden, " + describe(golden_lines, lines, index, "golden", "now"))

        status = "PASS" if not problems else "FAIL"
        if options.update and not problems:
            status = "UPDATED"
        print(f"{status:7} {name} ({len(lines)} frames)")
        for problem in problems:
            print("    " + problem)
        failures += bool(problems)

    # Coverage points declared in the code but expected by no script: candidates for new scripts.
    import re
    declared = set()
    for source in (ROOT / "SuperMario" / "Source").rglob("*.cpp"):
        declared.update(re.findall(r'COVERAGE\("([^"]+)"\)', source.read_text(errors="ignore")))
    expected = set()
    for script in SCRIPTS.glob("*.txt"):
        for line in script.read_text().splitlines():
            parts = line.split("#")[0].split()
            if parts[:1] == ["expect_coverage"]:
                expected.update(parts[1:])
    unexpected = sorted(declared - expected)
    if unexpected:
        print(f"\ncoverage points no script expects ({len(unexpected)}/{len(declared)}): " + ", ".join(unexpected))

    total = len(scripts) + (0 if options.names and "selftest" not in options.names else 1)
    print(f"\n{total - failures}/{total} passed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
