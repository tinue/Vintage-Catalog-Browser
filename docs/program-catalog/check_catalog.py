#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["pyyaml", "jsonschema"]
# ///
"""Checks a program catalog: check_catalog.py [--uncatalogued] [--folder NAME=PATH] FILE.catalog.yaml

--uncatalogued also lists the programs and PDF files in the catalog's folder and in its `folders` that no entry names.
--folder takes another place for one of its `folders`, such as a second checkout.

Errors break a rule of catalog-format.md (exit code 1); warnings name what an entry could still get.
"""
import argparse
import os
import re
import sys
from pathlib import Path

import jsonschema
import yaml

CATALOGUED_SUFFIXES = {".asm", ".bas", ".bbas", ".bbin", ".bin", ".pdf", ".ti58", ".ti58c", ".ti59"}


class Loader(yaml.SafeLoader):
    """SafeLoader that refuses a key given twice."""


def _mapping(loader, node):
    seen = set()
    for key, _ in node.value:
        if key.value in seen:
            raise yaml.constructor.ConstructorError(None, None, f"key given twice: {key.value}", key.start_mark)
        seen.add(key.value)
    return yaml.SafeLoader.construct_mapping(loader, node, deep=True)


Loader.add_constructor("tag:yaml.org,2002:map", _mapping)


def pc1600_header(data):
    """(type, length, load, start) of the PC-1600's 16-byte header, or None."""
    if len(data) < 16 or data[:4] != b"\xff\x10\x00\x00" or data[15] != 0x0F:
        return None
    number = lambda at: int.from_bytes(data[at:at + 3], "little")
    return data[4], number(5), number(8), number(11)


class Check:
    def __init__(self, catalog, folders):
        self.root = catalog.resolve().parent
        self.folders = {name: self.absolute(path) for name, path in folders.items()}
        self.errors, self.warnings, self.used = [], [], set()

    def absolute(self, name):
        return Path(os.path.normpath(self.root / Path(name).expanduser()))

    def file(self, where, name):
        """The path of a file the catalog names; its spelling must match on disk, also on macOS and Windows."""
        path = self.absolute(name)
        if named := re.match(r"\$([^/]*)/(.*)", name):
            if named[1] not in self.folders:
                self.errors.append(f"{where}: {named[1]} is not in folders: {name}")
                return None
            path = Path(os.path.normpath(self.folders[named[1]] / named[2]))
        if not path.is_file():
            self.errors.append(f"{where}: no such file: {name}")
            return None
        for part in [path, *path.parents]:
            if part in (self.root, part.parent):
                break
            if part.name not in {p.name for p in part.parent.iterdir()}:
                self.errors.append(f"{where}: upper and lower case differ on disk: {name}")
                break
        self.used.add(path.resolve())
        return path

    def step(self, where, step, requires):
        if "basic" in step:
            path = self.file(where, step["basic"])
            header = path and pc1600_header(path.read_bytes())
            if header and header[0] != 0x21:
                self.errors.append(f"{where}: {step['basic']} is not BASIC, its header says type {header[0]:#04x}")
        for kind in ("assembly", "store"):
            if kind in step:
                self.file(where, step[kind])
        if "machine-code" not in step:
            return 0
        path = self.file(where, step["machine-code"])
        if not path:
            return 0
        data, address, start = path.read_bytes(), step["address"], step.get("start")
        header, length = pc1600_header(data), len(data)
        if header:
            kind, length, load, run = header
            run = None if run in (0, 0xFFFF, 0xFFFFFF) else run
            if run and start and load >> 16 and not run >> 16:
                run |= start >> 16 << 16  # a header without the bank of its start address
            if kind != 0x10:
                self.errors.append(f"{where}: {path.name} is not machine code, its header says type {kind:#04x}")
            if load != address:
                self.errors.append(f"{where}: address is {address:#x}, the header of {path.name} says {load:#x}")
            if run != start:
                say = lambda n: "none" if n is None else f"{n:#x}"
                self.errors.append(f"{where}: start is {say(start)}, the header of {path.name} says {say(run)}")
        bank, low = address >> 16, address & 0xFFFF
        if requires["machines"] == ["PC-1600"] and 0x8000 <= low < 0xC000:
            slot = 1 if bank < 2 else 2
            if not {f"slot-{slot}-ram", f"slot-{slot}"} & requires.keys():
                self.errors.append(f"{where}: {path.name} loads at {address:#x}, in slot {slot}; "
                                   f"requires has no slot-{slot}-ram")
        return address + length

    def load(self, where, item, requires):
        reserved, end = None, 0
        for step in item.get("load", []):
            found = re.match(r'NEW\s*"S0:"\s*,\s*&([0-9A-F]+)$', step.get("type", ""))
            if found and not end:
                reserved = 0xC000 + int(found[1], 16)
            end = max(end, self.step(where, step, requires))
        modules = {"ram", "slot-1", "slot-2", "slot-1-ram", "slot-2-ram"} & requires.keys()
        if reserved and not modules and end > reserved:
            self.errors.append(f"{where}: the code ends at {end:#x}, NEW reserves only up to {reserved:#x}")

    def instructions(self, where, name):
        path = self.file(where, name)
        for link in re.findall(r"\]\(([^)#\s]+)[^)]*\)", path.read_text("utf-8")) if path else []:
            if not re.match(r"[a-z]+:", link) and not (path.parent / link).exists():
                self.warnings.append(f"{where}: {name} links to a missing file: {link}")

    def material(self, where, item):
        """The files that describe a program or one variant."""
        for key in ("screenshots", "outputs", "documents"):
            for entry in item.get(key, []):
                if "file" in entry:  # else a web address
                    self.file(where, entry["file"])
        if "instructions" in item:
            self.instructions(where, item["instructions"])

    def program(self, program, categories):
        name = program["id"]
        if program["category"] not in categories:
            self.errors.append(f"{name}: unknown category: {program['category']}")
        variants = program.get("variants", [])
        if len({v["id"] for v in variants}) != len(variants):
            self.errors.append(f"{name}: two variants with one id")
        if variants:
            self.material(name, program)
        for item in variants or [program]:
            where = name if item is program else f"{name}.{item['id']}"
            self.material(where, item)
            for named in item.get("presets", []) + item.get("source-files", []) + item.get("files", []):
                self.file(where, named)
            requires = item.get("requires", program.get("requires"))
            if not requires:
                self.errors.append(f"{where}: no requires, neither here nor in the program")
                continue
            self.load(where, item, requires)
            for machine in requires["machines"]:  # the preset of a calculator holds its program
                suffix = "." + machine.replace("-", "").lower()
                if machine.startswith("TI-") and not any(p.lower().endswith(suffix) for p in item.get("presets", [])):
                    self.errors.append(f"{where}: no preset ({suffix}) for the {machine}")
            has = item.keys() | program.keys()
            if "tested" not in item:
                self.warnings.append(f"{where}: untested")
            if not {"instructions", "documents"} & has:
                self.warnings.append(f"{where}: neither instructions nor a manual")
            if not {"screenshots", "outputs"} & has:
                self.warnings.append(f"{where}: no picture")


    def uncatalogued(self):
        """What no entry names, as the catalog would name it."""
        found = {}
        for start, folder in [("", self.root), *((f"${name}/", path) for name, path in self.folders.items())]:
            for p in sorted(folder.rglob("*")):
                inside = p.relative_to(folder)
                if (p.suffix.lower() in CATALOGUED_SUFFIXES and p.is_file() and p.resolve() not in self.used
                        and not any(part.startswith(".") for part in inside.parts)):
                    found.setdefault(p.resolve(), start + inside.as_posix())
        return list(found.values())


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--uncatalogued", action="store_true")
    parser.add_argument("--folder", action="append", default=[], metavar="NAME=PATH")
    parser.add_argument("catalog", type=Path)
    arguments = parser.parse_args()
    catalog = arguments.catalog
    elsewhere = dict(f.split("=", 1) for f in arguments.folder if "=" in f)
    if len(elsewhere) != len(arguments.folder):
        parser.error("--folder needs NAME=PATH, each name once")
    try:
        text = catalog.read_text("utf-8")
        data = yaml.load(text, Loader)
    except yaml.YAMLError as error:
        sys.exit(f"error: {error}")
    schema = yaml.safe_load((Path(__file__).parent / "catalog.schema.json").read_text("utf-8"))
    broken = sorted(jsonschema.Draft202012Validator(schema).iter_errors(data), key=lambda e: list(map(str, e.path)))
    if broken:
        for error in broken:
            message = error.message[:200]
            if error.validator == "oneOf":
                message = ("a program has requires and load or presets, or it has variants; with variants, load, presets, source-files, "
                           "files, tested, known-problem and work stand in them" if len(error.path) == 2 else f"no such step: {error.instance}")
            if error.validator == "anyOf":
                message = "a variant has load or presets"
            print(f"error: {'/'.join(map(str, error.path)) or 'file'}: {message}")
        sys.exit(1)
    folders = data.get("folders", {})
    if unknown := elsewhere.keys() - folders.keys():
        sys.exit(f"error: not in folders: {', '.join(sorted(unknown))}")
    check = Check(catalog, folders | {name: Path(path).absolute() for name, path in elsewhere.items()})
    check.errors += [f"folders: {name}: no such folder: {path}" for name, path in check.folders.items() if not path.is_dir()]
    ids = [p["id"] for p in data["programs"]]
    check.errors += [f"line {n}: the subset has no escapes, use single quotes: {line.strip()[:80]}"
                     for n, line in enumerate(text.splitlines(), 1) if re.match(r'\s*(- )?[a-z0-9-]+: "[^"]*\\', line)]
    check.errors += [f"{i}: id used twice" for i in sorted({i for i in ids if ids.count(i) > 1})]
    for program in data["programs"]:
        check.program(program, data.get("categories", {}))
    for line in check.warnings:
        print("warning:", line)
    for line in check.errors:
        print("error:", line)
    if arguments.uncatalogued:
        print(*[f"uncatalogued: {name}" for name in check.uncatalogued()], sep="\n")
    print(f"{len(ids)} programs, {len(check.errors)} errors, {len(check.warnings)} warnings")
    sys.exit(bool(check.errors))


if __name__ == "__main__":
    main()
