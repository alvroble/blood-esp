#!/usr/bin/env python3
"""Turns serial logs into Markdown tables and JSON: report.py [--json OUT.json] LOG...

A log may hold several boots of one image. Each number is the median of the boots' medians.
"""
import json
import statistics
import sys

ORDER = ["call", "fib", "crc32", "fnv1a", "sha256", "sieve", "heapsort", "matmul", "mandelbrot", "blend565", "vec"]


def read(path):
    image, boots, times = None, 0, {}
    with open(path) as log:
        for line in log:
            cells = line.strip().split(",")
            if cells[0] == "BENCH" and len(cells) == 8:
                boots += 1
                image = dict(zip(("chip", "revision", "mhz", "port", "opt", "idf"), cells[2:]))
            elif cells[0] == "RESULT" and len(cells) == 6:
                times.setdefault(cells[1], {}).setdefault(cells[2], []).append([int(c) for c in cells[3:]])
            elif cells[0] in ("WRONG", "BENCH FAILED") or "Guru Meditation" in line:
                sys.exit(f"{path}: {line.strip()}")
    if not image:
        sys.exit(f"{path}: no results")
    image["mhz"] = int(image["mhz"])
    image["boots"] = boots
    image["cycles"] = {
        kernel: {
            variant: {
                "median": int(statistics.median(r[1] for r in runs)),
                "min": min(r[0] for r in runs),
                "max": max(r[2] for r in runs),
                "boot_medians": [r[1] for r in runs],
            }
            for variant, runs in variants.items()
        }
        for kernel, variants in times.items()
    }
    return image


def table(image):
    rows = [
        f"### {image['chip']} {image['revision']} at {image['mhz']} MHz: {image['port']}, -{image['opt']}",
        "",
        "Time in microseconds (`call`: cycles per call). The ratio is Blood's time over that variant's; below 1, Blood wins.",
        "",
        "| Kernel | Blood | C, clang | C, clang, checked | C, GCC -O2 | vs clang | vs checked | vs GCC |",
        "|---|---:|---:|---:|---:|---:|---:|---:|",
    ]
    ratios = {"clang": [], "checked": [], "gcc": []}
    for kernel in ORDER:
        t = {v: r["median"] for v, r in image["cycles"][kernel].items()}
        scale = 1000 if kernel == "call" else image["mhz"]
        cells = [f"{t[v] / scale:,.1f}" for v in ("blood", "clang", "checked", "gcc")]
        for v in ratios:
            ratio = t["blood"] / t[v]
            if kernel != "call":
                ratios[v].append(ratio)
            cells.append(f"{ratio:.2f}")
        rows.append(f"| {kernel} | " + " | ".join(cells) + " |")
    means = [f"**{statistics.geometric_mean(r):.2f}**" for r in ratios.values()]
    rows.append("| **Geometric mean, without `call`** | | | | | " + " | ".join(means) + " |")
    return "\n".join(rows) + "\n"


def main():
    args, out = sys.argv[1:], None
    if args[:1] == ["--json"]:
        out, args = args[1], args[2:]
    if not args:
        sys.exit(__doc__)
    images = [read(path) for path in args]
    print("\n".join(table(image) for image in images))
    if out:
        with open(out, "w") as f:
            json.dump(images, f, indent=1)
            f.write("\n")


main()
