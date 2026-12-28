"""Animation pipeline: sprite sheets -> named flipbooks the game loads by name.

Commands (run from the repository root; paths default to this repo's layout):

  slice SHEET [--bg R,G,B] [--min N] [--out DIR]
      Finds the frames of a sprite sheet (connected areas that are not background: transparent
      pixels, or the colour --bg), writes DIR/<sheet>.rects.json and a numbered preview PNG to pick
      frames from.

  import-legacy [--game FILE] [--scenes FILE...] [--source DIR] [--out DIR]
      One-time conversion of the hand-written asset files (goomba.txt: [SPRITES] id l t r b texture,
      [ANIMATIONS] id sprite ms ...) into one source file per character,
      Content/Source/Characters/<Name>.anim.json. Animation names come from the ID_ANI_* /
      *_ANI_* macros in the C++ sources (ID_ANI_GOOMBA_WALKING -> Goomba/Walking).

  build [--src DIR] [--out DIR] [--previews DIR]
      Checks the source files (rects inside the texture, frames not empty, names unique) and writes
      Content/Flipbooks/<Name>/: Sprites.json (every sprite with its legacy id), <Anim>.flipbook
      (frames: texture, rect, ms) and index.json (the load order). Writes a contact sheet per
      character to --previews for review.

  check [--game FILE] [--scenes FILE...] [--flipbooks DIR] [--legacy-rev REV]
      Proves the built flipbooks equal what the legacy asset files produced: same sprites (id,
      texture, rect), same animations (id, frames, times), and the same pixels for every frame.

The game reads the built files (UAssetManager); the source .anim.json files are the ones to edit.
"""

import argparse
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
GAME_DIR = ROOT / "SuperMario"
DEFAULT_GAME = GAME_DIR / "mario-sample.txt"
DEFAULT_SCENES = [GAME_DIR / "scene01.txt", GAME_DIR / "sceneintro.txt", GAME_DIR / "scenetitle.txt"]
DEFAULT_SOURCE = GAME_DIR / "Source"
CONTENT = GAME_DIR / "Content"
DEFAULT_CHAR_SRC = CONTENT / "Source" / "Characters"
DEFAULT_FLIPBOOKS = CONTENT / "Flipbooks"
DEFAULT_PREVIEWS = ROOT / "Saved" / "Animation" / "Previews"

# Asset file stem -> character name (the folder and the first part of every flipbook name).
CHARACTER_NAMES = {
    "mario": "Mario", "brick": "Brick", "coin": "Coin", "goomba": "Goomba", "cloud": "Cloud",
    "mushroom": "Mushroom", "koopas": "Koopas", "luckybox": "LuckyBox", "piranhaplant": "PiranhaPlant",
    "fireball": "FireBall", "superleaf": "SuperLeaf", "hiddenbutton": "HiddenButton", "effects": "Effects",
    "introscene": "WorldMap", "player": "Hud", "randomgadget": "RandomGadget",
}
# Macro prefixes that name the character (dropped from the animation name).
CHARACTER_TOKENS = {
    "Mario": ["MARIO"], "Goomba": ["GOOMBA"], "Koopas": ["KOOPAS"], "PiranhaPlant": ["PIRANHAPLANT", "PIRANHA"],
    "FireBall": ["FIREBALL"], "SuperLeaf": ["SUPERLEAF", "LEAF"], "Mushroom": ["MUSHROOM"], "Coin": ["COIN"],
    "LuckyBox": ["LUCKYBOX"], "Brick": ["BRICK"], "HiddenButton": ["HIDDENBUTTON", "BUTTON"], "Effects": ["EFFECT"],
    "RandomGadget": ["RANDOMGADGET", "GADGET"], "WorldMap": ["INTRO", "SCENE"], "Hud": ["HUD", "PLAYER"], "Cloud": ["CLOUD"],
}


def fail(message):
    print("error: " + message, file=sys.stderr)
    sys.exit(1)


# ---------------------------------------------------------------- the legacy parser, exactly

def atoi(text):
    """C atoi: optional whitespace and sign, then digits; 0 when there are none."""
    m = re.match(r"\s*([+-]?\d+)", text)
    return int(m.group(1)) if m else 0


MAX_SCENE_LINE = 1024  # CPlayScene / CGame line buffer

# When set (check --legacy-rev), the legacy files are read from that git revision.
LEGACY_REV = None


def read_lines(path):
    # The game reads with getline in text mode: CRLF and LF both end a line.
    path = pathlib.Path(path)
    if LEGACY_REV:
        import subprocess
        rel = path.resolve().relative_to(ROOT).as_posix()
        text = subprocess.run(["git", "show", f"{LEGACY_REV}:{rel}"], cwd=ROOT, capture_output=True, check=True).stdout
        text = text.decode("latin-1")
    else:
        text = path.read_bytes().decode("latin-1")
    # getline in text mode: only \n ends a line (\r\n is folded); the loaders read lines of at most
    # MAX_SCENE_LINE - 1 characters and stop at the first longer one.
    lines = text.replace("\r\n", "\n").split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    for number, line in enumerate(lines, 1):
        if len(line) >= MAX_SCENE_LINE - 1:
            fail(f"{path.name}:{number}: line longer than the game's loaders read ({MAX_SCENE_LINE - 1})")
    return lines


def parse_game_textures(game_file):
    """[TEXTURES] of the game file: id -> path (relative to the game directory)."""
    textures = {}
    section = None
    for line in read_lines(game_file):
        if line[:1] == "#":
            continue
        if line[:1] == "[":
            section = line
            continue
        if section == "[TEXTURES]":
            tokens = line.split("\t")
            if len(tokens) < 2:
                continue
            textures[atoi(tokens[0])] = tokens[1].replace("\\", "/")
    return textures


def scene_asset_files(scene_files):
    """The asset files listed in the [ASSETS] sections of the scenes, in first-seen order."""
    out = []
    for scene in scene_files:
        section = None
        for line in read_lines(scene):
            if line[:1] == "#":
                continue
            if line[:1] == "[":
                section = line
                continue
            if section == "[ASSETS]":
                tokens = line.split("\t")
                if not tokens or not tokens[0].endswith(".txt"):
                    continue  # built character folders are not legacy asset files
                path = GAME_DIR / tokens[0]
                if path not in out:
                    out.append(path)
    return out


def parse_legacy_asset(path, textures):
    """What CPlayScene::LoadAssets registers from one file: sprites [(id, tex, l, t, r, b)] and
    animations [(id, [(sprite, ms)])], in file order (later duplicates replace earlier ones)."""
    sprites, animations = [], []
    section = None
    for line in read_lines(path):
        if line[:1] == "#":
            continue
        if line == "[SPRITES]":
            section = "S"
            continue
        if line == "[ANIMATIONS]":
            section = "A"
            continue
        if line[:1] == "[":
            section = None
            continue
        tokens = line.split("\t")
        if section == "S":
            if len(tokens) < 6:
                continue
            sid, l, t, r, b, tex = (atoi(x) for x in tokens[:6])
            if tex not in textures:
                print(f"warning: {path.name}: sprite {sid} uses unknown texture {tex} (the game skips it)")
                continue
            sprites.append((sid, tex, l, t, r, b))
        elif section == "A":
            if len(tokens) < 3:
                continue
            aid = atoi(tokens[0])
            if len(tokens) % 2 == 0:
                fail(f"{path.name}: animation {aid} has an odd number of frame fields")
            frames = [(atoi(tokens[i]), atoi(tokens[i + 1])) for i in range(1, len(tokens), 2)]
            animations.append((aid, frames))
    return sprites, animations


def legacy_registry(asset_files, textures):
    """The CSprites / CAnimations content after loading these files in order."""
    sprites, animations, owner = {}, {}, {}
    for path in asset_files:
        s, a = parse_legacy_asset(path, textures)
        for sid, tex, l, t, r, b in s:
            sprites[sid] = (tex, l, t, r, b)
        for aid, frames in a:
            animations[aid] = frames
            owner[aid] = path
    return sprites, animations, owner


# ---------------------------------------------------------------- animation names from the macros

def scan_macros(source_dir):
    """#define NAME VALUE for every integer macro in the sources (values evaluated)."""
    raw = []
    for path in sorted(pathlib.Path(source_dir).rglob("*.h")):
        for line in read_lines(path):
            m = re.match(r"\s*#define\s+(\w+)\s+(.+)", line)
            if m:
                expr = re.split(r"//", m.group(2))[0].strip()
                raw.append((m.group(1), expr))
    values = {}
    for _ in range(4):  # a few passes resolve macros defined from other macros
        for name, expr in raw:
            if name in values:
                continue
            text = re.sub(r"\b[A-Za-z_]\w*\b", lambda m: str(values[m.group(0)]) if m.group(0) in values else "?", expr)
            if "?" in text or not re.fullmatch(r"[\d\s+\-*/()]+", text):
                continue
            try:
                values[name] = int(eval(text, {"__builtins__": {}}))
            except Exception:
                pass
    return [(name, values[name]) for name, _ in raw if name in values]


def pascal(tokens):
    return "".join(t[:1].upper() + t[1:].lower() for t in tokens if t)


def animation_name(macro, character):
    if macro.startswith("ID_ANI_"):
        tokens = macro[len("ID_ANI_"):].split("_")
    else:
        head, _, tail = macro.partition("_ANI_")
        tokens = head.split("_") + tail.split("_")
    prefixes = CHARACTER_TOKENS.get(character, [])
    if tokens and tokens[0] in prefixes:
        tokens = tokens[1:]
    # Only the character's name (ID_ANI_BRICK): its default animation.
    return pascal(tokens) if tokens else "Idle"


# ---------------------------------------------------------------- commands

def cmd_import_legacy(args):
    textures = parse_game_textures(args.game)
    asset_files = scene_asset_files(args.scenes)
    macros = [(n, v) for n, v in scan_macros(args.source) if "ANI" in n]
    out = pathlib.Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    for path in asset_files:
        character = CHARACTER_NAMES.get(path.stem)
        if character is None:
            fail(f"no character name for {path.name}: add it to CHARACTER_NAMES")
        sprites, animations = parse_legacy_asset(path, textures)
        used_names = set()
        anims = []
        for aid, frames in animations:
            name = None
            for macro, value in macros:
                if value == aid:
                    candidate = animation_name(macro, character)
                    if candidate and candidate not in used_names:
                        name = candidate
                        break
            if name is None:
                name = f"Ani{aid}"
            used_names.add(name)
            anims.append({"name": name, "legacyId": aid, "frames": [[s, ms] for s, ms in frames]})
        doc = {
            "character": character,
            "importedFrom": path.name,
            "textures": {str(t): textures[t] for t in sorted({s[1] for s in sprites})},
            "sprites": [{"id": sid, "texture": tex, "rect": [l, t, r, b]} for sid, tex, l, t, r, b in sprites],
            "animations": anims,
        }
        target = out / f"{character}.anim.json"
        target.write_text(json.dumps(doc, indent=1) + "\n", encoding="utf-8")
        print(f"{path.name} -> {target.relative_to(ROOT)} ({len(sprites)} sprites, {len(anims)} animations)")


def load_image(path, cache={}):
    from PIL import Image
    if path not in cache:
        cache[path] = Image.open(GAME_DIR / path).convert("RGBA")
    return cache[path]


def cmd_build(args):
    src = pathlib.Path(args.src)
    out = pathlib.Path(args.out)
    sources = sorted(src.glob("*.anim.json"))
    if not sources:
        fail(f"no *.anim.json in {src}")
    errors = []
    all_names = set()
    # The game registers sprites and legacy animation ids globally: a clash between characters
    # would make the name and the id lookups disagree.
    sprite_owner, legacy_owner = {}, {}
    for source in sources:
        doc = json.loads(source.read_text(encoding="utf-8"))
        character = doc["character"]
        textures = {int(k): v for k, v in doc["textures"].items()}
        sprites = {}
        for s in doc["sprites"]:
            tex = s["texture"]
            l, t, r, b = s["rect"]
            if tex not in textures:
                errors.append(f"{source.name}: sprite {s['id']}: texture {tex} not listed")
                continue
            w, h = load_image(textures[tex]).size
            if not (0 <= l <= r < w and 0 <= t <= b < h):
                errors.append(f"{source.name}: sprite {s['id']}: rect {s['rect']} outside {textures[tex]} ({w}x{h})")
            elif load_image(textures[tex]).crop((l, t, r + 1, b + 1)).getbbox() is None:
                # Allowed (a blank frame makes things blink), but usually a wrong rect.
                print(f"warning: {source.name}: sprite {s['id']}: frame is empty (fully transparent)")
            sprites[s["id"]] = s
            if sprite_owner.setdefault(s["id"], character) != character:
                errors.append(f"{source.name}: sprite id {s['id']} is also {sprite_owner[s['id']]}'s")
        for anim in doc["animations"]:
            if legacy_owner.setdefault(anim["legacyId"], character) != character:
                errors.append(f"{source.name}: legacy id {anim['legacyId']} is also {legacy_owner[anim['legacyId']]}'s")
        folder = out / character
        folder.mkdir(parents=True, exist_ok=True)
        for old in folder.glob("*.flipbook"):
            old.unlink()
        index = []
        for anim in doc["animations"]:
            full = f"{character}/{anim['name']}"
            if full in all_names:
                errors.append(f"{source.name}: duplicate animation name {full}")
            all_names.add(full)
            frames = []
            for sprite_id, ms in anim["frames"]:
                s = sprites.get(sprite_id)
                if s is None:
                    # The game would log "Sprite ID not found" and draw nothing: allowed, but say so.
                    print(f"warning: {full}: sprite {sprite_id} is not in this file (another character's, or missing)")
                    frames.append({"sprite": sprite_id, "ms": ms})
                else:
                    frames.append({"sprite": sprite_id, "texture": s["texture"], "rect": s["rect"], "ms": ms})
            book = {"name": full, "legacyId": anim["legacyId"], "frames": frames}
            (folder / f"{anim['name']}.flipbook").write_text(json.dumps(book) + "\n", encoding="utf-8")
            index.append(anim["name"])
        (folder / "Sprites.json").write_text(json.dumps({"textures": doc["textures"], "sprites": doc["sprites"]}) + "\n", encoding="utf-8")
        (folder / "index.json").write_text(json.dumps({"character": character, "flipbooks": index}) + "\n", encoding="utf-8")
        if args.previews:
            write_contact_sheet(doc, textures, sprites, pathlib.Path(args.previews) / f"{character}.png")
        print(f"{source.name} -> {folder.relative_to(ROOT)} ({len(index)} flipbooks)")
    if errors:
        for e in errors:
            print("error: " + e, file=sys.stderr)
        sys.exit(1)


def write_contact_sheet(doc, textures, sprites, target):
    from PIL import Image, ImageDraw
    rows = []
    for anim in doc["animations"]:
        crops = []
        for sprite_id, _ in anim["frames"]:
            s = sprites.get(sprite_id)
            if s is None:
                continue
            l, t, r, b = s["rect"]
            crops.append(load_image(textures[s["texture"]]).crop((l, t, r + 1, b + 1)))
        rows.append((anim["name"], crops))
    label_w, pad = 150, 4
    width = label_w + max([sum(c.width + pad for c in crops) for _, crops in rows] + [1])
    heights = [max([c.height for c in crops] + [10]) + pad for _, crops in rows]
    sheet = Image.new("RGBA", (width * 2, sum(heights) * 2 + 2), (60, 60, 70, 255))
    small = Image.new("RGBA", (width, sum(heights) + 1), (60, 60, 70, 255))
    draw = ImageDraw.Draw(small)
    y = 0
    for (name, crops), h in zip(rows, heights):
        draw.text((2, y + 2), name, fill=(255, 255, 255, 255))
        x = label_w
        for c in crops:
            small.alpha_composite(c, (x, y))
            x += c.width + pad
        y += h
    sheet = small.resize((small.width * 2, small.height * 2), Image.NEAREST)
    target.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(target)


def load_flipbooks(folder):
    """The registries the game builds from the flipbooks: sprites and animations by legacy id."""
    sprites, animations = {}, {}
    for char_dir in sorted(pathlib.Path(folder).iterdir()):
        if not (char_dir / "index.json").exists():
            continue
        sheet = json.loads((char_dir / "Sprites.json").read_text(encoding="utf-8"))
        for s in sheet["sprites"]:
            sprites[s["id"]] = (s["texture"], *s["rect"])
        index = json.loads((char_dir / "index.json").read_text(encoding="utf-8"))
        for name in index["flipbooks"]:
            book = json.loads((char_dir / f"{name}.flipbook").read_text(encoding="utf-8"))
            animations[book["legacyId"]] = [(f["sprite"], f["ms"]) for f in book["frames"]]
    return sprites, animations


def cmd_check(args):
    global LEGACY_REV
    LEGACY_REV = args.legacy_rev
    textures = parse_game_textures(args.game)
    legacy_sprites, legacy_anims, _ = legacy_registry(scene_asset_files(args.scenes), textures)
    LEGACY_REV = None
    sprites, anims = load_flipbooks(args.flipbooks)
    problems = 0
    for sid in sorted(set(legacy_sprites) | set(sprites)):
        if legacy_sprites.get(sid) != sprites.get(sid):
            print(f"sprite {sid}: legacy {legacy_sprites.get(sid)} vs flipbooks {sprites.get(sid)}")
            problems += 1
    for aid in sorted(set(legacy_anims) | set(anims)):
        if legacy_anims.get(aid) != anims.get(aid):
            print(f"animation {aid}: legacy {legacy_anims.get(aid)} vs flipbooks {anims.get(aid)}")
            problems += 1
    pixels = 0
    for aid, frames in anims.items():
        for sprite_id, _ in frames:
            if sprite_id not in sprites or sprite_id not in legacy_sprites:
                continue
            a = legacy_sprites[sprite_id]
            b = sprites[sprite_id]
            ia = load_image(textures[a[0]]).crop((a[1], a[2], a[3] + 1, a[4] + 1))
            ib = load_image(textures[b[0]]).crop((b[1], b[2], b[3] + 1, b[4] + 1))
            if ia.tobytes() != ib.tobytes():
                print(f"animation {aid}: sprite {sprite_id}: pixels differ")
                problems += 1
            pixels += 1
    print(f"{len(sprites)} sprites, {len(anims)} animations, {pixels} frames compared, {problems} problems")
    sys.exit(1 if problems else 0)


def cmd_slice(args):
    from PIL import Image, ImageDraw
    image = Image.open(args.sheet).convert("RGBA")
    w, h = image.size
    px = image.load()
    bg = tuple(int(x) for x in args.bg.split(",")) if args.bg else None

    def solid(x, y):
        r, g, b, a = px[x, y]
        return a > 0 and (bg is None or (r, g, b) != bg)

    seen = bytearray(w * h)
    rects = []
    for y0 in range(h):
        for x0 in range(w):
            if seen[y0 * w + x0] or not solid(x0, y0):
                continue
            stack = [(x0, y0)]
            seen[y0 * w + x0] = 1
            l, t, r, b = x0, y0, x0, y0
            while stack:
                x, y = stack.pop()
                l, t, r, b = min(l, x), min(t, y), max(r, x), max(b, y)
                for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                    if 0 <= nx < w and 0 <= ny < h and not seen[ny * w + nx] and solid(nx, ny):
                        seen[ny * w + nx] = 1
                        stack.append((nx, ny))
            if (r - l + 1) * (b - t + 1) >= args.min:
                rects.append([l, t, r, b])
    rects.sort(key=lambda q: (q[1] // 8, q[0]))
    out = pathlib.Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    stem = pathlib.Path(args.sheet).stem
    (out / f"{stem}.rects.json").write_text(json.dumps({"sheet": str(args.sheet), "rects": rects}, indent=1) + "\n", encoding="utf-8")
    preview = image.resize((w * 2, h * 2), Image.NEAREST)
    draw = ImageDraw.Draw(preview)
    for i, (l, t, r, b) in enumerate(rects):
        draw.rectangle((l * 2, t * 2, r * 2 + 1, b * 2 + 1), outline=(255, 0, 255, 255))
        draw.text((l * 2 + 1, t * 2), str(i), fill=(255, 255, 0, 255))
    preview.save(out / f"{stem}.slices.png")
    print(f"{len(rects)} frames -> {out / (stem + '.rects.json')} and {stem}.slices.png")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("slice")
    p.add_argument("sheet")
    p.add_argument("--bg", help="background colour R,G,B (default: transparent pixels)")
    p.add_argument("--min", type=int, default=4, help="smallest frame area in pixels")
    p.add_argument("--out", default=str(ROOT / "Saved" / "Animation" / "Slices"))
    p.set_defaults(func=cmd_slice)

    p = sub.add_parser("import-legacy")
    p.add_argument("--game", default=str(DEFAULT_GAME))
    p.add_argument("--scenes", nargs="+", default=[str(s) for s in DEFAULT_SCENES])
    p.add_argument("--source", default=str(DEFAULT_SOURCE))
    p.add_argument("--out", default=str(DEFAULT_CHAR_SRC))
    p.set_defaults(func=cmd_import_legacy)

    p = sub.add_parser("build")
    p.add_argument("--src", default=str(DEFAULT_CHAR_SRC))
    p.add_argument("--out", default=str(DEFAULT_FLIPBOOKS))
    p.add_argument("--previews", default=str(DEFAULT_PREVIEWS))
    p.set_defaults(func=cmd_build)

    p = sub.add_parser("check")
    p.add_argument("--game", default=str(DEFAULT_GAME))
    p.add_argument("--scenes", nargs="+", default=[str(s) for s in DEFAULT_SCENES])
    p.add_argument("--flipbooks", default=str(DEFAULT_FLIPBOOKS))
    p.add_argument("--legacy-rev", help="read the legacy game, scene and asset files from this git revision")
    p.set_defaults(func=cmd_check)

    args = parser.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
