#!/usr/bin/env -S uv run --script
"""Runs the presets of `catalog-tool presets` in their emulators without a window and lists what goes wrong:
run_presets.py CALCU FOLDER     (CALCU: the harness of a Calc-U build, library/harness/cli/calcu)

A preset passes if it loads and no line of the display reads ERROR 20 seconds (emulated) after its last step.
"""
import json
import re
import subprocess
import sys
import tempfile
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

calcu, folder = sys.argv[1], Path(sys.argv[2])


def run(launch):
    with tempfile.TemporaryDirectory() as out:
        # The machine first, as a user would have it: a preset with `family:` is for the machine that runs.
        product = "c59" if launch["machine"].startswith("TI-") else "c1600"
        command = [calcu, "--product", product, "--output-folder", out, "model", launch["machine"], "then", "preset",
                   launch["preset"], "then", "wait", "20s", "then", "display-text"]
        try:
            r = subprocess.run(command, capture_output=True, timeout=600)
        except subprocess.TimeoutExpired:
            return "timeout"
    text = (r.stdout + r.stderr).decode("utf-8", "replace")
    if refused := re.search(r"^refused: (.*)$", text, re.M):
        return "refused: " + refused[1]
    if error := re.search(r"^.*\bERROR\b.*$", text, re.M):
        return error[0].strip()
    return "" if r.returncode == 0 else f"exit {r.returncode}: {text[-200:]}"


launches = [x for x in json.loads((folder / "launches.json").read_text("utf-8")) if not x["refusal"]]
with ThreadPoolExecutor(8) as pool:
    results = list(pool.map(run, launches))
for x, result in zip(launches, results):
    if result:
        extra = "; ".join(filter(None, ["tested" if x["tested"] else "untested", x["other"] and "other: " + x["other"],
                                        x["known-problem"] and "known: " + x["known-problem"]]))
        print(f"{x['program']}/{x['variant'] or '-'} on {x['machine']}: {result}  [{extra}]")
print(Counter("ok" if not r else "failed" for r in results))
sys.exit(any(results))
