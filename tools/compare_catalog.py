#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["pyyaml"]
# ///
"""Compares what the browser reads from a catalog with what PyYAML reads: compare_catalog.py CATALOG-TOOL CATALOG"""
import json
import subprocess
import sys

import yaml

REPLACED = ("authors", "version", "year", "language", "homepage", "download", "source", "rights", "requires", "optional")
LISTS = ("screenshots", "outputs", "documents", "authors", "language", "presets", "source-files", "files", "tested")
HARDWARE = {"machines": [], "ram": 0, "slot-1-ram": 0, "slot-2-ram": 0, "slot-1": [], "slot-2": [], "printer": [],
            "interface": [], "disk-drive": [], "other": ""}


def value(entry, key):
    if key in ("requires", "optional"):
        return HARDWARE | entry.get(key, {})
    found = entry.get(key, [] if key in LISTS else 0 if key == "year" else "")
    if key == "documents":
        return [{"language": []} | d for d in found]
    return found.rstrip("\n") if isinstance(found, str) else found


def expected(program):
    common = ("id", "name", "tagline", "abstract", "details", "instructions", "category", "screenshots", "outputs", "documents")
    out = {k: value(program, k) for k in common}
    out["rating"] = program.get("rating", 0)
    out["variants"] = []
    for v in program.get("variants", [None]):
        own = v or {k: program[k] for k in ("load", "presets", "source-files", "files", "tested", "known-problem", "work") if k in program}
        e = {k: value(own, k) for k in ("id", "name", "tagline", "details", "instructions", "screenshots", "outputs",
                                        "documents", "presets", "source-files", "files", "tested", "known-problem")}
        e |= {k: value(own if k in own else program, k) for k in REPLACED}
        e |= {"load": own.get("load", []), "work": own.get("work", {})}
        out["variants"].append(e)
    return out


tool, file = sys.argv[1:]
read = json.loads(subprocess.run([tool, "json", file], check=True, capture_output=True).stdout)
with open(file, encoding="utf-8") as f:
    y = yaml.safe_load(f)
wrong = [p["id"] for p, q in zip(y["programs"], read["programs"], strict=True) if expected(p) != q]
if any([list(x) for x in y.get(k, {}).items()] != read[k] for k in ("folders", "categories")) or any(y[k] != read[k] for k in ("catalog-id", "catalog-name")):
    wrong.append("(the catalog's own keys)")
print(f"{len(read['programs'])} programs, {len(wrong)} differ", *wrong)
sys.exit(bool(wrong))
