#!/usr/bin/env python3
"""Builds the printable Keepsake guide (#46): a one-sheet, fold-in-half booklet for US Letter.

The page is `guide.html` next to this script. Placeholders in it:

    {{sprite:NAME}}   a mascot from tools/draw_mascots.py (e.g. hello, mochi_happy), as crisp SVG
    {{prop:NAME}}     a small prop (heart, heart_outline, sparkle, flower), as crisp SVG
    {{font:PATH}}     a font file under fonts/, as a file:// URL

    python3 tools/print/build_guide.py                 # writes docs/print/keepsake-guide.pdf
    python3 tools/print/build_guide.py --png out-dir   # also writes one PNG per side, for review

Rendering uses Node + Playwright (Chromium), which is preinstalled in cloud sessions; elsewhere
run `npm i -g playwright && npx playwright install chromium` once.

Printing: double-sided, "flip on short edge", landscape, at 100% / "actual size". Fold in half
with the cover outside.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from urllib.parse import quote

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(REPO / "tools"))

import draw_mascots  # noqa: E402

OUT_PDF = REPO / "docs" / "print" / "keepsake-guide.pdf"

RENDER_JS = r"""
const { chromium } = require('playwright');
(async () => {
  const [html, pdf, pngDir] = process.argv.slice(2);
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 1056, height: 816 }, deviceScaleFactor: 2 });
  await page.goto('file://' + html);
  await page.evaluate(() => document.fonts.ready);
  await page.pdf({ path: pdf, width: '11in', height: '8.5in', printBackground: true, preferCSSPageSize: true });
  if (pngDir) {
    const sides = await page.$$('.side');
    for (let i = 0; i < sides.length; i++) {
      await sides[i].screenshot({ path: `${pngDir}/side-${i + 1}.png` });
    }
  }
  await browser.close();
})().catch((e) => { console.error(e); process.exit(1); });
"""


def grid_to_svg(grid: draw_mascots.Grid, css_class: str) -> str:
    """One <rect> per horizontal run of ink, so the art stays sharp at any print size."""
    rects = []
    for y in range(grid.h):
        x = 0
        while x < grid.w:
            if grid.ink[y][x]:
                start = x
                while x < grid.w and grid.ink[y][x]:
                    x += 1
                rects.append(f'<rect x="{start}" y="{y}" width="{x - start}" height="1"/>')
            else:
                x += 1
    return (
        f'<svg class="{css_class}" viewBox="0 0 {grid.w} {grid.h}" shape-rendering="crispEdges" '
        f'xmlns="http://www.w3.org/2000/svg" aria-hidden="true">{"".join(rects)}</svg>'
    )


def props() -> dict[str, draw_mascots.Grid]:
    return {
        "heart": draw_mascots.heart(True),
        "heart_outline": draw_mascots.heart(False),
        "sparkle": draw_mascots.sparkle(),
        "flower": draw_mascots.flower(),
    }


def fill(template: str) -> str:
    sprites = draw_mascots.compose()
    small = props()

    def replace(match: re.Match[str]) -> str:
        kind, name = match.group(1), match.group(2)
        if kind == "sprite":
            return grid_to_svg(sprites[name], f"sprite sprite-{name}")
        if kind == "prop":
            return grid_to_svg(small[name], f"prop prop-{name}")
        path = REPO / "fonts" / name
        if not path.exists():
            raise SystemExit(f"missing font: {path}")
        return "file://" + quote(str(path))

    return re.sub(r"\{\{(sprite|prop|font):([^}]+)\}\}", replace, template)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=Path, default=OUT_PDF, help=f"PDF path (default: {OUT_PDF.relative_to(REPO)})")
    parser.add_argument("--png", type=Path, help="also write side-1.png / side-2.png here, for review")
    options = parser.parse_args()

    html = fill((HERE / "guide.html").read_text(encoding="utf-8"))
    options.out.parent.mkdir(parents=True, exist_ok=True)
    if options.png:
        options.png.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        page = Path(tmp) / "guide.html"
        page.write_text(html, encoding="utf-8")
        script = Path(tmp) / "render.js"
        script.write_text(RENDER_JS, encoding="utf-8")
        args = ["node", str(script), str(page), str(options.out.resolve())]
        if options.png:
            args.append(str(options.png.resolve()))
        subprocess.run(args, check=True, cwd=tmp)
    print(f"wrote {options.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
