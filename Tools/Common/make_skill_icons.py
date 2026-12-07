# -*- coding: utf-8 -*-
"""스킬/패시브 아이콘 PNG 만들기 (에디터 밖에서: python make_skill_icons.py <game-icons icons.json> [<작가 목록>]).

그림: game-icons.net (CC BY 3.0, https://game-icons.net, 작가 목록은 ArtSource/Common/Icons/CREDITS.txt).
  icons.json 은 npm 패키지 @iconify-json/game-icons 안에 있다 (npm pack @iconify-json/game-icons).
  작가 목록 = github.com/game-icons/icons 의 파일 목록 (git ls-tree -r --name-only HEAD, 줄마다 <작가 폴더>/<이름>.svg).
아이콘마다 그림 이름은 icon_glyphs.json. 배경 = 무기 계열 색, 테두리 = 등급 색, 그림 = 밝은 흰색.
결과: ArtSource/Common/Icons/Skills/T_Icon_<Id>.png (256x256),
      ArtSource/Common/Icons/Types/T_Icon_Type_<계열>.png (128x128, 투명 배경에 흰 그림: UI 에서 글자색으로 칠한다).
에디터 가져오기는 import_common_art.py.
필요: Pillow, rsvg-convert (librsvg).
"""
import json
import os
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
DATA = os.path.join(ROOT, 'Content', 'Data', 'SurvivorSkills.json')
GLYPHS = os.path.join(HERE, 'icon_glyphs.json')
OUT = os.path.join(ROOT, 'ArtSource', 'Common', 'Icons', 'Skills')
OUT_TYPES = os.path.join(ROOT, 'ArtSource', 'Common', 'Icons', 'Types')
SIZE = 256

# USurvivorWeaponSettings 기본값과 같은 색
TYPE_COLOR = {'OneHandSword': (0.55, 0.75, 1.0), 'TwoHandSword': (1.0, 0.45, 0.35), 'TwoHandMace': (0.95, 0.65, 0.3),
              'Dagger': (0.7, 0.95, 0.45), 'Bow': (0.45, 0.9, 0.7), 'Staff': (1.0, 0.92, 0.5), 'Tome': (0.78, 0.55, 1.0),
              'Shotgun': (0.85, 0.85, 0.85), 'Scimitar': (1.0, 0.55, 0.75), 'ElementalStone': (0.4, 0.85, 1.0), 'Common': (0.85, 0.8, 0.68)}
GRADE_COLOR = {'Uncommon': (0.45, 0.9, 0.45), 'Rare': (0.35, 0.65, 1.0), 'Heroic': (0.75, 0.45, 1.0), 'Legendary': (1.0, 0.62, 0.2),
               'Mythic': (1.0, 0.32, 0.38)}
AUTHORS = {'lorc': 'Lorc', 'delapouite': 'Delapouite', 'skoll': 'Skoll', 'sbed': 'Sbed', 'carl-olsen': 'Carl Olsen',
           'faithtoken': 'Faithtoken', 'lord-berandas': 'Lord Berandas', 'priorblue': 'PriorBlue', 'willdabeast': 'Willdabeast',
           'zajkonur': 'Zajkonur', 'viscious-speed': 'Viscious Speed (CC0)', 'caro-asercion': 'Caro Asercion', 'cathelineau': 'Cathelineau',
           'darkzaitzev': 'DarkZaitzev', 'aussiesim': 'Aussiesim', 'quoting': 'Quoting', 'lucasms': 'Lucas', 'john-redman': 'John Redman',
           'felbrigg': 'Felbrigg', 'kier-heyl': 'Kier Heyl', 'rihlsul': 'Rihlsul', 'seregacthtuf': 'SeregaCthtuf', 'guard13007': 'Guard13007',
           'pierre-leducq': 'Pierre Leducq', 'heavenly-dog': 'HeavenlyDog', 'generalace135': 'GeneralAce135', 'andymeneely': 'Andy Meneely',
           'zeromancer': 'Zeromancer (CC0)', 'irongamer': 'Irongamer', 'john-colburn': 'John Colburn', 'sparker': 'Sparker',
           'spencerdub': 'SpencerDub', 'starseeker': 'Starseeker', 'catsu': 'Catsu', 'pepijn-poolman': 'Pepijn Poolman'}
COMMON_PASSIVES = ['PC_MaxHealth', 'PC_Defense', 'PC_Dodge', 'PC_HealthRegen', 'PC_KnockbackResistance', 'PC_ExtraCount', 'PC_ExpGain',
                   'PC_Attack', 'PC_MoveSpeed', 'PC_CooldownReduction', 'PC_AreaSize']


def rgb(color, scale=1.0):
    return tuple(int(max(0, min(1, c * scale)) * 255) for c in color)


def render_glyph(body, size):
    svg = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="%d" height="%d" color="#ffffff">%s</svg>' % (size, size, body)
    with tempfile.TemporaryDirectory() as tmp:
        src, dst = os.path.join(tmp, 'g.svg'), os.path.join(tmp, 'g.png')
        open(src, 'w', encoding='utf-8').write(svg)
        subprocess.check_call(['rsvg-convert', '-w', str(size), '-h', str(size), '-o', dst, src])
        return Image.open(dst).convert('RGBA')


def make_icon(body, type_color, grade_color):
    s = SIZE
    img = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    # 배경: 가운데가 밝은 계열 색 → 바깥 어둡게
    bg = Image.new('RGBA', (s, s))
    px = bg.load()
    for y in range(s):
        for x in range(s):
            d = (((x - s * 0.5) ** 2 + (y - s * 0.42) ** 2) ** 0.5) / (s * 0.75)
            k = 0.55 - 0.42 * min(d, 1.0)
            px[x, y] = rgb(type_color, k) + (255,)
    mask = Image.new('L', (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle([4, 4, s - 5, s - 5], radius=36, fill=255)
    img.paste(bg, (0, 0), mask)
    # 그림 + 그림자
    gsize = int(s * 0.72)
    glyph = render_glyph(body, gsize)
    alpha = glyph.split()[3]
    shadow = Image.new('RGBA', glyph.size, (0, 0, 0, 0))
    shadow.putalpha(alpha.point(lambda a: a * 0.7))
    shadow = shadow.filter(ImageFilter.GaussianBlur(5))
    offset = ((s - gsize) // 2, (s - gsize) // 2)
    img.alpha_composite(shadow, (offset[0] + 3, offset[1] + 5))
    tint = Image.new('RGBA', glyph.size, (250, 246, 236, 255))
    tint.putalpha(alpha)
    img.alpha_composite(tint, offset)
    # 테두리 (등급 색) + 안쪽 밝은 선
    draw = ImageDraw.Draw(img)
    draw.rounded_rectangle([4, 4, s - 5, s - 5], radius=36, outline=rgb(grade_color) + (255,), width=10)
    draw.rounded_rectangle([14, 14, s - 15, s - 15], radius=28, outline=rgb(grade_color, 0.6) + (160,), width=2)
    return img


def main():
    if len(sys.argv) < 2:
        raise SystemExit('사용법: python make_skill_icons.py <@iconify-json/game-icons 의 icons.json>')
    icons = json.load(open(sys.argv[1], encoding='utf-8'))['icons']
    authors = {}
    if len(sys.argv) > 2:
        for line in open(sys.argv[2], encoding='utf-8'):
            folder, _, file_name = line.strip().partition('/')
            if file_name.endswith('.svg'):
                authors[file_name[:-4]] = AUTHORS.get(folder, folder)
    glyphs = {k: v for k, v in json.load(open(GLYPHS, encoding='utf-8')).items() if not k.startswith('_')}
    data = json.load(open(DATA, encoding='utf-8-sig'))
    rows = [(r['Id'], r['WeaponType'], r['Grade']) for r in data['Weapons'] + data['Passives']]
    rows += [(i, 'Common', 'Uncommon') for i in COMMON_PASSIVES]
    os.makedirs(OUT, exist_ok=True)
    used = []
    for item_id, wtype, grade in rows:
        name = glyphs[item_id]
        img = make_icon(icons[name]['body'], TYPE_COLOR[wtype], GRADE_COLOR.get(grade, GRADE_COLOR['Uncommon']))
        img.save(os.path.join(OUT, 'T_Icon_%s.png' % item_id))
        used.append((item_id, name))
    os.makedirs(OUT_TYPES, exist_ok=True)
    for key, name in glyphs.items():
        if key.startswith('Type_'):
            glyph = render_glyph(icons[name]['body'], 128)
            glyph.save(os.path.join(OUT_TYPES, 'T_Icon_%s.png' % key))
            used.append((key, name))
    credits = os.path.join(os.path.dirname(OUT), 'CREDITS.txt')
    with open(credits, 'w', encoding='utf-8') as f:
        f.write('Skill icons: pictures from game-icons.net (https://game-icons.net), licensed CC BY 3.0\n'
                '(https://creativecommons.org/licenses/by/3.0/) unless marked CC0.\n'
                'Modified: recolored and placed on colored backgrounds with borders (Tools/Common/make_skill_icons.py).\n\n'
                'Icon\tgame-icons.net picture\tIcons made by\n')
        for item_id, name in used:
            f.write('T_Icon_%s\t%s\t%s\n' % (item_id, name, authors.get(name, 'game-icons.net contributors')))
    print('아이콘 %d 개 -> %s' % (len(used), OUT))


if __name__ == '__main__':
    main()
