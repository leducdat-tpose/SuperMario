"""Adds every .h/.cpp under SuperMario/Source to SuperMario.vcxproj (and its .filters, one filter per
folder), and every Source folder to the include directories. Run after adding or moving files:
    python Tools/Project/sync_project.py
"""
import os
import re
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROJECT_DIR = ROOT / "SuperMario"
PROJ = PROJECT_DIR / "SuperMario.vcxproj"
FILTERS = PROJECT_DIR / "SuperMario.vcxproj.filters"


def main():
    sources = sorted(p for p in (PROJECT_DIR / "Source").rglob("*") if p.suffix in (".h", ".cpp"))
    rel = [str(p.relative_to(PROJECT_DIR)).replace("/", "\\") for p in sources]
    folders = sorted({os.path.dirname(r) for r in rel})

    text = PROJ.read_bytes().decode("utf-8-sig").replace("\r\n", "\n")
    # Rebuild the ClCompile / ClInclude item groups from the files on disk.
    text = re.sub(r"  <ItemGroup>\n(    <Cl(Compile|Include) Include=\"[^\"]+\" />\n)+  </ItemGroup>\n", "", text)
    groups = ""
    for kind, ext in (("ClInclude", ".h"), ("ClCompile", ".cpp")):
        items = "".join(f'    <{kind} Include="{r}" />\n' for r in rel if r.endswith(ext))
        groups += f"  <ItemGroup>\n{items}  </ItemGroup>\n"
    anchor = '  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets" />\n'
    assert anchor in text, "Microsoft.Cpp.targets import not found"
    text = text.replace(anchor, groups + anchor)

    includes = ";".join("$(ProjectDir)" + f for f in folders) + ";%(AdditionalIncludeDirectories)"
    text = re.sub(r"<AdditionalIncludeDirectories>[^<]*</AdditionalIncludeDirectories>",
                  lambda m: f"<AdditionalIncludeDirectories>{includes}</AdditionalIncludeDirectories>", text)
    PROJ.write_bytes(text.replace("\n", "\r\n").encode("utf-8"))

    # Filters: keep non-source items as they are, regenerate the source ones.
    ftext = FILTERS.read_bytes().decode("utf-8-sig").replace("\r\n", "\n")
    others = re.findall(r"    <(None|Text|Image|Font) Include=\"([^\"]+)\"( />|>\n      <Filter>[^<]*</Filter>\n    </\1>)", ftext)
    all_folders = set()
    for f in folders:
        p = f
        while p:
            all_folders.add(p)
            p = os.path.dirname(p)
    for _, name, _ in others:
        p = os.path.dirname(name)
        while p:
            all_folders.add(p)
            p = os.path.dirname(p)
    out = ['<?xml version="1.0" encoding="utf-8"?>',
           '<Project ToolsVersion="4.0" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">', "  <ItemGroup>"]
    for f in sorted(all_folders):
        out += [f'    <Filter Include="{f}">', f"      <UniqueIdentifier>{{{uuid.uuid5(uuid.NAMESPACE_URL, f)}}}</UniqueIdentifier>", "    </Filter>"]
    out.append("  </ItemGroup>")
    for kind, ext in (("ClInclude", ".h"), ("ClCompile", ".cpp")):
        out.append("  <ItemGroup>")
        for r in rel:
            if r.endswith(ext):
                out += [f'    <{kind} Include="{r}">', f"      <Filter>{os.path.dirname(r)}</Filter>", f"    </{kind}>"]
        out.append("  </ItemGroup>")
    if others:
        out.append("  <ItemGroup>")
        for kind, name, _ in others:
            folder = os.path.dirname(name)
            if folder:
                out += [f'    <{kind} Include="{name}">', f"      <Filter>{folder}</Filter>", f"    </{kind}>"]
            else:
                out.append(f'    <{kind} Include="{name}" />')
        out.append("  </ItemGroup>")
    out.append("</Project>")
    FILTERS.write_bytes(("\r\n".join(out) + "\r\n").encode("utf-8"))
    print(f"{len(rel)} source files, {len(folders)} folders")


if __name__ == "__main__":
    main()
