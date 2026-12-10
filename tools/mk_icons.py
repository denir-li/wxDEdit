#!/usr/bin/env python3
# Toolbar and menu icons of wxDEdit: flat, rounded, the colors of the app icon.
# Writes images/toolbar/*.svg, renders them with rsvg-convert at 24 and 48 px
# and writes src/wxm/toolbar_icons.h (PNG data).  Run from the source tree:
#   python3 tools/mk_icons.py
import os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SVGDIR = os.path.join(ROOT, 'images', 'toolbar')

# palette (app icon: blue gradient, yellow, green, pink)
BLUE, BLUE_D, BLUE_L = '#3B82F6', '#1D4ED8', '#93C5FD'
YELLOW, YELLOW_D = '#FBBF24', '#D97706'
GREEN, GREEN_D = '#34D399', '#059669'
PINK, RED, RED_D = '#FB7185', '#EF4444', '#B91C1C'
PURPLE = '#A78BFA'
GREY, GREY_D, GREY_L = '#8A8A8A', '#5B6472', '#CBD5E1'
PAGE, LINE = '#F8FAFC', '#94A3B8'
DARK = '#1E1E1E'

def svg(body):
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">'
            '<defs><linearGradient id="bl" x1="0" y1="0" x2="0" y2="1">'
            '<stop offset="0" stop-color="#2F6FE4"/><stop offset="1" stop-color="#1C3F94"/>'
            '</linearGradient></defs>' + body + '</svg>')

# --- building blocks -------------------------------------------------------
def page(x=4.5, y=2.5, w=15, h=19, fold=5, lines=True, fill=PAGE):
    r, b = x + w, y + h
    s = ('<path d="M%g %g H%g L%g %g V%g H%g Z" fill="%s" stroke="%s" stroke-width="1" stroke-linejoin="round"/>'
         % (x, y, r - fold, r, y + fold, b, x, fill, GREY_D))
    s += ('<path d="M%g %g V%g H%g" fill="%s" stroke="%s" stroke-width="1" stroke-linejoin="round"/>'
          % (r - fold, y, y + fold, r, GREY_L, GREY_D))
    if lines:
        for i, yy in enumerate(range(int(y + 7.5), int(b - 2), 3)):
            ww = w - 6 - (3 if i % 2 else 0)
            s += '<rect x="%g" y="%g" width="%g" height="1.4" rx="0.7" fill="%s"/>' % (x + 3, yy, ww, LINE)
    return s

def badge(color, cx=17.5, cy=17.5, r=5.5):
    return '<circle cx="%g" cy="%g" r="%g" fill="%s" stroke="#FFFFFF" stroke-width="1"/>' % (cx, cy, r, color)

def plus(cx=17.5, cy=17.5, a=3):
    return ('<path d="M%g %g H%g M%g %g V%g" stroke="#FFFFFF" stroke-width="1.8" stroke-linecap="round"/>'
            % (cx - a, cy, cx + a, cx, cy - a, cy + a))

def cross(cx=17.5, cy=17.5, a=2.3, color='#FFFFFF', w=1.8):
    return ('<path d="M%g %g L%g %g M%g %g L%g %g" stroke="%s" stroke-width="%g" stroke-linecap="round"/>'
            % (cx - a, cy - a, cx + a, cy + a, cx + a, cy - a, cx - a, cy + a, color, w))

def arrow_r(cx=17.5, cy=17.5, a=2.6, color='#FFFFFF'):
    return ('<path d="M%g %g H%g M%g %g L%g %g L%g %g" fill="none" stroke="%s" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/>'
            % (cx - a, cy, cx + a, cx, cy - a, cx + a, cy, cx, cy + a, color))

def arrow_l(cx=17.5, cy=17.5, a=2.6, color='#FFFFFF'):
    return ('<path d="M%g %g H%g M%g %g L%g %g L%g %g" fill="none" stroke="%s" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/>'
            % (cx + a, cy, cx - a, cx, cy - a, cx - a, cy, cx, cy + a, color))

def floppy(x=3, y=3, s=18, color='url(#bl)'):
    k = s / 18.0
    def P(a, b): return '%g %g' % (x + a * k, y + b * k)
    t = '<path d="M%s H%s L%s V%s Q%s %s H%s Q%s %s V%s Q%s %s Z" fill="%s"/>' % (
        P(2, 0), P(14, 0), P(18, 4), P(18, 16), P(18, 18), P(16, 18), P(2, 18), P(0, 18), P(0, 16), P(0, 2), P(0, 0), P(2, 0), color)
    t += '<rect x="%g" y="%g" width="%g" height="%g" rx="%g" fill="#E2E8F0"/>' % (x + 4 * k, y, 9 * k, 6 * k, 0.8 * k)
    t += '<rect x="%g" y="%g" width="%g" height="%g" fill="%s"/>' % (x + 10 * k, y + 1 * k, 2 * k, 4 * k, GREY_D)
    t += '<rect x="%g" y="%g" width="%g" height="%g" rx="%g" fill="#FFFFFF"/>' % (x + 3 * k, y + 9.5 * k, 12 * k, 7 * k, 1 * k)
    t += '<rect x="%g" y="%g" width="%g" height="%g" fill="%s"/>' % (x + 5 * k, y + 12 * k, 8 * k, 1.2 * k, LINE)
    return t

def magnifier(cx=10, cy=10, r=5.5, handle=True):
    s = ''
    if handle:
        s += '<path d="M%g %g L%g %g" stroke="%s" stroke-width="3.2" stroke-linecap="round"/>' % (
            cx + r * 0.7, cy + r * 0.7, cx + r * 0.7 + 5.5, cy + r * 0.7 + 5.5, GREY)
    s += '<circle cx="%g" cy="%g" r="%g" fill="%s" fill-opacity="0.35" stroke="%s" stroke-width="2.2"/>' % (cx, cy, r, BLUE_L, BLUE)
    s += '<path d="M%g %g A%g %g 0 0 1 %g %g" fill="none" stroke="#FFFFFF" stroke-width="1.2" stroke-linecap="round" opacity="0.9"/>' % (
        cx - r * 0.55, cy - r * 0.05, r * 0.55, r * 0.55, cx - r * 0.05, cy - r * 0.55)
    return s

def star(cx=11, cy=11, R=8.5, color=YELLOW, stroke=YELLOW_D):
    import math
    pts = []
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5
        rr = R if i % 2 == 0 else R * 0.45
        pts.append('%.2f %.2f' % (cx + rr * math.cos(a), cy + rr * math.sin(a)))
    return '<path d="M%s Z" fill="%s" stroke="%s" stroke-width="1" stroke-linejoin="round"/>' % (' L'.join(pts), color, stroke)

def textlines(x, y, widths, color=LINE, gap=3.5, h=1.8):
    return ''.join('<rect x="%g" y="%g" width="%g" height="%g" rx="%g" fill="%s"/>' % (x, y + i * gap, w, h, h / 2, color)
                   for i, w in enumerate(widths))

def bubble(color=BLUE):
    return ('<path d="M4 4.5 H20 Q21.5 4.5 21.5 6 V15 Q21.5 16.5 20 16.5 H11 L6.5 20.5 V16.5 H4 Q2.5 16.5 2.5 15 V6 Q2.5 4.5 4 4.5 Z" fill="%s"/>' % color
            + '<path d="M7.5 13 L10 8 M11.5 13 L14 8" stroke="#FFFFFF" stroke-width="1.8" stroke-linecap="round"/>'
            + '<rect x="15" y="11.6" width="3.5" height="1.6" rx="0.8" fill="#FFFFFF"/>')

def wrap_arrow(color=GREEN_D):
    return ('<path d="M3 7.5 H15.5 Q19.5 7.5 19.5 11.5 Q19.5 15.5 15.5 15.5 H10" fill="none" stroke="%s" stroke-width="2" stroke-linecap="round"/>'
            '<path d="M12.5 12.5 L9.5 15.5 L12.5 18.5" fill="none" stroke="%s" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>' % (color, color))

# --- the icons (order = image list order) ----------------------------------
ICONS = []
def icon(name):
    def deco(f):
        ICONS.append((name, f()))
        return f
    return deco

@icon('null')
def _(): return svg('')

@icon('new')
def _(): return svg(page() + badge(GREEN_D) + plus())

@icon('fileopen')
def _(): return svg(
    '<path d="M2.5 6 Q2.5 4.5 4 4.5 H9 L11 6.5 H18 Q19.5 6.5 19.5 8 V10 H6.5 L2.5 19 Z" fill="%s"/>' % YELLOW_D +
    '<path d="M6 10 H22 L18.5 19.5 H2.5 Z" fill="%s" stroke="%s" stroke-width="1" stroke-linejoin="round"/>' % (YELLOW, YELLOW_D))

@icon('filesave')
def _(): return svg(floppy())

@icon('saveall')
def _(): return svg(floppy(9, 1, 13, BLUE) + '<rect x="1" y="7" width="16.5" height="16.5" rx="2.5" fill="#FFFFFF" fill-opacity="0.0"/>' + floppy(2, 8, 14))

@icon('fileclose')
def _(): return svg(page() + badge(RED) + cross())

@icon('closeall')
def _(): return svg(page(8.5, 1.5, 12, 15, 4, False) + page(3.5, 5.5, 12, 16, 4) + badge(RED) + cross())

@icon('preview')
def _(): return svg(page(3.5, 2.5, 13, 18, 4) + magnifier(14.5, 14.5, 4.2) )

@icon('print')
def _(): return svg(
    '<rect x="6.5" y="2.5" width="11" height="7" fill="%s" stroke="%s" stroke-width="1"/>' % (PAGE, GREY_D) +
    '<rect x="2" y="8" width="20" height="9.5" rx="2.5" fill="%s"/>' % GREY +
    '<rect x="2" y="8" width="20" height="4" rx="2" fill="#A3ADBA"/>' +
    '<circle cx="18.5" cy="11" r="1.1" fill="%s"/>' % GREEN +
    '<rect x="6.5" y="14" width="11" height="7.5" fill="%s" stroke="%s" stroke-width="1"/>' % (PAGE, GREY_D) +
    textlines(8.5, 16, [7, 5], LINE, 2.5, 1.2))

@icon('quit')
def _(): return svg(
    '<path d="M7.2 6.2 A8 8 0 1 0 16.8 6.2" fill="none" stroke="%s" stroke-width="2.6" stroke-linecap="round"/>' % RED +
    '<path d="M12 2.8 V11.5" stroke="%s" stroke-width="2.6" stroke-linecap="round"/>' % RED)

@icon('undo')
def _(): return svg(
    '<path d="M8 9.5 H15 Q20 9.5 20 14.5 Q20 19.5 15 19.5 H10" fill="none" stroke="%s" stroke-width="2.6" stroke-linecap="round"/>' % BLUE +
    '<path d="M9.5 4.5 L4 9.5 L9.5 14.5 Z" fill="%s" stroke="%s" stroke-width="1" stroke-linejoin="round"/>' % (BLUE, BLUE))

@icon('redo')
def _(): return svg(
    '<path d="M16 9.5 H9 Q4 9.5 4 14.5 Q4 19.5 9 19.5 H14" fill="none" stroke="%s" stroke-width="2.6" stroke-linecap="round"/>' % BLUE +
    '<path d="M14.5 4.5 L20 9.5 L14.5 14.5 Z" fill="%s" stroke="%s" stroke-width="1" stroke-linejoin="round"/>' % (BLUE, BLUE))

@icon('cut')
def _(): return svg(
    '<path d="M8.5 13.5 L17 2.5 M15.5 13.5 L7 2.5" stroke="%s" stroke-width="2.2" stroke-linecap="round"/>' % GREY +
    '<circle cx="12" cy="9.2" r="1" fill="%s"/>' % GREY_D +
    '<circle cx="7" cy="17.5" r="3.5" fill="none" stroke="%s" stroke-width="2.4"/>' % PINK +
    '<circle cx="17" cy="17.5" r="3.5" fill="none" stroke="%s" stroke-width="2.4"/>' % PINK)

@icon('copy')
def _(): return svg(
    '<rect x="8.5" y="2.5" width="12" height="14" rx="2" fill="%s" stroke="%s" stroke-width="1"/>' % (BLUE_L, BLUE_D) +
    '<rect x="3.5" y="7.5" width="12" height="14" rx="2" fill="%s" stroke="%s" stroke-width="1"/>' % (PAGE, GREY_D) +
    textlines(6, 11, [7, 5, 7], LINE, 3, 1.4))

@icon('paste')
def _(): return svg(
    '<rect x="3.5" y="4" width="14" height="17.5" rx="2" fill="%s"/>' % YELLOW_D +
    '<rect x="7" y="2.5" width="7" height="4" rx="1.2" fill="%s" stroke="%s" stroke-width="1"/>' % (GREY_L, GREY_D) +
    '<rect x="9.5" y="9.5" width="11" height="12" rx="1.5" fill="%s" stroke="%s" stroke-width="1"/>' % (PAGE, GREY_D) +
    textlines(11.5, 12.5, [7, 5, 7], LINE, 3, 1.4))

@icon('delete')
def _(): return svg(cross(12, 12, 6.5, RED, 3.4))

@icon('olist')
def _(): return svg(
    ''.join('<text x="3" y="%g" font-family="DejaVu Sans,Arial,sans-serif" font-weight="bold" font-size="7" fill="%s">%d</text>' % (8 + i * 7, BLUE, i + 1) for i in range(3)) +
    textlines(9.5, 4.8, [12, 9, 12], GREY, 7, 2.2))

def indent_lines(): return textlines(3, 4, [18, 0, 0, 0, 18], GREY, 3.75, 2) + textlines(11, 7.75, [10, 8, 10], GREY, 3.75, 2)

@icon('indent')
def _(): return svg(indent_lines() +
    '<path d="M2.5 9 L7 11.8 L2.5 14.6 Z" fill="%s" stroke="%s" stroke-width="1" stroke-linejoin="round"/>' % (GREEN, GREEN_D))

@icon('unindent')
def _(): return svg(indent_lines() +
    '<path d="M7.5 9 L3 11.8 L7.5 14.6 Z" fill="%s" stroke="%s" stroke-width="1" stroke-linejoin="round"/>' % (PINK, RED))

@icon('comment')
def _(): return svg(bubble())

@icon('uncomment')
def _(): return svg(bubble(GREY) + badge(RED, 18, 18, 5) + cross(18, 18, 2.1))

@icon('find')
def _(): return svg(magnifier(10, 10, 6.5))

@icon('findnext')
def _(): return svg(magnifier(9, 9, 5.5) + badge(GREEN_D) + arrow_r())

@icon('findprev')
def _(): return svg(magnifier(9, 9, 5.5) + badge(GREEN_D) + arrow_l())

@icon('replace')
def _(): return svg(magnifier(9, 9, 5.5, False) +
    # a pencil: the found text is rewritten
    '<g transform="rotate(45 16.5 16.5)">'
    '<rect x="14.2" y="8.5" width="4.6" height="11" fill="%s" stroke="%s" stroke-width="0.8"/>' % (YELLOW, YELLOW_D) +
    '<rect x="14.2" y="7" width="4.6" height="2.4" rx="0.8" fill="%s"/>' % PINK +
    '<path d="M14.2 19.5 H18.8 L16.5 23.5 Z" fill="#F5D0A9" stroke="%s" stroke-width="0.8" stroke-linejoin="round"/>' % YELLOW_D +
    '<path d="M15.8 22.3 H17.2 L16.5 23.5 Z" fill="%s"/>' % GREY_D + '</g>')

@icon('bmktoggle')
def _(): return svg(star() + badge(GREEN_D, 18, 18, 5) + plus(18, 18, 2.6))

@icon('bmknext')
def _(): return svg(star() + badge(BLUE, 18, 18, 5) + arrow_r(18, 18, 2.4))

@icon('bmkprev')
def _(): return svg(star() + badge(BLUE, 18, 18, 5) + arrow_l(18, 18, 2.4))

@icon('bmkclearall')
def _(): return svg(star(11, 11, 8.5, GREY_L, GREY) + badge(RED, 18, 18, 5) + cross(18, 18, 2.1))

def letter(ch, x, y, size, color, weight='bold', family='DejaVu Serif,Georgia,serif'):
    return '<text x="%g" y="%g" font-family="%s" font-weight="%s" font-size="%g" fill="%s">%s</text>' % (x, y, family, weight, size, color, ch)

@icon('fontname')
def _(): return svg(letter('F', 3, 19, 18, BLUE) + textlines(14.5, 9, [7, 5, 7], GREY, 4, 2))

@icon('fontsize')
def _(): return svg(letter('A', 1.5, 20, 17, BLUE) + letter('A', 13.5, 20, 10, BLUE_L) +
    '<path d="M18.5 2.5 L21.5 6 H15.5 Z" fill="%s"/>' % GREEN_D)

@icon('font')
def _(): return svg(letter('A', 1.5, 19, 17, BLUE) + letter('a', 13, 19, 12, PINK, 'bold', 'DejaVu Sans,Arial,sans-serif') +
    '<rect x="2.5" y="20.5" width="19" height="2" rx="1" fill="%s"/>' % YELLOW)

def margin(x=17.5, color=PINK):
    return '<path d="M%g 2.5 V21.5" stroke="%s" stroke-width="1" stroke-dasharray="2 1.5"/>' % (x, color)

@icon('nowrap')
def _(): return svg(margin(15.5) + textlines(3, 4.5, [10, 0, 0, 10], GREY, 4.5, 2) +
    '<path d="M3 11.5 H19.5" stroke="%s" stroke-width="2" stroke-linecap="round"/>' % GREEN_D +
    '<path d="M17.5 8.5 L21 11.5 L17.5 14.5" fill="none" stroke="%s" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>' % GREEN_D)

@icon('wrapbywin')
def _(): return svg('<rect x="1.5" y="2.5" width="21" height="19" rx="2.5" fill="none" stroke="%s" stroke-width="1"/>' % GREY +
    '<rect x="1.5" y="2.5" width="21" height="3" rx="1.5" fill="%s"/>' % GREY + wrap_arrow() + textlines(4, 18.5, [6], GREY, 0, 1.6))

@icon('wrapbycol')
def _(): return svg(margin(20.5) + wrap_arrow() + textlines(3, 3, [9], GREY, 0, 1.6) +
    ''.join('<rect x="%g" y="20.5" width="1" height="%g" fill="%s"/>' % (3 + i * 2.5, 2 if i % 2 else 1.2, GREY) for i in range(7)))

@icon('textmode')
def _(): return svg(page(lines=False) + letter('T', 6.3, 19, 12, BLUE, 'bold', 'DejaVu Sans,Arial,sans-serif'))

@icon('columnmode')
def _(): return svg(page(lines=False) + textlines(7.5, 9, [9, 9, 9, 9], LINE, 3, 1.4) +
    '<rect x="9.5" y="8" width="5" height="11" fill="%s" fill-opacity="0.55" stroke="%s" stroke-width="1"/>' % (BLUE_L, BLUE))

@icon('hexmode')
def _(): return svg(page(lines=False) +
    '<text x="6.5" y="13" font-family="DejaVu Sans Mono,Consolas,monospace" font-weight="bold" font-size="6.2" fill="%s">0F</text>' % BLUE +
    '<text x="6.5" y="19.5" font-family="DejaVu Sans Mono,Consolas,monospace" font-weight="bold" font-size="6.2" fill="%s">A3</text>' % PURPLE)

@icon('options')
def _():
    import math
    teeth = []
    for i in range(8):
        a = i * math.pi / 4
        teeth.append('<rect x="10.2" y="1.8" width="3.6" height="5" rx="1" fill="%s" transform="rotate(%g 12 12)"/>' % (GREY, math.degrees(a)))
    return svg(''.join(teeth) + '<circle cx="12" cy="12" r="7" fill="%s"/>' % GREY +
               '<circle cx="12" cy="12" r="3.2" fill="%s" stroke="#FFFFFF" stroke-width="1"/>' % BLUE)

@icon('wxdedit_24x24')
def _():
    # the application icon (images/wxdedit-small.svg)
    return open(os.path.join(ROOT, 'images', 'wxdedit-small.svg')).read().replace('width="16" height="16"', 'width="24" height="24"')

@icon('terminal')
def _(): return svg(
    '<rect x="2" y="3" width="20" height="18" rx="2.5" fill="%s" stroke="%s" stroke-width="1"/>' % (DARK, GREY) +
    '<path d="M2 5.5 Q2 3 4.5 3 H19.5 Q22 3 22 5.5 V6.5 H2 Z" fill="%s"/>' % GREY_D +
    ''.join('<circle cx="%g" cy="4.8" r="0.9" fill="%s"/>' % (x, c) for x, c in ((5, PINK), (7.8, YELLOW), (10.6, GREEN))) +
    '<path d="M5.5 10 L9 13 L5.5 16" fill="none" stroke="%s" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>' % GREEN +
    '<rect x="11" y="15" width="6" height="2" rx="0.6" fill="#E8E8E8"/>')

def main():
    os.makedirs(SVGDIR, exist_ok=True)
    out = ['// Generated by tools/mk_icons.py from images/toolbar/*.svg - do not edit',
           '#ifndef _WXM_TOOLBAR_ICONS_H_', '#define _WXM_TOOLBAR_ICONS_H_', '',
           'struct WXMToolbarIcon { const unsigned char* png24; unsigned int size24; const unsigned char* png48; unsigned int size48; };', '']
    table = []
    for name, data in ICONS:
        p = os.path.join(SVGDIR, name + '.svg')
        open(p, 'w').write(data + '\n')
        for px in (24, 48):
            png = subprocess.run(['rsvg-convert', '-w', str(px), '-h', str(px), p], check=True, capture_output=True).stdout
            var = 'icon_%s_%d' % (name, px)
            out.append('static const unsigned char %s[] = {' % var)
            hexs = ['0x%02X' % b for b in png]
            for i in range(0, len(hexs), 20):
                out.append('    ' + ','.join(hexs[i:i + 20]) + ',')
            out.append('};')
        table.append('    { icon_%s_24, sizeof(icon_%s_24), icon_%s_48, sizeof(icon_%s_48) },' % ((name,) * 4))
    out += ['', '// same order as the image list of the main frame (null, new, fileopen, ...)',
            'static const WXMToolbarIcon g_ToolbarIcons[] = {'] + table + ['};', '',
            'static const int g_ToolbarIconCount = %d;' % len(ICONS), '', '#endif // _WXM_TOOLBAR_ICONS_H_', '']
    open(os.path.join(ROOT, 'src', 'wxm', 'toolbar_icons.h'), 'w').write('\n'.join(out))
    print('%d icons' % len(ICONS))

if __name__ == '__main__':
    main()
