#!/usr/bin/env python3
"""Generate Freedesktop hicolor SVG (and optional PNG) icons for ZZhuyin Linux."""

import argparse
import pathlib
from xml.sax.saxutils import escape

PALETTES = {
    "zzhuyin": {
        "outer": "#134E4A",
        "rim": "#99F6E4",
        "bg": "#F0FDFA",
        "fg": "#0F766E",
        "glyph": "ㄅ",
    },
    "zzhuyin-trad": {
        "outer": "#134E4A",
        "rim": "#99F6E4",
        "bg": "#F0FDFA",
        "fg": "#0F766E",
        "glyph": "ㄅ",
    },
    "zzhuyin-simp": {
        "outer": "#7C2D12",
        "rim": "#FED7AA",
        "bg": "#FFF7ED",
        "fg": "#C2410C",
        "glyph": "简",
    },
    "zzhuyin-en": {
        "outer": "#334155",
        "rim": "#CBD5E1",
        "bg": "#F1F5F9",
        "fg": "#334155",
        "glyph": "英",
    },
}


def render_keycap_svg(palette: dict) -> str:
    glyph = escape(palette["glyph"])
    return f"""<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">
  <rect x="2" y="2" width="60" height="60" rx="10" ry="10" fill="{palette['outer']}"/>
  <rect x="6" y="6" width="52" height="52" rx="7" ry="7" fill="{palette['rim']}"/>
  <rect x="9" y="9" width="46" height="46" rx="5" ry="5" fill="{palette['bg']}"/>
  <text x="32" y="34"
        text-anchor="middle"
        dominant-baseline="central"
        font-family="Noto Sans CJK TC, Noto Sans CJK SC, WenQuanYi Micro Hei, sans-serif"
        font-size="34"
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
