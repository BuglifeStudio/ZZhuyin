#!/usr/bin/env python3
"""Generate high-definition multi-resolution Windows .ico files for ZZhuyin (16..256px, incl. 128x128)."""

import argparse
import io
import math
import pathlib
import struct
from PIL import Image, ImageDraw, ImageFilter, ImageFont


def _hex_rgb(val: int) -> tuple[int, int, int]:
    return ((val >> 16) & 0xFF, (val >> 8) & 0xFF, val & 0xFF)


def _lerp_rgb(a: tuple[int, int, int], b: tuple[int, int, int], t: float) -> tuple[int, int, int, int]:
    ct = max(0.0, min(1.0, t))
    return (
        int(round(a[0] + (b[0] - a[0]) * ct)),
        int(round(a[1] + (b[1] - a[1]) * ct)),
        int(round(a[2] + (b[2] - a[2]) * ct)),
        255,
    )


def render_master_1024() -> Image.Image:
    """Render a 1024x1024 supersampled Deep Teal rounded-keycap 'Z' brand icon."""
    size = 1024
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # 1. Outer deep teal keycap silhouette (#114B47)
    draw.rounded_rectangle([24, 24, size - 25, size - 25], radius=216, fill=(17, 75, 71, 255))

    # 2. Inner luminous mint-teal bevel rim (#4EC4B6 -> #26948B)
    rim_mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(rim_mask).rounded_rectangle(
        [68, 68, size - 69, size - 69], radius=178, fill=255
    )
    rim_grad = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    rim_px = rim_grad.load()
    for y in range(68, size - 68):
        t = (y - 68) / float(size - 136)
        col = _lerp_rgb((78, 196, 182), (38, 148, 139), t)
        for x in range(68, size - 68):
            rim_px[x, y] = col
    img.paste(rim_grad, (0, 0), rim_mask)

    # 3. Inner keycap face with subtle top-lit teal gradient (#148A81 -> #09605A)
    face_mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(face_mask).rounded_rectangle(
        [104, 104, size - 105, size - 105], radius=146, fill=255
    )
    face_grad = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    face_px = face_grad.load()
    for y in range(104, size - 104):
        t = (y - 104) / float(size - 208)
        col = _lerp_rgb((20, 138, 129), (9, 96, 90), t)
        for x in range(104, size - 104):
            face_px[x, y] = col
    img.paste(face_grad, (0, 0), face_mask)

    # 4. Crisp bold rounded-stroke "Z" glyph with soft drop shadow
    def draw_z_layer(color: tuple[int, int, int, int], dy: int = 0) -> Image.Image:
        layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        d = ImageDraw.Draw(layer)
        x0, x1 = 248, 776
        y0, y1 = 236 + dy, 788 + dy
        stroke = 148
        rad = stroke // 2

        d.rounded_rectangle([x0 - rad, y0 - rad, x1 + rad, y0 + rad], radius=rad, fill=color)
        d.rounded_rectangle([x0 - rad, y1 - rad, x1 + rad, y1 + rad], radius=rad, fill=color)
        dx = x0 - x1
        dy_seg = y1 - y0
        length = math.hypot(dx, dy_seg)
        nx = -dy_seg / length * (stroke * 0.52)
        ny = dx / length * (stroke * 0.52)
        poly = [
            (x1 + nx, y0 + ny),
            (x1 - nx, y0 - ny),
            (x0 - nx, y1 - ny),
            (x0 + nx, y1 + ny),
        ]
        d.polygon(poly, fill=color)
        return layer

    shadow = draw_z_layer((6, 46, 43, 145), dy=24).filter(ImageFilter.GaussianBlur(radius=14))
    img = Image.alpha_composite(img, shadow)

    z_glyph = draw_z_layer((248, 251, 251, 255), dy=0)
    img = Image.alpha_composite(img, z_glyph)
    return img


def _load_cjk_font(px_size: int) -> ImageFont.FreeTypeFont:
    for path in (
        "C:/Windows/Fonts/msjhbd.ttc",
        "C:/Windows/Fonts/msjh.ttc",
        "C:/Windows/Fonts/mingliub.ttc",
    ):
        if pathlib.Path(path).exists():
            return ImageFont.truetype(path, px_size)
    return ImageFont.load_default()


def render_mode_master_1024(is_native: bool, is_full_shape: bool, is_simplified: bool) -> Image.Image:
    """Render a 1024x1024 supersampled square full-bleed mode icon (ㄅ / 簡 / 英, half/full)."""
    size = 1024
    s = size / 128.0  # 8x supersampling relative to 128x128 reference
    simplified_native = is_native and is_simplified
    english_full_shape = (not is_native) and is_full_shape

    if english_full_shape:
        outer_rgb = _hex_rgb(0x92400E)
        rim_rgb = _hex_rgb(0xF59E0B)
        face_top = _hex_rgb(0x334155)
        face_bot = _hex_rgb(0x0F172A)
        glyph_rgb = _hex_rgb(0xFEF3C7)
        shadow_rgba = (*_hex_rgb(0x020617), 90)
    elif not is_native:
        outer_rgb = _hex_rgb(0x334155)
        rim_rgb = _hex_rgb(0xCBD5E1)
        face_top = _hex_rgb(0xF8FAFC)
        face_bot = _hex_rgb(0xE2E8F0)
        glyph_rgb = _hex_rgb(0x1E293B)
        shadow_rgba = (*_hex_rgb(0x0F172A), 36)
    elif simplified_native:
        outer_rgb = _hex_rgb(0x7C2D12)
        rim_rgb = _hex_rgb(0xFED7AA)
        face_top = _hex_rgb(0xFFFBF5)
        face_bot = _hex_rgb(0xFFEDD5)
        glyph_rgb = _hex_rgb(0x9A3412)
        shadow_rgba = (*_hex_rgb(0x7C2D12), 40)
    else:
        outer_rgb = _hex_rgb(0x134E4A)
        rim_rgb = _hex_rgb(0x99F6E4)
        face_top = _hex_rgb(0xF7FFFD)
        face_bot = _hex_rgb(0xCCFBF1)
        glyph_rgb = _hex_rgb(0x0D5E58)
        shadow_rgba = (*_hex_rgb(0x134E4A), 40)

    glyph = "英" if not is_native else ("簡" if simplified_native else "ㄅ")
    dot_rgb = _hex_rgb(0x0D9488 if simplified_native else 0xF59E0B)
    dot_ring_rgb = _hex_rgb(0x0F172A) if english_full_shape else face_top

    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # 1. Square full-bleed outer border (no rounded corners)
    draw.rectangle([0, 0, size - 1, size - 1], fill=(*outer_rgb, 255))

    # 2. Thin crisp inner highlight rim
    r_pad = round(4 * s)
    draw.rectangle([r_pad, r_pad, size - 1 - r_pad, size - 1 - r_pad], fill=(*rim_rgb, 255))

    # 3. Inner square face with top-to-bottom gradient (maximizes glyph area)
    f_pad = round((8 if english_full_shape else 7) * s)
    face_grad = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    face_px = face_grad.load()
    for y in range(f_pad, size - f_pad):
        t = (y - f_pad) / float(size - 2 * f_pad)
        col = _lerp_rgb(face_top, face_bot, t)
        for x in range(f_pad, size - f_pad):
            face_px[x, y] = col
    img.paste(face_grad, (f_pad, f_pad, size - f_pad, size - f_pad) if False else (0, 0))
    # Mask-paste only the inner face rectangle
    face_mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(face_mask).rectangle([f_pad, f_pad, size - 1 - f_pad, size - 1 - f_pad], fill=255)
    img.paste(face_grad, (0, 0), face_mask)

    # 4. Large glyph filling almost the entire face, optically centered
    target_span = round(104 * s)
    font_px = round(104 * s)
    font = _load_cjk_font(font_px)
    probe = Image.new("L", (size, size), 0)
    ImageDraw.Draw(probe).text((size // 2, size // 2), glyph, font=font, anchor="mm", fill=255)
    bbox = probe.getbbox()
    if bbox:
        gw = bbox[2] - bbox[0]
        gh = bbox[3] - bbox[1]
        max_dim = max(gw, gh)
        if max_dim > 0:
            font_px = max(16, int(round(font_px * (target_span / float(max_dim)))))
            font = _load_cjk_font(font_px)
            probe = Image.new("L", (size, size), 0)
            ImageDraw.Draw(probe).text((size // 2, size // 2), glyph, font=font, anchor="mm", fill=255)
            bbox = probe.getbbox()
    if bbox:
        gw = bbox[2] - bbox[0]
        gh = bbox[3] - bbox[1]
        dx = (size - gw) // 2 - bbox[0]
        dy = (size - gh) // 2 - bbox[1]
    else:
        dx, dy = 0, 0

    sh_layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    ImageDraw.Draw(sh_layer).text(
        (size // 2 + dx, size // 2 + dy + round(2.0 * s)),
        glyph,
        font=font,
        anchor="mm",
        fill=shadow_rgba,
    )
    img = Image.alpha_composite(img, sh_layer)

    fg_layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    ImageDraw.Draw(fg_layer).text(
        (size // 2 + dx, size // 2 + dy),
        glyph,
        font=font,
        anchor="mm",
        fill=(*glyph_rgb, 255),
    )
    img = Image.alpha_composite(img, fg_layer)

    # 5. Full-shape circular badge in bottom-left corner
    if is_full_shape:
        cx = 24.0 * s
        cy = 104.0 * s
        ring_r = 14.5 * s
        dot_r = 11.5 * s
        badge_layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        bd = ImageDraw.Draw(badge_layer)
        bd.ellipse([cx - ring_r, cy - ring_r, cx + ring_r, cy + ring_r], fill=(*dot_ring_rgb, 255))
        bd.ellipse([cx - dot_r, cy - dot_r, cx + dot_r, cy + dot_r], fill=(*dot_rgb, 255))
        img = Image.alpha_composite(img, badge_layer)

    return img


def encode_png(im: Image.Image) -> bytes:
    buf = io.BytesIO()
    im.save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def write_ico(master: Image.Image, out_path: pathlib.Path, sizes: list[int]) -> None:
    frames: list[tuple[int, bytes]] = []
    for sz in sizes:
        resized = master.resize((sz, sz), Image.Resampling.LANCZOS)
        frames.append((sz, encode_png(resized)))

    count = len(frames)
    header = struct.pack("<HHH", 0, 1, count)
    offset = 6 + 16 * count
    entries = bytearray()
    payload = bytearray()
    for sz, data in frames:
        dim = 0 if sz >= 256 else sz
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset)
        payload += data
        offset += len(data)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(header + bytes(entries) + bytes(payload))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", required=False, help="Output brand Z .ico file path")
    parser.add_argument("--modes-dir", required=False, help="Output directory for 6 mode .ico files")
    parser.add_argument("--preview-128", default="", help="Optional 128x128 PNG preview path for brand icon")
    args = parser.parse_args()

    sizes = [16, 24, 32, 48, 64, 128, 256]

    if args.out:
        master = render_master_1024()
        write_ico(master, pathlib.Path(args.out), sizes)
        if args.preview_128:
            p = pathlib.Path(args.preview_128)
            p.parent.mkdir(parents=True, exist_ok=True)
            master.resize((128, 128), Image.Resampling.LANCZOS).save(p, format="PNG")

    if args.modes_dir:
        modes_dir = pathlib.Path(args.modes_dir)
        modes_dir.mkdir(parents=True, exist_ok=True)
        specs = [
            ("mode_trad_half.ico", True, False, False),
            ("mode_trad_full.ico", True, True, False),
            ("mode_simp_half.ico", True, False, True),
            ("mode_simp_full.ico", True, True, True),
            ("mode_en_half.ico", False, False, False),
            ("mode_en_full.ico", False, True, False),
        ]
        for filename, is_native, is_full, is_simp in specs:
            m = render_mode_master_1024(is_native, is_full, is_simp)
            write_ico(m, modes_dir / filename, sizes)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
