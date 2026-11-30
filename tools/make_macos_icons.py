#!/usr/bin/env python3
"""Generate macOS .icns and HiDPI full-color menu bar .tiff icons (Traditional ㄅ & Simplified 简)."""

import argparse
import pathlib
import subprocess
import tempfile

SWIFT_RENDER_SIMPLIFIED = r"""
import AppKit

let args = CommandLine.arguments
guard args.count == 3 else { exit(1) }
let out1x = args[1]
let out2x = args[2]

func hexColor(_ rgb: UInt32) -> NSColor {
    return NSColor(
        srgbRed: CGFloat((rgb >> 16) & 0xFF) / 255.0,
        green: CGFloat((rgb >> 8) & 0xFF) / 255.0,
        blue: CGFloat(rgb & 0xFF) / 255.0,
        alpha: 1.0
    )
}

func renderSimplifiedIcon(px: Int, path: String) {
    let size = NSSize(width: 16, height: 16)
    guard let rep = NSBitmapImageRep(
        bitmapDataPlanes: nil,
        pixelsWide: px,
        pixelsHigh: px,
        bitsPerSample: 8,
        samplesPerPixel: 4,
        hasAlpha: true,
        isPlanar: false,
        colorSpaceName: .deviceRGB,
        bytesPerRow: 0,
        bitsPerPixel: 0
    ) else { exit(2) }
    rep.size = size

    NSGraphicsContext.saveGraphicsState()
    guard let ctx = NSGraphicsContext(bitmapImageRep: rep) else { exit(3) }
    NSGraphicsContext.current = ctx
    ctx.shouldAntialias = true

    // Warm Terracotta / Cream keycap matching Windows LangBarButton simplified icon
    let outerBorder = hexColor(0x7C2D12)
    let innerRim    = hexColor(0xFED7AA)
    let innerBg     = hexColor(0xFFF7ED)
    let glyphColor  = hexColor(0xC2410C)

    outerBorder.setFill()
    NSRect(x: 0, y: 0, width: 16, height: 16).fill()

    innerRim.setFill()
    NSRect(x: 1.25, y: 1.25, width: 13.5, height: 13.5).fill()

    innerBg.setFill()
    NSRect(x: 2.0, y: 2.0, width: 12.0, height: 12.0).fill()

    let glyph = "简" as NSString
    let font = NSFont(name: "PingFangSC-Semibold", size: 10.5)
        ?? NSFont.systemFont(ofSize: 10.5, weight: .bold)
    let attrs: [NSAttributedString.Key: Any] = [
        .font: font,
        .foregroundColor: glyphColor,
    ]
    let sz = glyph.size(withAttributes: attrs)
    let pt = NSPoint(
        x: floor((size.width - sz.width) * 0.5),
        y: floor((size.height - sz.height) * 0.5) + 0.5
    )
    glyph.draw(at: pt, withAttributes: attrs)

    NSGraphicsContext.restoreGraphicsState()

    guard let png = rep.representation(using: .png, properties: [:]) else { exit(4) }
    do {
        try png.write(to: URL(fileURLWithPath: path))
    } catch {
        exit(5)
    }
}

renderSimplifiedIcon(px: 16, path: out1x)
renderSimplifiedIcon(px: 32, path: out2x)
"""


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
    menu_simp_tiff_out = out_dir / "zzhuyin_menu_simp.tiff"

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = pathlib.Path(tmp)
        base_png = tmp_dir / "base.png"
        iconset_dir = tmp_dir / "zzhuyin.iconset"
        iconset_dir.mkdir(parents=True, exist_ok=True)

        # 1. Convert source Windows .ico to PNG (full-color teal-framed ㄅ icon)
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

        # 2. Traditional Chinese full-color HiDPI TIFF (16x16 @1x + 32x32 @2x)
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

        # 3. Simplified Chinese full-color HiDPI TIFF (warm terracotta 简, 16x16 @1x + 32x32 @2x)
        swift_script = tmp_dir / "render_simp.swift"
        swift_script.write_text(SWIFT_RENDER_SIMPLIFIED, encoding="utf-8")
        simp_1x = tmp_dir / "simp_1x.png"
        simp_2x = tmp_dir / "simp_2x.png"
        subprocess.run(["swift", str(swift_script), str(simp_1x), str(simp_2x)], check=True)
        subprocess.run(
            [
                "tiffutil",
                "-cathidpicheck",
                str(simp_1x),
                str(simp_2x),
                "-out",
                str(menu_simp_tiff_out),
            ],
            check=True,
            stdout=subprocess.DEVNULL,
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
