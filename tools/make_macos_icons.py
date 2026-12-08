#!/usr/bin/env python3
"""Convert Windows zzhuyin.ico ('Z' brand icon) to pre-built macOS .icns and HiDPI .tiff."""

import argparse
import pathlib
import struct
import subprocess
import tempfile


def extract_ico_pngs(ico_path: pathlib.Path) -> dict[int, bytes]:
    data = ico_path.read_bytes()
    _, _, count = struct.unpack("<HHH", data[:6])
    frames: dict[int, bytes] = {}
    for i in range(count):
        w, _h, _cols, _res, _planes, _bpp, size, offset = struct.unpack(
            "<BBBBHHII", data[6 + i * 16 : 6 + (i + 1) * 16]
        )
        w = 256 if w == 0 else w
        frame = data[offset : offset + size]
        if frame[:4] != b"\x89PNG":
            raise ValueError(f"Expected PNG-encoded frame in {ico_path} for {w}x{w}")
        frames[w] = frame
    return frames


def main() -> int:
    repo_root = pathlib.Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--ico",
        default=str(repo_root / "src/tsf/zzhuyin.ico"),
        help="Path to Windows 'Z' .ico (default: src/tsf/zzhuyin.ico)",
    )
    parser.add_argument(
        "--out-dir",
        default=str(repo_root / "src/macos/Resources"),
        help="Output directory for macOS .icns and .tiff icons",
    )
    args = parser.parse_args()

    out_dir = pathlib.Path(args.out_dir).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    frames = extract_ico_pngs(pathlib.Path(args.ico))

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = pathlib.Path(tmp)
        iconset_dir = tmp_dir / "zzhuyin.iconset"
        iconset_dir.mkdir(parents=True, exist_ok=True)

        (iconset_dir / "icon_16x16.png").write_bytes(frames[16])
        (iconset_dir / "icon_16x16@2x.png").write_bytes(frames[32])
        (iconset_dir / "icon_32x32.png").write_bytes(frames[32])
        (iconset_dir / "icon_32x32@2x.png").write_bytes(frames[64])
        (iconset_dir / "icon_128x128.png").write_bytes(frames[128])
        (iconset_dir / "icon_128x128@2x.png").write_bytes(frames[256])
        (iconset_dir / "icon_256x256.png").write_bytes(frames[256])
        subprocess.run(
            [
                "sips",
                "-z",
                "512",
                "512",
                str(iconset_dir / "icon_256x256.png"),
                "--out",
                str(iconset_dir / "icon_256x256@2x.png"),
            ],
            check=True,
            stdout=subprocess.DEVNULL,
        )
        subprocess.run(
            ["iconutil", "-c", "icns", str(iconset_dir), "-o", str(out_dir / "zzhuyin.icns")],
            check=True,
        )

        p1 = tmp_dir / "menu_1x.png"
        p2 = tmp_dir / "menu_2x.png"
        p1.write_bytes(frames[16])
        p2.write_bytes(frames[32])
        subprocess.run(
            [
                "tiffutil",
                "-cathidpicheck",
                str(p1),
                str(p2),
                "-out",
                str(out_dir / "zzhuyin_menu.tiff"),
            ],
            check=True,
            stdout=subprocess.DEVNULL,
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
