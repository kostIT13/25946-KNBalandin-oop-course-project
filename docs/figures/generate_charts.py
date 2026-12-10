#!/usr/bin/env python3
"""Rebuild the documentation charts from format formulas and CTest registrations."""

import argparse
from collections import Counter
import json
from pathlib import Path
import subprocess
from xml.sax.saxutils import escape


FIGURES = Path(__file__).resolve().parent
ROOT = FIGURES.parent.parent
INK = "#153630"
MUTED = "#49685f"
GRID = "#d5e5de"


def label(x, y, value, *, size=13, anchor="start", color=MUTED, bold=False):
    weight = ' font-weight="700"' if bold else ""
    return (f'<text x="{x}" y="{y}" text-anchor="{anchor}" font-size="{size}" '
            f'fill="{color}"{weight}>{escape(str(value))}</text>')


def line(x1, y1, x2, y2, color=GRID):
    return f'<path d="M{x1} {y1} L{x2} {y2}" stroke="{color}" fill="none"/>'


def save(name, title, description, body, height):
    svg = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="720" height="{height}" viewBox="0 0 720 {height}" role="img" aria-labelledby="title description">',
        f'<title id="title">{escape(title)}</title>',
        f'<desc id="description">{escape(description)}</desc>',
        f'<rect width="720" height="{height}" rx="14" fill="#ffffff"/>',
        '<g font-family="Arial, Helvetica, sans-serif">',
        label(32, 38, title, size=22, color=INK, bold=True),
        *body,
        '</g>',
        '</svg>',
    ]
    (FIGURES / name).write_text("\n".join(svg) + "\n", encoding="utf-8")


def fixture_counts():
    def round_robin(entries):
        return entries * (entries - 1) // 2

    def group_stage(entries):
        size, remainder = divmod(entries, 4)
        return 4 * round_robin(size) + remainder * size + 7

    x = lambda entries: 70 + (entries - 2) * 20
    y = lambda count: 322 - count * 0.48
    body = [label(32, 65, "Scheduled matches, excluding byes and individual series games")]
    for tick in range(0, 501, 100):
        body.extend([line(70, y(tick), 670, y(tick)), label(59, y(tick) + 4, tick, anchor="end")])
    for tick in (2, 8, 16, 24, 32):
        body.extend([line(x(tick), 322, x(tick), 328), label(x(tick), 347, tick, anchor="middle")])
    body.append(label(670, 370, "Entries", anchor="end", bold=True))
    for start, color, name, first, calculate in (
        (70, "#155e53", "Round robin", 2, round_robin),
        (242, "#a84d24", "Four groups + playoffs", 8, group_stage),
        (486, "#3b5294", "Single elimination", 2, lambda entries: entries - 1),
    ):
        points = " ".join(f"{x(n)},{y(calculate(n)):.2f}" for n in range(first, 33))
        body.append(f'<polyline points="{points}" fill="none" stroke="{color}" stroke-width="3"/>')
        body.append(f'<circle cx="{x(32)}" cy="{y(calculate(32))}" r="4" fill="{color}"/>')
        body.append(label(659, y(calculate(32)) - 8, calculate(32), anchor="end", color=color, bold=True))
        body.append(f'<rect x="{start}" y="391" width="23" height="4" fill="{color}"/>')
        body.append(label(start + 32, 398, name, color=INK))
    save("match-counts.svg", "Fixture count by format",
         "At 32 entries: 496 round-robin matches, 119 four-group matches with playoffs, and 31 elimination matches.",
         body, 423)


def test_inventory(build, config):
    result = subprocess.run(
        ["ctest", "-C", config, "--show-only=json-v1"],
        cwd=build, check=True, stdout=subprocess.PIPE, encoding="utf-8",
    )
    counts = Counter(test["name"].split(".")[0] for test in json.loads(result.stdout)["tests"])
    suites = (("domain", "Domain rules"), ("storage", "SQLite storage"),
              ("http", "HTTP scenarios"), ("frontend", "Frontend CSV"))
    total = sum(counts.values())
    if not total:
        raise SystemExit("No tests found. Configure the test build before generating the chart.")
    body = [label(32, 65, f"{total} registrations in the configured CTest build")]
    scale = 445 / max(counts.values())
    for index, (key, name) in enumerate(suites):
        y = 93 + index * 38
        width = round(scale * counts[key])
        body.append(label(32, y + 15, name, color=INK))
        body.append(f'<rect x="167" y="{y}" width="{width}" height="22" rx="4" fill="#287c6b"/>')
        body.append(label(179 + width, y + 15, counts[key], color=INK, bold=True))
    body.append(label(32, 266, "Counts show test cases rather than a code coverage percentage."))
    description = ", ".join(f"{name}: {counts[key]}" for key, name in suites)
    save("test-inventory.svg", "Automated test inventory", description, body, 286)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--test-build", type=Path, default=ROOT / "build" / "tests")
    parser.add_argument("--config", default="Release")
    args = parser.parse_args()
    fixture_counts()
    test_inventory(args.test_build, args.config)
