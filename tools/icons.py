#!/usr/bin/env python3
"""Draws the icons of the boxes into a font, src/app/icons.c. Needs rsvg-convert and Pillow; only after changing a drawing.

  python tools/icons.py [<C file> <font name> <icon> ...]

Every icon is two letters: what is blue ('A', 'B'...) and what is red ('a', 'b'...), so a page draws it as two texts over each other.
"""
import io
from pathlib import Path
import subprocess
import sys
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SIZE = 84
ICONS = {
 'live': '<path d="M30 80 L12 48 L30 16 L66 16 L84 48 L66 80"/><circle cx="48" cy="48" r="5"/>|<path d="M48 48 L66 30" stroke-width="4"/>',
 'diagnostics': '<path d="M8 50 L28 50 M62 50 L88 50"/><path d="M12 30 L12 14 L28 14 M68 14 L84 14 L84 30 M84 68 L84 84 L68 84 M28 84 L12 84 L12 68"/>|<path d="M28 50 L38 24 L52 76 L62 50" stroke-width="4" stroke-linejoin="round"/>',
 'service': '<path d="M62 14 A22 22 0 1 0 82 40 L66 46 L52 34 Z" stroke-linejoin="round"/>|<path d="M42 54 L18 82" stroke-width="10" stroke-linecap="round"/>',
 'xdrive': '<path d="M26 20 L70 20 M26 76 L70 76 M48 20 L48 38 M48 58 L48 76"/><rect x="14" y="8" width="12" height="24" rx="4"/><rect x="70" y="8" width="12" height="24" rx="4"/><rect x="14" y="64" width="12" height="24" rx="4"/><rect x="70" y="64" width="12" height="24" rx="4"/>|<rect x="40" y="40" width="16" height="16" rx="3" stroke-width="4"/>',
 'plugins': '<rect x="14" y="14" width="30" height="30" rx="4"/><rect x="14" y="52" width="30" height="30" rx="4"/><rect x="52" y="52" width="30" height="30" rx="4"/>|<path d="M67 14 L67 44 M52 29 L82 29" stroke-width="4"/>',
 'settings': '<path d="M12 24 L24 24 M44 24 L84 24 M12 48 L52 48 M72 48 L84 48 M12 72 L18 72 M38 72 L84 72"/>|<g stroke-width="4"><circle cx="34" cy="24" r="8"/><circle cx="62" cy="48" r="8"/><circle cx="28" cy="72" r="8"/></g>',
 'check': '<path d="M14 62 L14 34 L26 34 L26 24 L62 24 L62 34 L74 34 L82 44 L82 72 L36 72 L28 62 Z" stroke-linejoin="round"/>|<path d="M34 48 L44 58 L62 40" stroke-width="4"/>',
 'dpf': '<path d="M4 48 L20 48 L30 28 L66 28 L76 48 L92 48 M20 48 L30 68 L66 68 L76 48" stroke-linejoin="round"/>|<path d="M38 38 L38 58 M48 38 L48 58 M58 38 L58 58" stroke-width="4"/>',
 'intake': '<path d="M48 39 L48 12 C66 12 66 34 52 41 M57 48 L84 48 C84 66 62 66 55 52 M48 57 L48 84 C30 84 30 62 44 55 M39 48 L12 48 C12 30 34 30 41 44" stroke-linejoin="round"/>|<circle cx="48" cy="48" r="7" stroke-width="4"/>',
 'gearbox': '<circle cx="48" cy="48" r="28"/><path d="M78 48 L88 48 M69 69 L76 76 M48 78 L48 88 M27 69 L20 76 M18 48 L8 48 M27 27 L20 20 M48 18 L48 8 M69 27 L76 20" stroke-width="9"/>|<circle cx="48" cy="48" r="11" stroke-width="4"/>',
 'petrol': '<path d="M36 8 L60 8 L60 24 L54 24 L54 46 L66 46 L66 60 L30 60 L30 46 L42 46 L42 24 L36 24 Z M38 60 L38 72 M58 60 L58 72 L48 72" stroke-linejoin="round"/>|<path d="M34 80 L28 90 M48 80 L48 92 M62 80 L68 90" stroke-width="4"/>',
 'resets': '<path d="M78 48 A30 30 0 1 1 68 26"/><path d="M70 10 L70 28 L52 28" stroke-linejoin="round"/>|<path d="M48 32 L48 50 L60 58" stroke-width="4"/>',
 'battery': '<rect x="10" y="28" width="76" height="48" rx="5"/><path d="M22 28 L22 18 L34 18 L34 28 M62 28 L62 18 L74 18 L74 28"/>|<path d="M22 52 L36 52 M60 52 L74 52 M67 45 L67 59" stroke-width="4"/>',
 'engine': '<path d="M14 62 L14 34 L26 34 L26 24 L62 24 L62 34 L74 34 L82 44 L82 72 L36 72 L28 62 Z" stroke-linejoin="round"/>|<path d="M46 40 L46 58 M37 49 L55 49" stroke-width="4"/>',
 'injectors': '<path d="M38 8 L58 8 L58 30 L64 30 L64 52 L54 52 L54 68 L48 76 L42 68 L42 52 L32 52 L32 30 L38 30 Z" stroke-linejoin="round"/>|<path d="M48 82 L48 92 M38 80 L32 90 M58 80 L64 90" stroke-width="4"/>',
}


def mask(shapes):
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 96 96" width="{SIZE}" height="{SIZE}" fill="none" stroke="#fff" '
           f'stroke-width="3">{shapes}</svg>')
    png = subprocess.run(['rsvg-convert'], input=svg.encode(), stdout=subprocess.PIPE, check=True).stdout
    return Image.open(io.BytesIO(png)).convert('RGBA').getchannel('A')


def main():
    args = sys.argv[1:] or [str(ROOT / 'src/app/icons.c'), 'cf_icons', 'live', 'diagnostics', 'service', 'xdrive', 'plugins', 'settings']
    path, font, names = args[0], args[1], args[2:]
    data, glyphs = [], ['{0,0,0,0,0,0}']
    for part in (0, 1):
        for name in names:
            image = mask(ICONS[name].split('|')[part])
            x1, y1, x2, y2 = image.getbbox()
            image = image.crop((x1, y1, x2, y2))
            w, h = image.size
            bits = [v >> 4 for v in image.getdata()]
            bits += [0] * (len(bits) % 2)
            glyphs.append('{%d,%d,%d,%d,%d,%d}' % (len(data), SIZE * 16, w, h, x1, SIZE - y2))
            data += [bits[i] << 4 | bits[i + 1] for i in range(0, len(bits), 2)]
    rows = [','.join(map(str, data[i:i + 32])) for i in range(0, len(data), 32)]
    n = len(names)
    Path(path).write_text(f'''/* Icons of the boxes, made by tools/icons.py: A, B... blue and a, b... red, in this order:
 * {', '.join(names)}. {SIZE} px. */
#include "lvgl/lvgl.h"

static const uint8_t bitmap[] = {{
{(','+chr(10)).join(rows)}
}};
static const lv_font_fmt_txt_glyph_dsc_t glyph[] = {{ {', '.join(glyphs)} }};
static const lv_font_fmt_txt_cmap_t cmap[] = {{
    {{ .range_start = 65, .range_length = {n}, .glyph_id_start = 1, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY }},
    {{ .range_start = 97, .range_length = {n}, .glyph_id_start = {n + 1}, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY }} }};
static lv_font_fmt_txt_glyph_cache_t cache;
static const lv_font_fmt_txt_dsc_t dsc = {{
    .glyph_bitmap = bitmap, .glyph_dsc = glyph, .cmaps = cmap, .cmap_num = 2, .bpp = 4, .cache = &cache
}};
const lv_font_t {font} = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {SIZE}, .base_line = 0, .subpx = LV_FONT_SUBPX_NONE, .dsc = &dsc
}};
''', encoding='utf-8', newline='\n')


if __name__ == '__main__':
    main()
