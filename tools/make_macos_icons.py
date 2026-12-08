#!/usr/bin/env python3
"""Generate macOS .icns and HiDPI full-color menu bar .tiff icons (Traditional ㄅ & Simplified 簡)."""

import argparse
import pathlib
import subprocess
import tempfile

SWIFT_RENDER_ICONS = r"""
import AppKit

let args = CommandLine.arguments
guard args.count == 6 else { exit(1) }
let trad1x = args[1]
let trad2x = args[2]
let simp1x = args[3]
let simp2x = args[4]
let app512 = args[5]

func hexColor(_ rgb: UInt32) -> NSColor {
    return NSColor(
        srgbRed: CGFloat((rgb >> 16) & 0xFF) / 255.0,
        green: CGFloat((rgb >> 8) & 0xFF) / 255.0,
        blue: CGFloat(rgb & 0xFF) / 255.0,
        alpha: 1.0
    )
}

func renderKeycapIcon(
    px: Int,
    ptSize: CGFloat,
    outerHex: UInt32,
    rimHex: UInt32,
    topHex: UInt32,
    bottomHex: UInt32,
    glyphHex: UInt32,
    glyphText: String,
    path: String
) {
    let size = NSSize(width: ptSize, height: ptSize)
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

    let s = ptSize / 16.0
    let outerBorder = hexColor(outerHex)
    let innerRim    = hexColor(rimHex)
    let faceTop     = hexColor(topHex)
    let faceBottom  = hexColor(bottomHex)
    let glyphColor  = hexColor(glyphHex)

    let outer = NSBezierPath(
        roundedRect: NSRect(x: 0.25 * s, y: 0.25 * s, width: ptSize - 0.5 * s, height: ptSize - 0.5 * s),
        xRadius: 3.0 * s,
        yRadius: 3.0 * s
    )
    outerBorder.setFill()
    outer.fill()

    let rim = NSBezierPath(
        roundedRect: NSRect(x: 1.0 * s, y: 1.0 * s, width: ptSize - 2.0 * s, height: ptSize - 2.0 * s),
        xRadius: 2.4 * s,
        yRadius: 2.4 * s
    )
    innerRim.setFill()
    rim.fill()

    let faceInset = 1.65 * s
    let inner = NSBezierPath(
        roundedRect: NSRect(x: faceInset, y: faceInset, width: ptSize - faceInset * 2.0, height: ptSize - faceInset * 2.0),
        xRadius: 1.8 * s,
        yRadius: 1.8 * s
    )
    if let grad = NSGradient(starting: faceTop, ending: faceBottom) {
        grad.draw(in: inner, angle: -90.0)
    } else {
        faceTop.setFill()
        inner.fill()
    }

    let glyph = glyphText as NSString
    let fontSize = 10.5 * s
    let font = NSFont(name: "PingFangTC-Semibold", size: fontSize)
        ?? NSFont.systemFont(ofSize: fontSize, weight: .heavy)
    let attrs: [NSAttributedString.Key: Any] = [
        .font: font,
        .foregroundColor: glyphColor,
    ]
    let sz = glyph.size(withAttributes: attrs)
    let pt = NSPoint(
        x: floor((size.width - sz.width) * 0.5),
        y: floor((size.height - sz.height) * 0.5) + 0.5 * s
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

// Traditional ㄅ (teal keycap)
renderKeycapIcon(px: 16,  ptSize: 16,  outerHex: 0x134E4A, rimHex: 0x99F6E4, topHex: 0xF7FFFD, bottomHex: 0xCCFBF1, glyphHex: 0x0D5E58, glyphText: "ㄅ", path: trad1x)
renderKeycapIcon(px: 32,  ptSize: 16,  outerHex: 0x134E4A, rimHex: 0x99F6E4, topHex: 0xF7FFFD, bottomHex: 0xCCFBF1, glyphHex: 0x0D5E58, glyphText: "ㄅ", path: trad2x)

// Simplified 簡 (warm terracotta keycap)
renderKeycapIcon(px: 16,  ptSize: 16,  outerHex: 0x7C2D12, rimHex: 0xFED7AA, topHex: 0xFFFBF5, bottomHex: 0xFFEDD5, glyphHex: 0x9A3412, glyphText: "簡", path: simp1x)
renderKeycapIcon(px: 32,  ptSize: 16,  outerHex: 0x7C2D12, rimHex: 0xFED7AA, topHex: 0xFFFBF5, bottomHex: 0xFFEDD5, glyphHex: 0x9A3412, glyphText: "簡", path: simp2x)

// App bundle icon (512x512 Traditional ㄅ, used for zzhuyin.icns)
renderKeycapIcon(px: 512, ptSize: 512, outerHex: 0x134E4A, rimHex: 0x99F6E4, topHex: 0xF7FFFD, bottomHex: 0xCCFBF1, glyphHex: 0x0D5E58, glyphText: "ㄅ", path: app512)
"""


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--ico", required=False, help="Legacy unused argument kept for build compatibility")
    parser.add_argument("--out-dir", required=True, help="Output directory for generated icons")
    args = parser.parse_args()

    out_dir = pathlib.Path(args.out_dir).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    icns_out = out_dir / "zzhuyin.icns"
    menu_tiff_out = out_dir / "zzhuyin_menu.tiff"
    menu_simp_tiff_out = out_dir / "zzhuyin_menu_simp.tiff"

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = pathlib.Path(tmp)
        iconset_dir = tmp_dir / "zzhuyin.iconset"
        iconset_dir.mkdir(parents=True, exist_ok=True)

        # 1. Render Traditional ㄅ and Simplified 簡 keycap icons via AppKit
        swift_script = tmp_dir / "render_icons.swift"
        swift_script.write_text(SWIFT_RENDER_ICONS, encoding="utf-8")
        trad_1x = tmp_dir / "trad_1x.png"
        trad_2x = tmp_dir / "trad_2x.png"
        simp_1x = tmp_dir / "simp_1x.png"
        simp_2x = tmp_dir / "simp_2x.png"
        app_512 = tmp_dir / "app_512.png"
        subprocess.run(
            ["swift", str(swift_script), str(trad_1x), str(trad_2x), str(simp_1x), str(simp_2x), str(app_512)],
            check=True,
        )

        # 2. Build zzhuyin.icns from the 512x512 Traditional ㄅ icon
        for sz in (16, 32, 128, 256):
            subprocess.run(
                ["sips", "-z", str(sz), str(sz), str(app_512), "--out", str(iconset_dir / f"icon_{sz}x{sz}.png")],
                check=True,
                stdout=subprocess.DEVNULL,
            )
            sz2 = sz * 2
            subprocess.run(
                ["sips", "-z", str(sz2), str(sz2), str(app_512), "--out", str(iconset_dir / f"icon_{sz}x{sz}@2x.png")],
                check=True,
                stdout=subprocess.DEVNULL,
            )

        subprocess.run(
            ["iconutil", "-c", "icns", str(iconset_dir), "-o", str(icns_out)],
            check=True,
        )

        # 3. Traditional Chinese full-color HiDPI TIFF (teal ㄅ, 16x16 @1x + 32x32 @2x)
        subprocess.run(
            [
                "tiffutil",
                "-cathidpicheck",
                str(trad_1x),
                str(trad_2x),
                "-out",
                str(menu_tiff_out),
            ],
            check=True,
            stdout=subprocess.DEVNULL,
        )

        # 4. Simplified Chinese full-color HiDPI TIFF (warm terracotta 簡, 16x16 @1x + 32x32 @2x)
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
