#!/usr/bin/env python3
"""Generate macOS .icns and HiDPI full-color menu bar .tiff icons from src/tsf/zzhuyin.ico."""

import argparse
import pathlib
import subprocess
import tempfile


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--ico", required=True, help="Path to source .ico file")
    parser.add_argument("--out-dir", required=True, help="Output directory for generated icons")
    args = parser.parse_args()

    ico_path = pathlib.Path(args.ico).resolve()
    out_dir = pathlib.Path(args.out_dir).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    icns_out = out_dir / "zzhuyin.icns"
    menu_tiff_out = out_dir / "zzhuyin_menu.tiff"

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = pathlib.Path(tmp)
        base_png = tmp_dir / "base.png"
        iconset_dir = tmp_dir / "zzhuyin.iconset"
        iconset_dir.mkdir(parents=True, exist_ok=True)

        # Convert source Windows .ico to PNG (full-color teal-framed ㄅ icon)
        subprocess.run(
            ["sips", "-s", "format", "png", str(ico_path), "--out", str(base_png)],
            check=True,
            stdout=subprocess.DEVNULL,
        )

        for sz in (16, 32, 128, 256):
            subprocess.run(
                ["sips", "-z", str(sz), str(sz), str(base_png), "--out", str(iconset_dir / f"icon_{sz}x{sz}.png")],
                check=True,
                stdout=subprocess.DEVNULL,
            )
            sz2 = sz * 2
            subprocess.run(
                ["sips", "-z", str(sz2), str(sz2), str(base_png), "--out", str(iconset_dir / f"icon_{sz}x{sz}@2x.png")],
                check=True,
                stdout=subprocess.DEVNULL,
            )

        subprocess.run(
            ["iconutil", "-c", "icns", str(iconset_dir), "-o", str(icns_out)],
            check=True,
        )

        # Full-color HiDPI multi-representation TIFF (16x16 @1x + 32x32 @2x)
        subprocess.run(
            [
                "tiffutil",
                "-cathidpicheck",
                str(iconset_dir / "icon_16x16.png"),
                str(iconset_dir / "icon_16x16@2x.png"),
                "-out",
                str(menu_tiff_out),
            ],
            check=True,
            stdout=subprocess.DEVNULL,
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
