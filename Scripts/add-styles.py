#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Index a local SRA-Web collection. Use the same C++ reader as the player."""
from pathlib import Path
import argparse, json, os, re, subprocess, tempfile, shutil

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("assets", type=Path, help="Path to SRA-Web/site/assets")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    out = Path(os.environ.get("MAOJAM_OUT",root / "cmake-build-apple"))
    core = out / "mac/libMaoCore.a"
    if not core.exists():
        parser.error("Build the macOS application first with Scripts/build.sh mac")
    folder = out / "Private"
    folder.mkdir(parents=True,exist_ok=True)
    paths, entries = [], []
    for key, title, expected in [("gm","GM",182), ("genos2","Genos2",791)]:
        src = (args.assets/key).resolve()
        start = len(entries)
        for group in json.loads((src/"catalog.json").read_text(encoding="utf8")):
            for name in group["files"]:
                path = (src/group["directory"]/name).resolve(strict=True)
                relative = path.relative_to(src)
                if len(relative.parts)!=2 or path.suffix.lower() not in (".mid",".prs",".sst",".fps"):
                    raise ValueError(path)
                paths.append(path)
                entries.append(dict(id=key+"/"+relative.as_posix(), bank=title, group=group["label"],
                                    key=group["directory"], name=re.sub(r"\.T\d+$","",path.stem),
                                    file=f"{key}-{len(entries)-start+1:04}{path.suffix.lower()}", size=path.stat().st_size))
        if len(entries)-start!=expected:
            raise ValueError(f"Unexpected {title} entry count")
    if len(set(paths)) != len(paths):
        raise ValueError("Duplicate catalogue paths")
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        tool=Path(temp)/"metadata"
        subprocess.run(["c++","-std=c++17","-O2","-I",root/"Core",root/"Tools/StyleInfo.cpp",core,"-o",tool],check=True)
        data=subprocess.run([tool],input="".join(f"{p}\n" for p in paths),text=True,stdout=subprocess.PIPE,check=True)
        rows=data.stdout.splitlines()
        if len(rows)!=len(entries):
            raise ValueError("Missing metadata")
        dest=Path(temp)/"SRA"
        dest.mkdir()
        for path,item,info in zip(paths,entries,rows):
            item["bpm"],item["num"],item["den"]=map(int,info.split())
            shutil.copyfile(path,dest/item["file"])
        (dest/"catalog.json").write_text(json.dumps(entries,ensure_ascii=False),encoding="utf8")
        target=folder/"SRA"
        if target.exists():
            if not (target/"catalog.json").is_file() or target.is_symlink():
                raise ValueError("Unexpected target folder")
            target.rename(Path(temp)/"previous")
        dest.rename(target)
        print("Indexed",len(entries),"styles from GM and Genos2 in",target)
if __name__ == "__main__":
    main()
