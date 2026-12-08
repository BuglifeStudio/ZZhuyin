#!/usr/bin/env python3
"""Generate Freedesktop hicolor SVG (and optional PNG) icons for ZZhuyin Linux."""

import argparse
import pathlib
from xml.sax.saxutils import escape

PALETTES = {
    "zzhuyin": {
        "outer": "#134E4A",
        "rim": "#99F6E4",
        "bg_top": "#F7FFFD",
        "bg_bottom": "#CCFBF1",
        "fg": "#0D5E58",
        "glyph": "ㄅ",
    },
    "zzhuyin-trad": {
        "outer": "#134E4A",
        "rim": "#99F6E4",
        "bg_top": "#F7FFFD",
        "bg_bottom": "#CCFBF1",
        "fg": "#0D5E58",
        "glyph": "ㄅ",
    },
    "zzhuyin-simp": {
        "outer": "#7C2D12",
        "rim": "#FED7AA",
        "bg_top": "#FFFBF5",
        "bg_bottom": "#FFEDD5",
        "fg": "#9A3412",
        "glyph": "簡",
    },
    "zzhuyin-en": {
        "outer": "#334155",
        "rim": "#CBD5E1",
        "bg_top": "#F8FAFC",
        "bg_bottom": "#E2E8F0",
        "fg": "#1E293B",
        "glyph": "英",
    },
}


def render_keycap_svg(palette: dict) -> str:
    glyph = escape(palette["glyph"])
    return f"""<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="128" height="128">
  <defs>
    <linearGradient id="faceGrad" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0%" stop-color="{palette['bg_top']}"/>
      <stop offset="100%" stop-color="{palette['bg_bottom']}"/>
    </linearGradient>
  </defs>
  <rect x="2" y="2" width="124" height="124" rx="24" ry="24" fill="{palette['outer']}"/>
  <rect x="8" y="8" width="112" height="112" rx="19" ry="19" fill="{palette['rim']}"/>
  <rect x="13" y="13" width="102" height="102" rx="15" ry="15" fill="url(#faceGrad)"/>
  <text x="64" y="68"
        text-anchor="middle"
        dominant-baseline="central"
        font-family="Noto Sans CJK TC, Noto Sans CJK SC, WenQuanYi Micro Hei, sans-serif"
        font-size="70"
        font-weight="700"
        fill="{palette['fg']}">{glyph}</text>
</svg>
"""


def try_generate_pngs(ico_path: pathlib.Path, hicolor_dir: pathlib.Path) -> bool:
    if not ico_path.exists():
        return False
    try:
        from PIL import Image  # type: ignore
    except ImportError:
        return False

    with Image.open(ico_path) as src_img:
        base = src_img.convert("RGBA")
        for size in (16, 24, 32, 48, 64, 128):
            out_path = hicolor_dir / f"{size}x{size}" / "apps" / "zzhuyin.png"
            out_path.parent.mkdir(parents=True, exist_ok=True)
            resized = base.resize((size, size), Image.Resampling.LANCZOS)
            resized.save(out_path, format="PNG")
    return True


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out-dir", required=True, help="Output directory (will contain hicolor/)")
    parser.add_argument("--ico", default="src/tsf/zzhuyin.ico", help="Optional source .ico for PNG apps icon")
    parser.add_argument("--png", action="store_true", help="Also generate PNG icons if Pillow is available")
    args = parser.parse_args()

    out_dir = pathlib.Path(args.out_dir).resolve()
    hicolor_dir = out_dir / "hicolor"
    apps_svg_dir = hicolor_dir / "scalable" / "apps"
    status_svg_dir = hicolor_dir / "scalable" / "status"
    apps_svg_dir.mkdir(parents=True, exist_ok=True)
    status_svg_dir.mkdir(parents=True, exist_ok=True)

    (apps_svg_dir / "zzhuyin.svg").write_text(
        render_keycap_svg(PALETTES["zzhuyin"]), encoding="utf-8"
    )
    for name in ("zzhuyin-trad", "zzhuyin-simp", "zzhuyin-en"):
        (status_svg_dir / f"{name}.svg").write_text(
            render_keycap_svg(PALETTES[name]), encoding="utf-8"
        )

    ico_path = pathlib.Path(args.ico)
    if args.png or ico_path.exists():
        try_generate_pngs(ico_path, hicolor_dir)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
