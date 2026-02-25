"""Generate hack-trax app icon (ICO) matching the logo design."""
from PIL import Image, ImageDraw
import math


def draw_icon_small(size):
    """Simple blue crosshair on dark grey — optimized for small sizes (16-32px)."""
    img = Image.new("RGBA", (size, size), (30, 34, 46, 255))  # dark grey
    draw = ImageDraw.Draw(img)
    cx, cy = size / 2, size / 2
    blue = (74, 144, 217, 255)  # #4A90D9

    # Circle
    r = size * 0.35
    lw = max(1, round(size / 12))
    draw.ellipse([cx - r, cy - r, cx + r, cy + r], outline=blue, width=lw)

    # Crosshair arms (extend beyond the circle)
    arm_out = size * 0.48
    arm_in = size * 0.18
    draw.line([(cx, cy - arm_out), (cx, cy - arm_in)], fill=blue, width=lw)
    draw.line([(cx, cy + arm_in), (cx, cy + arm_out)], fill=blue, width=lw)
    draw.line([(cx - arm_out, cy), (cx - arm_in, cy)], fill=blue, width=lw)
    draw.line([(cx + arm_in, cy), (cx + arm_out, cy)], fill=blue, width=lw)

    # Center dot
    cr = max(1, size / 10)
    draw.ellipse([cx - cr, cy - cr, cx + cr, cy + cr], fill=blue)

    return img


def draw_icon_large(size):
    """Full tracking-crosshair logo for larger sizes (48px+)."""
    img = Image.new("RGBA", (size, size), (13, 17, 23, 255))  # #0D1117
    draw = ImageDraw.Draw(img)
    cx, cy = size / 2, size / 2
    scale = size / 64

    cyan = (0, 229, 255, 255)
    purple = (124, 77, 255, 255)
    dim_cyan = (0, 229, 255, 80)

    # Outer dashed ring
    r_outer = 28 * scale
    for angle in range(0, 360, 12):
        a1 = math.radians(angle)
        a2 = math.radians(angle + 6)
        x1, y1 = cx + r_outer * math.cos(a1), cy + r_outer * math.sin(a1)
        x2, y2 = cx + r_outer * math.cos(a2), cy + r_outer * math.sin(a2)
        draw.line([(x1, y1), (x2, y2)], fill=dim_cyan, width=max(1, int(scale)))

    # Inner dashed ring
    r_inner = 18 * scale
    for angle in range(0, 360, 18):
        a1 = math.radians(angle)
        a2 = math.radians(angle + 8)
        x1, y1 = cx + r_inner * math.cos(a1), cy + r_inner * math.sin(a1)
        x2, y2 = cx + r_inner * math.cos(a2), cy + r_inner * math.sin(a2)
        draw.line([(x1, y1), (x2, y2)], fill=dim_cyan, width=max(1, int(scale * 0.7)))

    # Crosshair lines
    gap = 5 * scale
    arm = 12 * scale
    lw = max(1, int(1.5 * scale))
    draw.line([(cx, cy - arm), (cx, cy - gap)], fill=cyan, width=lw)
    draw.line([(cx, cy + gap), (cx, cy + arm)], fill=cyan, width=lw)
    draw.line([(cx - arm, cy), (cx - gap, cy)], fill=cyan, width=lw)
    draw.line([(cx + gap, cy), (cx + arm, cy)], fill=cyan, width=lw)

    # Connection lines to satellite points
    sat_positions = [
        (-14 * scale, -12 * scale, cyan),
        (15 * scale, -9 * scale, purple),
        (-8 * scale, 14 * scale, cyan),
        (12 * scale, 12 * scale, purple),
    ]
    for dx, dy, color in sat_positions:
        dim_color = (*color[:3], 100)
        draw.line([(cx, cy), (cx + dx, cy + dy)], fill=dim_color, width=max(1, int(scale)))

    # Center point
    cr = 3.5 * scale
    draw.ellipse([cx - cr, cy - cr, cx + cr, cy + cr], fill=cyan)
    cr2 = 5 * scale
    draw.ellipse([cx - cr2, cy - cr2, cx + cr2, cy + cr2], outline=(*cyan[:3], 120),
                 width=max(1, int(scale)))

    # Satellite tracking points
    for dx, dy, color in sat_positions:
        pr = 2.2 * scale
        px, py = cx + dx, cy + dy
        draw.ellipse([px - pr, py - pr, px + pr, py + pr], fill=color)
        pr2 = 3.5 * scale
        draw.ellipse([px - pr2, py - pr2, px + pr2, py + pr2],
                     outline=(*color[:3], 80), width=max(1, int(scale * 0.7)))

    return img


def create_ico(path):
    """Create a multi-resolution ICO with simple crosshair at small sizes."""
    sizes_small = [16, 24, 32]
    sizes_large = [48, 64, 128, 256]

    images = [draw_icon_small(s) for s in sizes_small] + \
             [draw_icon_large(s) for s in sizes_large]
    all_sizes = sizes_small + sizes_large

    images[0].save(path, format="ICO", sizes=[(s, s) for s in all_sizes],
                   append_images=images[1:])
    print(f"Created {path} with sizes: {all_sizes}")


if __name__ == "__main__":
    create_ico(r"c:\Users\andy\Desktop\hack-trax_fromsam\assets\app.ico")
