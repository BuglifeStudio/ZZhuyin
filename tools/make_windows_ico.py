#!/usr/bin/env python3
"""Generate a high-definition multi-resolution Windows .ico for ZZhuyin (16..256px, incl. 128x128)."""

import argparse
import io
import math
import pathlib
import struct
from PIL import Image, ImageDraw, ImageFilter


def render_master_1024() -> Image.Image:
    """Render a 1024x1024 supersampled Deep Teal rounded-keycap 'Z' brand icon."""
    size = 1024
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # 1. Outer deep teal keycap silhouette (#114B47)
    draw.rounded_rectangle([24, 24, size - 25, size - 25], radius=216, fill=(17, 75, 71, 255))

    # 2. Inner luminous mint-teal bevel rim (#38A89D -> subtle vertical gradient)
    rim_mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(rim_mask).rounded_rectangle(
        [68, 68, size - 69, size - 69], radius=178, fill=255
    )
    rim_grad = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    rim_px = rim_grad.load()
    for y in range(68, size - 68):
        t = (y - 68) / float(size - 136)
        r = int(round(78 + (38 - 78) * t))
        g = int(round(196 + (148 - 196) * t))
        b = int(round(182 + (139 - 182) * t))
        for x in range(68, size - 68):
            rim_px[x, y] = (r, g, b, 255)
    img.paste(rim_grad, (0, 0), rim_mask)

    # 3. Inner keycap face with subtle top-lit teal gradient (#12827A -> #0A5F59)
    face_mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(face_mask).rounded_rectangle(
        [104, 104, size - 105, size - 105], radius=146, fill=255
    )
    face_grad = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    face_px = face_grad.load()
    for y in range(104, size - 104):
        t = (y - 104) / float(size - 208)
        r = int(round(20 + (9 - 20) * t))
        g = int(round(138 + (96 - 138) * t))
        b = int(round(129 + (90 - 129) * t))
        for x in range(104, size - 104):
            face_px[x, y] = (r, g, b, 255)
    img.paste(face_grad, (0, 0), face_mask)

    # 4. Crisp bold rounded-stroke "Z" glyph with soft drop shadow
    def draw_z_layer(color: tuple[int, int, int, int], dy: int = 0) -> Image.Image:
        layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        d = ImageDraw.Draw(layer)
        # Coordinates of the 3 strokes of the rounded Z
        x0, x1 = 248, 776
        y0, y1 = 236 + dy, 788 + dy
        stroke = 148
        rad = stroke // 2

        # Top horizontal bar
        d.rounded_rectangle([x0 - rad, y0 - rad, x1 + rad, y0 + rad], radius=rad, fill=color)
        # Bottom horizontal bar
        d.rounded_rectangle([x0 - rad, y1 - rad, x1 + rad, y1 + rad], radius=rad, fill=color)
        # Diagonal bar (thick polygon with rounded endcaps already covered by bars)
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
    parser.add_argument("--out", required=True, help="Output .ico file path")
    parser.add_argument("--preview-128", default="", help="Optional 128x128 PNG preview path")
    args = parser.parse_args()

    master = render_master_1024()
    sizes = [16, 24, 32, 48, 64, 128, 256]
    write_ico(master, pathlib.Path(args.out), sizes)

    if args.preview_128:
        p = pathlib.Path(args.preview_128)
        p.parent.mkdir(parents=True, exist_ok=True)
        master.resize((128, 128), Image.Resampling.LANCZOS).save(p, format="PNG")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
