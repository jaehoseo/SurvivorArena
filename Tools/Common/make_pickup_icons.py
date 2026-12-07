# -*- coding: utf-8 -*-
"""줍는 아이템 그림 PNG 만들기 (에디터 밖에서: python make_pickup_icons.py <game-icons icons.json> [<작가 목록>]).

결과: ArtSource/Common/Icons/Pickups/ (256x256, 투명 배경, 게임에서 카메라를 향하는 판에 그린다)
  T_Pickup_Gem_1/2/3.png  경험치 보석 (작은/중간/큰 경험치: 파랑/초록/보라). 직접 그린 깎인 보석 (이 프로젝트 원본).
  T_Pickup_Magnet.png      자석. game-icons.net 'magnet' (Lorc, CC BY 3.0)
  T_Pickup_Food.png        음식(체력 회복). game-icons.net 'meat' (Lorc, CC BY 3.0)
  CREDITS.txt              위 두 그림의 작가
모든 그림: 그림 둘레에 어두운 윤곽 + 밝은 선 + 색 빛무리 (멀리서도 바닥과 구별되게). 그림은 판의 약 80% (나머지는 빛무리).
icons.json / 작가 목록은 make_skill_icons.py 와 같은 것. 에디터 가져오기는 import_common_art.py.
필요: Pillow, numpy, scipy, rsvg-convert (librsvg).
"""
import json
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
OUT = os.path.join(ROOT, 'ArtSource', 'Common', 'Icons', 'Pickups')
SIZE = 256
SS = 4  # 그릴 때 4배로 그리고 줄인다 (가장자리 부드럽게)

# (이름, 보석 색, 빛무리 색)
GEMS = [('Gem_1', (0.30, 0.72, 1.00), (0.55, 0.90, 1.00)),
        ('Gem_2', (0.30, 0.92, 0.42), (1.00, 0.92, 0.35)),
        ('Gem_3', (0.80, 0.38, 1.00), (1.00, 0.55, 0.85))]
# (이름, game-icons 이름, 작가 폴더 기본값, 위 색, 아래 색, 빛무리 색)
GLYPHS = [('Magnet', 'magnet', 'lorc', (1.00, 0.30, 0.28), (0.62, 0.08, 0.10), (0.70, 0.85, 1.00)),
          ('Food', 'meat', 'lorc', (1.00, 0.62, 0.38), (0.62, 0.26, 0.12), (1.00, 0.85, 0.40))]
AUTHORS = {'lorc': 'Lorc', 'delapouite': 'Delapouite', 'skoll': 'Skoll'}


def to_u8(a):
    return np.clip(a * 255.0 + 0.5, 0, 255).astype(np.uint8)


def finish(rgb, alpha, glow_color):
    """rgb (H,W,3 0..1), alpha (H,W 0..1) 그림에 윤곽/밝은 선/빛무리를 붙여 SIZE 로 줄인다"""
    big = alpha.shape[0]
    px = big / SIZE  # 결과 1 픽셀 = 큰 그림 px 픽셀
    solid = alpha > 0.5
    dist_out = ndimage.distance_transform_edt(~solid)
    dark = np.clip((2.5 * px - dist_out) / px, 0, 1) * (dist_out > 0)
    line = np.clip((6.0 * px - dist_out) / px, 0, 1) * (dist_out > 2.0 * px)
    glow = np.exp(-(dist_out / (7.0 * px)) ** 2) * (dist_out > 0)

    out_rgb = np.zeros((big, big, 3))
    out_a = np.zeros((big, big))
    # 바깥에서 안으로 덮는다: 빛무리 → 밝은 선 → 어두운 윤곽 → 그림
    def over(color, a):
        nonlocal out_rgb, out_a
        a = np.clip(a, 0, 1)[..., None]
        out_rgb = out_rgb * (1 - a) + np.asarray(color, dtype=float) * a
        out_a = out_a * (1 - a[..., 0]) + a[..., 0]
    over(glow_color, glow * 0.75)
    over((1.0, 1.0, 0.96), line * 0.95)
    over((0.06, 0.05, 0.08), dark)
    a = alpha[..., None]
    out_rgb = out_rgb * (1 - a) + rgb * a
    out_a = out_a * (1 - alpha) + alpha

    img = Image.fromarray(np.dstack([to_u8(out_rgb), to_u8(out_a)]), 'RGBA')
    return img.resize((SIZE, SIZE), Image.LANCZOS)


def gem(color):
    """옆에서 본 깎인 보석: 위 테이블 + 크라운(사다리꼴 조각들) + 파빌리온(삼각 조각들). 빛은 왼쪽 위"""
    big = SIZE * SS
    s = big * 0.80  # 보석 폭/높이 기준
    cx, top = big * 0.5, big * 0.5 - s * 0.47
    table_y, girdle_y, culet_y = top, top + s * 0.26, top + s * 0.94
    table_w, girdle_w = s * 0.46, s * 0.92
    t = [cx - table_w / 2 + table_w * i / 3 for i in range(4)]       # 테이블 4점
    g = [cx - girdle_w / 2 + girdle_w * i / 4 for i in range(5)]     # 거들 5점
    culet = (cx, culet_y)
    img = Image.new('RGB', (big, big), (0, 0, 0))
    mask = Image.new('L', (big, big), 0)
    d, dm = ImageDraw.Draw(img), ImageDraw.Draw(mask)
    col = np.asarray(color)

    def face(points, shade):
        c = np.clip(col * shade + (1 - col) * max(0.0, shade - 1.0) * 0.8, 0, 1)
        d.polygon(points, fill=tuple(int(v * 255) for v in c))
        dm.polygon(points, fill=255)

    # 테이블 (가장 밝은 윗면)
    face([(t[0], table_y), (t[3], table_y), (t[3] + (g[4] - t[3]) * 0.18, table_y + (girdle_y - table_y) * 0.35),
          (t[0] - (t[0] - g[0]) * 0.18, table_y + (girdle_y - table_y) * 0.35)], 1.55)
    ty2 = table_y + (girdle_y - table_y) * 0.35
    l2, r2 = t[0] - (t[0] - g[0]) * 0.18, t[3] + (g[4] - t[3]) * 0.18
    # 크라운: 테이블 아래 띠를 4조각
    mids = [l2 + (r2 - l2) * i / 4 for i in range(5)]
    for i, shade in enumerate((1.35, 1.15, 0.95, 0.8)):
        face([(mids[i], ty2), (mids[i + 1], ty2), (g[i + 1], girdle_y), (g[i], girdle_y)], shade)
    # 파빌리온: 거들에서 아래 꼭짓점으로 4조각
    for i, shade in enumerate((1.05, 0.85, 0.7, 0.5)):
        face([(g[i], girdle_y), (g[i + 1], girdle_y), culet], shade)
    # 반짝임
    sx, sy, r = cx - s * 0.16, table_y + s * 0.07, s * 0.05
    d.polygon([(sx, sy - r * 2), (sx + r * 0.5, sy - r * 0.5), (sx + r * 2, sy), (sx + r * 0.5, sy + r * 0.5),
               (sx, sy + r * 2), (sx - r * 0.5, sy + r * 0.5), (sx - r * 2, sy), (sx - r * 0.5, sy - r * 0.5)], fill=(255, 255, 255))
    rgb = np.asarray(img, dtype=float) / 255.0
    alpha = np.asarray(mask, dtype=float) / 255.0
    # 조각 사이 가는 선 (조금 어둡게): 색이 바뀌는 곳
    edges = (np.abs(np.diff(rgb.sum(2), axis=0, prepend=0)) + np.abs(np.diff(rgb.sum(2), axis=1, prepend=0))) > 0.08
    edges = ndimage.binary_dilation(edges, iterations=SS // 2) & (alpha > 0.5)
    rgb[edges] *= 0.72
    return rgb, alpha


def render_glyph(body, size):
    svg = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="%d" height="%d" color="#ffffff">%s</svg>' % (size, size, body)
    with tempfile.TemporaryDirectory() as tmp:
        src, dst = os.path.join(tmp, 'g.svg'), os.path.join(tmp, 'g.png')
        open(src, 'w', encoding='utf-8').write(svg)
        subprocess.check_call(['rsvg-convert', '-w', str(size), '-h', str(size), '-o', dst, src])
        return Image.open(dst).convert('RGBA')


def glyph(body, top_color, bottom_color):
    big = SIZE * SS
    inner = int(big * 0.80)
    g = render_glyph(body, inner)
    canvas = Image.new('RGBA', (big, big), (0, 0, 0, 0))
    canvas.alpha_composite(g, ((big - inner) // 2, (big - inner) // 2))
    alpha = np.asarray(canvas, dtype=float)[..., 3] / 255.0
    ys = np.linspace(0, 1, big)[:, None, None]
    rgb = np.asarray(top_color) * (1 - ys) + np.asarray(bottom_color) * ys
    rgb = np.broadcast_to(rgb, (big, big, 3)).copy()
    # 왼쪽 위 가장자리를 밝게 (입체감)
    inside = ndimage.distance_transform_edt(alpha > 0.5)
    shifted = ndimage.shift(alpha > 0.5, (SS * 6, SS * 6), order=0)
    rim = (alpha > 0.5) & ~shifted & (inside < SS * 8)
    rgb[rim] = rgb[rim] * 0.4 + 0.6
    return rgb, alpha


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, color, glow_color in GEMS:
        rgb, alpha = gem(color)
        finish(rgb, alpha, glow_color).save(os.path.join(OUT, 'T_Pickup_%s.png' % name))
    credits = []
    if len(sys.argv) > 1:
        icons = json.load(open(sys.argv[1], encoding='utf-8'))['icons']
        authors = {}
        if len(sys.argv) > 2:
            for line in open(sys.argv[2], encoding='utf-8'):
                folder, _, file_name = line.strip().partition('/')
                if file_name.endswith('.svg'):
                    authors[file_name[:-4]] = AUTHORS.get(folder, folder)
        for name, icon, folder, top, bottom, glow_color in GLYPHS:
            rgb, alpha = glyph(icons[icon]['body'], top, bottom)
            finish(rgb, alpha, glow_color).save(os.path.join(OUT, 'T_Pickup_%s.png' % name))
            credits.append('T_Pickup_%s\t%s\t%s' % (name, icon, authors.get(icon, AUTHORS.get(folder, folder))))
        with open(os.path.join(OUT, 'CREDITS.txt'), 'w', encoding='utf-8') as f:
            f.write('Pickup pictures: T_Pickup_Gem_* are original (made by Tools/Common/make_pickup_icons.py).\n'
                    'The others use pictures from game-icons.net (https://game-icons.net), licensed CC BY 3.0\n'
                    '(https://creativecommons.org/licenses/by/3.0/). Modified: colored, outlined and given a glow.\n\n'
                    'Picture\tgame-icons.net picture\tIcons made by\n' + '\n'.join(credits) + '\n')
    else:
        print('icons.json 을 주지 않아 자석/음식 그림은 만들지 않았다')
    print('줍기 그림 -> %s' % OUT)


if __name__ == '__main__':
    main()
