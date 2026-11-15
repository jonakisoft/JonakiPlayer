import os
from PIL import Image, ImageDraw, ImageFont

def draw_play_icon(draw, cx, cy, size, color):
    # Triangle pointing right
    half = size / 2.0
    pts = [
        (cx - half * 0.7, cy - half),
        (cx + half * 0.9, cy),
        (cx - half * 0.7, cy + half)
    ]
    draw.polygon(pts, fill=color)

def draw_pause_icon(draw, cx, cy, size, color):
    # Two vertical bars
    bar_w = max(2, int(size * 0.3))
    bar_h = int(size)
    gap = max(2, int(size * 0.25))
    x1 = cx - gap // 2 - bar_w
    x2 = cx + gap // 2
    y1 = cy - bar_h // 2
    y2 = cy + bar_h // 2
    draw.rectangle([x1, y1, x1 + bar_w, y2], fill=color)
    draw.rectangle([x2, y1, x2 + bar_w, y2], fill=color)

def draw_stop_icon(draw, cx, cy, size, color):
    # Square
    half = int(size * 0.45)
    draw.rectangle([cx - half, cy - half, cx + half, cy + half], fill=color)

def draw_prev_icon(draw, cx, cy, size, color):
    # Bar + triangle
    draw.rectangle([cx - size * 0.5, cy - size * 0.4, cx - size * 0.5 + 2, cy + size * 0.4], fill=color)
    pts = [(cx + size * 0.4, cy - size * 0.4), (cx - size * 0.3, cy), (cx + size * 0.4, cy + size * 0.4)]
    draw.polygon(pts, fill=color)

def draw_next_icon(draw, cx, cy, size, color):
    # Triangle + bar
    pts = [(cx - size * 0.4, cy - size * 0.4), (cx + size * 0.3, cy), (cx - size * 0.4, cy + size * 0.4)]
    draw.polygon(pts, fill=color)
    draw.rectangle([cx + size * 0.5 - 2, cy - size * 0.4, cx + size * 0.5, cy + size * 0.4], fill=color)

def draw_open_icon(draw, cx, cy, size, color):
    # Folder icon
    w = int(size * 0.8)
    h = int(size * 0.6)
    x = cx - w // 2
    y = cy - h // 2
    draw.rectangle([x, y, x + w, y + h], outline=color, width=2)
    draw.rectangle([x, y - 3, x + w // 2, y], fill=color)

def draw_button_states(img, row_y, draw_func, icon_size, colors):
    # 4 states: normal, hover, pressed, disabled
    draw = ImageDraw.Draw(img)
    w = 41
    h = 36
    for i, state in enumerate(['normal', 'hover', 'pressed', 'disabled']):
        bx = i * w
        by = row_y
        cx = bx + w // 2
        cy = by + h // 2

        bg_col = colors[f'btn_bg_{state}']
        if bg_col[3] > 0:
            draw.rounded_rectangle([bx + 1, by + 1, bx + w - 2, by + h - 2], radius=3, fill=bg_col)

        fg_col = colors[f'btn_fg_{state}']
        draw_func(draw, cx, cy, icon_size, fg_col)

def generate_atlas(theme_id, colors, out_path):
    img = Image.new('RGBA', (512, 256), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # Row 0: Play
    draw_button_states(img, 0, draw_play_icon, 14, colors)
    # Row 1: Pause
    draw_button_states(img, 36, draw_pause_icon, 14, colors)
    # Row 2: Stop
    draw_button_states(img, 72, draw_stop_icon, 13, colors)
    # Row 3: Prev
    draw_button_states(img, 108, draw_prev_icon, 13, colors)
    # Row 4: Next
    draw_button_states(img, 144, draw_next_icon, 13, colors)
    # Row 5: Open
    draw_button_states(img, 180, draw_open_icon, 14, colors)

    # TitleBar buttons: Min, Max, Close, Pin at y=216
    # Min (x=0, 16, 32)
    for i, state in enumerate(['normal', 'hover', 'pressed']):
        x = i * 16
        y = 216
        col = colors[f'title_btn_{state}']
        draw.line([x + 3, y + 8, x + 12, y + 8], fill=col, width=2)

    # Max (x=48, 64, 80)
    for i, state in enumerate(['normal', 'hover', 'pressed']):
        x = 48 + i * 16
        y = 216
        col = colors[f'title_btn_{state}']
        draw.rectangle([x + 3, y + 3, x + 12, y + 12], outline=col, width=1)

    # Close (x=96, 112, 128)
    for i, state in enumerate(['normal', 'hover', 'pressed']):
        x = 96 + i * 16
        y = 216
        col = (255, 80, 80, 255) if state != 'normal' else colors['title_btn_normal']
        draw.line([x + 3, y + 3, x + 12, y + 12], fill=col, width=2)
        draw.line([x + 12, y + 3, x + 3, y + 12], fill=col, width=2)

    # Pin (x=144, 160, 176)
    for i, state in enumerate(['normal', 'hover', 'pressed']):
        x = 144 + i * 16
        y = 216
        col = colors['accent'] if state != 'normal' else colors['title_btn_normal']
        draw.rectangle([x + 6, y + 4, x + 10, y + 8], fill=col)
        draw.line([x + 8, y + 8, x + 8, y + 13], fill=col, width=2)

    # Playlist button (x=200, 226, 252, w=26, h=26, y=216)
    for i, state in enumerate(['normal', 'hover', 'pressed']):
        x = 200 + i * 26
        y = 216
        col = colors[f'btn_fg_{state}']
        draw.line([x + 5, y + 7, x + 21, y + 7], fill=col, width=2)
        draw.line([x + 5, y + 12, x + 21, y + 12], fill=col, width=2)
        draw.line([x + 5, y + 17, x + 21, y + 17], fill=col, width=2)

    # Scrollbar arrows & track & thumb
    # arrowUp [280, 216, 16, 16]
    draw.polygon([(288, 219), (283, 227), (293, 227)], fill=colors['btn_fg_normal'])
    # arrowDown [296, 216, 16, 16]
    draw.polygon([(304, 227), (299, 219), (309, 219)], fill=colors['btn_fg_normal'])
    # trackVertical [312, 0, 16, 64]
    draw.rounded_rectangle([315, 2, 325, 62], radius=4, fill=colors['seekbar_track'])
    # thumbMiddleVertical [328, 0, 16, 64]
    draw.rounded_rectangle([330, 2, 342, 62], radius=5, fill=colors['scrollbar_thumb'])

    # OverlayAnimation sprites: 64x64
    # Play Overlay [350, 0, 64, 64]
    draw.ellipse([350, 0, 414, 64], fill=colors['overlay_bg'])
    draw_play_icon(draw, 384, 32, 28, colors['accent'])

    # Pause Overlay [420, 0, 64, 64]
    draw.ellipse([420, 0, 484, 64], fill=colors['overlay_bg'])
    draw_pause_icon(draw, 452, 32, 26, colors['accent'])

    img.save(out_path, format='PNG')
    print(f"Generated {out_path}")

def generate_preview(theme_id, name, colors, out_path):
    w, h = 360, 200
    img = Image.new('RGBA', (w, h), colors['win_bg'])
    draw = ImageDraw.Draw(img)

    # Window border
    draw.rectangle([0, 0, w - 1, h - 1], outline=colors['border'], width=1)

    # TitleBar (31px)
    draw.rectangle([1, 1, w - 2, 31], fill=colors['title_bg'])
    draw.line([1, 31, w - 2, 31], fill=colors['border'], width=1)

    # Title text & menu
    draw.rounded_rectangle([6, 5, 54, 26], radius=2, fill=colors['menu_btn_bg'], outline=colors['border'])
    # Min, Max, Close buttons
    for i, bx in enumerate([w - 48, w - 32, w - 16]):
        draw.rectangle([bx, 8, bx + 10, 22], fill=(0, 0, 0, 0))

    # Video Viewport
    draw.rectangle([1, 32, w - 2, h - 51], fill=(10, 10, 12, 255) if colors['is_dark'] else (30, 35, 45, 255))
    # Play overlay watermark in center
    draw.ellipse([w // 2 - 24, (h - 20) // 2 - 24, w // 2 + 24, (h - 20) // 2 + 24], fill=colors['overlay_bg'])
    draw_play_icon(draw, w // 2 + 2, (h - 20) // 2, 20, colors['accent'])

    # Bottom Control Bar (50px)
    by = h - 50
    # Seek row (16px)
    draw.rectangle([1, by, w - 2, by + 16], fill=colors['bottom_bg'])
    # Seek groove
    draw.rounded_rectangle([10, by + 6, w - 20, by + 10], radius=2, fill=colors['seekbar_track'])
    draw.rounded_rectangle([10, by + 6, int(w * 0.45), by + 10], radius=2, fill=colors['accent'])
    draw.ellipse([int(w * 0.45) - 4, by + 3, int(w * 0.45) + 4, by + 13], fill=colors['seekbar_handle'])

    # Buttons row (34px)
    draw.rectangle([1, by + 17, w - 2, h - 2], fill=colors['bottom_bg'])
    draw.line([1, by + 16, w - 2, by + 16], fill=colors['border'], width=1)

    # Mini transport buttons
    cx = 24
    cy = by + 33
    draw_play_icon(draw, cx, cy, 11, colors['btn_fg_normal'])
    draw_stop_icon(draw, cx + 24, cy, 10, colors['btn_fg_normal'])
    draw_prev_icon(draw, cx + 48, cy, 10, colors['btn_fg_normal'])
    draw_next_icon(draw, cx + 70, cy, 10, colors['btn_fg_normal'])

    img.save(out_path, format='PNG')
    print(f"Generated {out_path}")

def main():
    themes = {
        'default_dark': {
            'name': 'Default Dark',
            'is_dark': True,
            'win_bg': (24, 24, 28, 255),
            'title_bg': (36, 36, 40, 255),
            'bottom_bg': (24, 24, 28, 255),
            'menu_btn_bg': (38, 38, 42, 255),
            'border': (56, 56, 60, 255),
            'accent': (240, 180, 20, 255), # Amber Gold
            'seekbar_track': (45, 45, 48, 255),
            'seekbar_handle': (210, 210, 215, 255),
            'scrollbar_thumb': (70, 70, 76, 255),
            'overlay_bg': (0, 0, 0, 180),
            'btn_bg_normal': (0, 0, 0, 0),
            'btn_bg_hover': (48, 48, 52, 255),
            'btn_bg_pressed': (20, 20, 22, 255),
            'btn_bg_disabled': (0, 0, 0, 0),
            'btn_fg_normal': (210, 210, 215, 255),
            'btn_fg_hover': (255, 255, 255, 255),
            'btn_fg_pressed': (240, 180, 20, 255),
            'btn_fg_disabled': (90, 90, 95, 255),
            'title_btn_normal': (160, 160, 165, 255),
            'title_btn_hover': (255, 255, 255, 255),
            'title_btn_pressed': (200, 200, 205, 255),
        },
        'classic_navy': {
            'name': 'Classic Navy',
            'is_dark': True,
            'win_bg': (14, 22, 38, 255),
            'title_bg': (21, 34, 56, 255),
            'bottom_bg': (14, 22, 38, 255),
            'menu_btn_bg': (25, 42, 68, 255),
            'border': (34, 56, 84, 255),
            'accent': (0, 180, 216, 255), # Cyan / Ice
            'seekbar_track': (28, 45, 66, 255),
            'seekbar_handle': (144, 224, 239, 255),
            'scrollbar_thumb': (45, 75, 110, 255),
            'overlay_bg': (10, 18, 32, 190),
            'btn_bg_normal': (0, 0, 0, 0),
            'btn_bg_hover': (30, 50, 77, 255),
            'btn_bg_pressed': (10, 16, 29, 255),
            'btn_bg_disabled': (0, 0, 0, 0),
            'btn_fg_normal': (203, 213, 225, 255),
            'btn_fg_hover': (255, 255, 255, 255),
            'btn_fg_pressed': (0, 180, 216, 255),
            'btn_fg_disabled': (75, 95, 120, 255),
            'title_btn_normal': (148, 163, 184, 255),
            'title_btn_hover': (255, 255, 255, 255),
            'title_btn_pressed': (203, 213, 225, 255),
        },
        'clean_light': {
            'name': 'Clean Light',
            'is_dark': False,
            'win_bg': (245, 246, 248, 255),
            'title_bg': (229, 231, 235, 255),
            'bottom_bg': (237, 240, 244, 255),
            'menu_btn_bg': (240, 242, 246, 255),
            'border': (209, 213, 219, 255),
            'accent': (37, 99, 235, 255), # Royal Blue
            'seekbar_track': (209, 213, 219, 255),
            'seekbar_handle': (29, 78, 216, 255),
            'scrollbar_thumb': (156, 163, 175, 255),
            'overlay_bg': (255, 255, 255, 200),
            'btn_bg_normal': (0, 0, 0, 0),
            'btn_bg_hover': (223, 227, 234, 255),
            'btn_bg_pressed': (203, 209, 220, 255),
            'btn_bg_disabled': (0, 0, 0, 0),
            'btn_fg_normal': (55, 65, 81, 255),
            'btn_fg_hover': (17, 24, 39, 255),
            'btn_fg_pressed': (37, 99, 235, 255),
            'btn_fg_disabled': (156, 163, 175, 255),
            'title_btn_normal': (107, 114, 128, 255),
            'title_btn_hover': (17, 24, 39, 255),
            'title_btn_pressed': (55, 65, 81, 255),
        }
    }

    base_dir = os.path.abspath('resources/themes')
    for tid, data in themes.items():
        tdir = os.path.join(base_dir, tid)
        os.makedirs(tdir, exist_ok=True)
        generate_atlas(tid, data, os.path.join(tdir, 'atlas.png'))
        generate_preview(tid, data['name'], data, os.path.join(tdir, 'preview.png'))

if __name__ == '__main__':
    main()
