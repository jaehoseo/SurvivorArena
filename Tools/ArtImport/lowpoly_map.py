# -*- coding: utf-8 -*-
"""로우폴리 스타일 전용 맵(숲속 공터, /Game/Art/LowPoly/Maps/ForestClearing)을 KayKit Forest / Quaternius Nature / KayKit Dungeon 으로 만든다.

UE 4.27 에디터 전용 (Python Editor Script Plugin + Editor Scripting Utilities). realistic_map.py 와 같은 방식.
먼저 import_lowpoly.py (메시) 와 import_lowpoly.py dungeon (던전 소품) 을 돌려 둔다.
실행: 출력 로그 Python 창에서
      py "E:/SurvivorArena/Tools/ArtImport/lowpoly_map.py"            (전부)
      py "E:/SurvivorArena/Tools/ArtImport/lowpoly_map.py" capture    (미니맵/로딩 그림만 다시 찍기)
다시 실행해도 된다: 맵이 있으면 열어서 이 스크립트가 놓은 액터(태그 SurvivorArena)만 지우고 다시 놓는다 (손으로 놓은 액터는 그대로).
하는 일
  1. 맵을 만들거나 연다. 미리 굽는 조명 없음(무버블 해/하늘빛, Force No Precomputed Lighting) → 조명 빌드가 필요 없다.
  2. 바닥: 큰 상자 하나 + 텍스처 없는 풀색 머티리얼 M_LowPoly_Ground (월드 위치 노이즈로 밝고 어두운 풀 + 흙 얼룩).
  3. 가운데(플레이어 시작점)는 비우고 둘레에 돌기둥 4개, 바깥으로 구역마다 숲/유적/바위/꽃밭을 흩어 놓는다 (늘 같은 배치, SEED).
     메시 크기는 각 메시의 bounds 로 맞춘다. 나무는 줄기만 막고(보이지 않는 원기둥) 잎은 통과한다.
     충돌이 없는 메시는 보이지 않는 원기둥(BlockerCylinder)을 같이 놓는다.
  4. 가장자리: 큰 바위를 키워 두르고 보이지 않는 벽으로 막는다 (밟히는 땅은 벽 안쪽만 → 몬스터가 벽 밖에서 나오지 않는다).
  5. 미니맵 그림(T_Minimap_ForestClearing: 땅/자갈/꽃/덤불은 빼고 장애물만 흑백, 바탕 검정)과
     로딩 화면 그림(T_Loading_ForestClearing)을 찍어 가져온다. 찍는 동안은 보이는 거리 제한을 푼다.
  6. Content/Data/ArtSets/LowPoly.json 의 Objects 에 이 맵을 쓰도록 적는다
     (게임 맵, 시작 위치, 미니맵 그림/범위, 로딩 화면, bRequireLandscapeGround=false). 파일은 탭 들여쓰기로 다시 쓴다.
  7. ArtSource/LowPoly/map_report.json 에 놓은 개수, 못 찾은 메시, 미니맵 범위를 남긴다.
주의
  - 맵은 마지막에 저장한다. 실행 전에 지금 열린 맵의 바뀐 내용은 저장해 둔다 (맵을 바꿀 때 묻는 창이 뜰 수 있다).
  - 셰이더 컴파일 중이면 그림이 회색일 수 있다 → 컴파일이 끝난 뒤 'capture' 로 다시 찍는다.
"""
import json
import math
import os
import random
import sys
import time
import traceback

import unreal

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else ''
PROJECT_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, '..', '..')) if SCRIPT_DIR else \
    os.path.normpath(os.path.abspath(unreal.SystemLibrary.get_project_directory()))
OUT_DIR = os.path.join(PROJECT_DIR, 'ArtSource', 'LowPoly')
STYLE_JSON = os.path.join(PROJECT_DIR, 'Content', 'Data', 'ArtSets', 'LowPoly.json')

MAP_DIR = '/Game/Art/LowPoly/Maps'
MAP_NAME = 'ForestClearing'
MAP = '%s/%s' % (MAP_DIR, MAP_NAME)
MAP_OBJECT = '%s.%s' % (MAP, MAP_NAME)
MAP_TITLE = u'숲속 공터'
MAT_DIR = '/Game/Art/LowPoly/Materials'
GROUND_MAT = MAT_DIR + '/M_LowPoly_Ground'
MINIMAP_TEX = 'T_Minimap_' + MAP_NAME
LOADING_TEX = 'T_Loading_' + MAP_NAME
TAG = 'SurvivorArena'

SEED = 11
HALF = 40000.0            # 놀 수 있는 범위 반 변 (cm): 800 m x 800 m
GROUND_MARGIN = 2500.0    # 벽 바깥으로 땅이 더 있는 만큼
CLEAR_RADIUS = 3200.0     # 시작점 둘레 비워 둘 반경
MINIMAP_SIZE = 1024
LOADING_W, LOADING_H = 1920, 1080
WAIT_SECONDS = 8.0

KF = '/Game/Art/LowPoly/KayKit/Forest/'
QN = '/Game/Art/LowPoly/Quaternius/Nature/'
KD = '/Game/Art/LowPoly/KayKit/Dungeon/'


def kk(prefix, letters):
    """KayKit Forest 이름: <prefix>_<글자>_Color1"""
    return [KF + '%s_%s_Color1' % (prefix, c) for c in letters]


BIG_ROCKS = kk('Rock_1', 'JKLMNOPQ') + kk('Rock_2', 'EFGH') + kk('Rock_3', 'MNOPQR')

# 종류: (메시 목록, 크기 기준, 크기 범위 cm, 충돌, 그림자, 보이는 거리 cm)
#   크기 기준 'height' = 높이, 'width' = 가로 큰 쪽, 'native' = 원래 크기 (범위는 배율)
#   충돌 'trunk' = 줄기만 (보이지 않는 원기둥), 'mesh' = 메시 충돌, 'none' = 없음
KINDS = {
    'tree': (kk('Tree_1', 'ABC') + kk('Tree_2', 'ABCDE') + kk('Tree_3', 'ABC') + kk('Tree_4', 'ABC') +
             [QN + 'CommonTree_%d' % i for i in range(1, 6)] + [QN + 'Pine_%d' % i for i in range(1, 6)],
             'height', (800.0, 1500.0), 'trunk', True, 15000.0),
    'bigtree': ([QN + 'TwistedTree_%d' % i for i in range(1, 6)], 'native', (0.7, 0.95), 'trunk', True, 30000.0),
    'deadtree': (kk('Tree_Bare_1', 'ABC') + kk('Tree_Bare_2', 'ABC') + [QN + 'DeadTree_%d' % i for i in range(1, 6)],
                 'height', (600.0, 1300.0), 'trunk', True, 15000.0),
    'bush': (kk('Bush_1', 'CDEFG') + kk('Bush_2', 'CDEF') + kk('Bush_3', 'BC') + kk('Bush_4', 'CDEF') +
             [QN + n for n in ('Bush_Common', 'Bush_Common_Flowers', 'Plant_1_Big', 'Fern_1')],
             'width', (160.0, 420.0), 'none', True, 9000.0),
    'flower': ([QN + n for n in ('Flower_3_Group', 'Flower_4_Group', 'Flower_3_Single', 'Flower_4_Single', 'Clover_1', 'Clover_2',
                                 'Mushroom_Common', 'Mushroom_Laetiporus', 'Grass_Wispy_Tall', 'Grass_Common_Tall', 'Plant_1')] +
               kk('Grass_1', 'D') + kk('Grass_2', 'CD'),
               'height', (40.0, 120.0), 'none', False, 5000.0),
    'boulder': (kk('Rock_1', 'DEFGHI') + kk('Rock_2', 'CD') + kk('Rock_3', 'EFGHIJKL') + [QN + 'Rock_Medium_%d' % i for i in range(1, 4)],
                'width', (300.0, 950.0), 'mesh', True, 11000.0),
    'pebble': ([QN + 'Pebble_Round_%d' % i for i in range(1, 6)] + [QN + 'Pebble_Square_%d' % i for i in range(1, 7)] +
               kk('Rock_1', 'ABC') + kk('Rock_3', 'ABCD') + [QN + 'RockPath_Round_Wide', QN + 'RockPath_Square_Wide'],
               'width', (60.0, 220.0), 'none', False, 5000.0),
    'ruin': ([KD + n for n in ('column', 'column', 'pillar', 'rubble_large', 'torch_lit')],
             'native', (1.0, 1.6), 'mesh', True, 12000.0),
    # 큰 바위 사이사이에 장식 기둥 / 큰 잔해 (landmarks() 가 이 순서대로 하나씩 놓는다)
    'landmark': ([KD + 'pillar_decorated'] + BIG_ROCKS[0:4] + [KD + 'rubble_large'] + BIG_ROCKS[4:8] + [KD + 'pillar_decorated'] +
                 BIG_ROCKS[8:], 'native', (2.0, 3.0), 'mesh', True, 40000.0),
    'cliff': (BIG_ROCKS, 'height', (2600.0, 4200.0), 'mesh', True, 25000.0),
    'pillar': ([KD + 'pillar', KD + 'pillar_decorated'], 'native', (1.0, 1.0), 'mesh', True, 15000.0),
}

ZONES = [
    # (이름, 시작 각, 끝 각, {종류: 묶음 수}, 묶음 크기 범위)
    ('forest', -60.0, 30.0, {'tree': 60, 'bigtree': 5, 'bush': 40, 'flower': 50, 'boulder': 12, 'pebble': 60}, (1, 4)),
    ('ruins', 30.0, 140.0, {'ruin': 70, 'boulder': 15, 'tree': 12, 'bush': 15, 'flower': 25, 'pebble': 50}, (1, 3)),
    ('rocks', 140.0, 230.0, {'boulder': 90, 'pebble': 120, 'deadtree': 18, 'bush': 10}, (1, 5)),
    ('meadow', 230.0, 300.0, {'flower': 90, 'bush': 30, 'tree': 15, 'bigtree': 3, 'boulder': 20, 'pebble': 40}, (1, 3)),
]
LANDMARK_RING = (9000.0, 30000.0)
LANDMARK_COUNT = 14

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
ELL = unreal.EditorLevelLibrary
MEL = unreal.MaterialEditingLibrary
ERRORS = []
REPORT = {'generated': time.strftime('%Y-%m-%d %H:%M:%S'), 'map': MAP_OBJECT, 'placed': {}, 'blockers': 0,
          'missing_meshes': [], 'errors': ERRORS}


def log(msg):
    unreal.log('[LowPolyMap] ' + msg)


def warn(msg):
    ERRORS.append(msg)
    unreal.log_warning('[LowPolyMap] ' + msg)


def setp(obj, name, value):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as e:
        warn('속성 설정 실패 %s.%s: %s' % (type(obj).__name__, name, e))
        return False


def load(path):
    path = path.split('.')[0]
    return unreal.load_asset(path) if EAL.does_asset_exist(path) else None


def no_overlap_events(comp):
    """겹침 이벤트 끄기 (4.27 Python 에는 SetGenerateOverlapEvents 함수가 없어 속성으로)"""
    try:
        comp.set_editor_property('generate_overlap_events', False)
    except Exception:
        pass


def set_cull(comp, distance):
    """보이는 거리 제한 (0 = 제한 없음)"""
    try:
        comp.set_cull_distance(distance)
    except Exception:
        try:
            comp.set_editor_property('ld_max_draw_distance', distance)
        except Exception:
            pass


def get_cull(comp):
    try:
        return float(comp.get_editor_property('ld_max_draw_distance'))
    except Exception:
        return 0.0


def label(actor, text):
    try:
        actor.set_actor_label(text)
    except Exception:
        pass


def rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll, pitch, yaw)  # 4.27 Python: Rotator(roll, pitch, yaw)


# ---------------------------------------------------------------- 맵 열기

def open_map():
    world = ELL.get_editor_world()
    if world and world.get_path_name().split('.')[0] == MAP:
        log('맵이 이미 열려 있다: ' + MAP)
    elif EAL.does_asset_exist(MAP):
        if not ELL.load_level(MAP):
            raise RuntimeError('맵을 열지 못함: ' + MAP)
        log('맵을 열었다: ' + MAP)
    else:
        if not ELL.new_level(MAP):
            raise RuntimeError('맵을 만들지 못함: ' + MAP)
        log('새 맵을 만들었다: ' + MAP)
    removed = 0
    for actor in ELL.get_all_level_actors():
        try:
            if TAG in [str(t) for t in actor.get_editor_property('tags')]:
                ELL.destroy_actor(actor)
                removed += 1
        except Exception:
            pass
    if removed:
        log('지난번에 놓은 액터 %d개를 지웠다.' % removed)
    world = ELL.get_editor_world()
    settings = world.get_world_settings()
    setp(settings, 'force_no_precomputed_lighting', True)
    return world


def tag_actor(actor, folder):
    setp(actor, 'tags', [unreal.Name(TAG)])
    try:
        actor.set_folder_path(unreal.Name('%s/%s' % (TAG, folder)))
    except Exception:
        pass


# ---------------------------------------------------------------- 바닥 머티리얼 (텍스처 없음)

GROUND_MAT_VERSION = '1'


def ensure_ground_material():
    existing = load(GROUND_MAT)
    if existing:
        try:
            version = EAL.get_metadata_tag(existing, 'SurvivorVersion')
        except Exception:
            version = ''
        if version == GROUND_MAT_VERSION:
            return existing
        if not EAL.delete_asset(GROUND_MAT):
            warn('예전 바닥 머티리얼을 지우지 못해 그대로 쓴다: ' + GROUND_MAT)
            return load(GROUND_MAT)
    mat = AT.create_asset(GROUND_MAT.rsplit('/', 1)[1], MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())

    def expr(cls, x, y, param=None, **props):
        e = MEL.create_material_expression(mat, cls, x, y)
        if param:
            e.set_editor_property('parameter_name', param)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def color(name, x, y, rgb):
        return expr(unreal.MaterialExpressionVectorParameter, x, y, name, default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))

    def saturate_of(src, x, y):
        s = expr(unreal.MaterialExpressionSaturate, x, y)
        for name in ('', 'Input', 'None'):
            try:
                if MEL.connect_material_expressions(src, '', s, name):
                    return s
            except Exception:
                pass
        warn('바닥 머티리얼: Saturate 연결 실패')
        return s

    def lerp(a, b, alpha, x, y):
        e = expr(unreal.MaterialExpressionLinearInterpolate, x, y)
        MEL.connect_material_expressions(a, '', e, 'A')
        MEL.connect_material_expressions(b, '', e, 'B')
        MEL.connect_material_expressions(alpha, '', e, 'Alpha')
        return e

    # 넓은 얼룩 (수십 m): 어두운 풀 ↔ 밝은 풀 (노이즈는 월드 위치를 쓴다)
    dark = color('GrassDark', -900, -300, (0.075, 0.20, 0.035))
    light = color('GrassLight', -900, -150, (0.16, 0.36, 0.06))
    noise1 = expr(unreal.MaterialExpressionNoise, -900, 0, scale=0.00010, levels=4, output_min=-0.6, output_max=1.6)
    grass = lerp(dark, light, saturate_of(noise1, -700, 0), -450, -200)
    # 작은 흙 얼룩 (드문드문)
    dirt = color('Dirt', -900, 200, (0.26, 0.17, 0.08))
    noise2 = expr(unreal.MaterialExpressionNoise, -900, 350, scale=0.00035, levels=3, output_min=-3.0, output_max=1.4)
    ground = lerp(grass, dirt, saturate_of(noise2, -700, 350), -250, 0)
    MEL.connect_material_property(ground, '', unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(unreal.MaterialExpressionScalarParameter, -250, 300, 'Roughness', default_value=0.95)
    MEL.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    spec = expr(unreal.MaterialExpressionScalarParameter, -250, 400, 'Specular', default_value=0.15)
    MEL.connect_material_property(spec, '', unreal.MaterialProperty.MP_SPECULAR)
    MEL.recompile_material(mat)
    try:
        EAL.set_metadata_tag(mat, 'SurvivorVersion', GROUND_MAT_VERSION)
    except Exception:
        pass
    EAL.save_loaded_asset(mat)
    log('바닥 머티리얼을 만들었다: ' + GROUND_MAT)
    return mat


# ---------------------------------------------------------------- 놓기

class Placer(object):
    def __init__(self, world):
        self.world = world
        self.rng = random.Random(SEED)
        self.mesh_cache = {}
        self.grid = {}          # 칸 -> [(x, y, 반경)]
        self.max_radius = 0.0
        self.actors = []        # 이 스크립트가 놓은 액터 (찍을 때 보이는 거리 풀기)
        self.hidden = []        # 찍을 때 숨길 액터 (보이지 않는 벽/원기둥)
        self.cull = []          # (컴포넌트, 보이는 거리)
        self.by_kind = {}       # 종류 -> [액터]
        self.ground_actor = None
        self.cube = load('/Engine/BasicShapes/Cube')
        self.cylinder = load('/Engine/BasicShapes/Cylinder')

    def mesh(self, path):
        if path not in self.mesh_cache:
            mesh = load(path)
            info = None
            if mesh:
                b = mesh.get_bounds()
                o, e = b.get_editor_property('origin'), b.get_editor_property('box_extent')
                try:
                    simple = unreal.EditorStaticMeshLibrary.get_simple_collision_count(mesh)
                except Exception:
                    simple = 1
                info = {'mesh': mesh, 'origin': o, 'extent': e, 'simple': simple}
            else:
                REPORT['missing_meshes'].append(path)
                warn('메시 없음: ' + path)
            self.mesh_cache[path] = info
        return self.mesh_cache[path]

    def scale_for(self, info, basis, size_range):
        e = info['extent']
        lo, hi = size_range
        target = self.rng.uniform(lo, hi)
        if basis == 'height':
            return target / max(e.z * 2.0, 1.0)
        if basis == 'width':
            return target / max(max(e.x, e.y) * 2.0, 1.0)
        return target  # native: 배율 그대로

    def radius_of(self, info, scale):
        e, o = info['extent'], info['origin']
        return (max(e.x, e.y) + math.hypot(o.x, o.y)) * scale

    CELL = 2500.0

    def occupy(self, x, y, r):
        key = (int(math.floor(x / self.CELL)), int(math.floor(y / self.CELL)))
        self.grid.setdefault(key, []).append((x, y, r))
        self.max_radius = max(self.max_radius, r)

    def free(self, x, y, r, gap):
        if math.hypot(x, y) < CLEAR_RADIUS + r:
            return False
        if abs(x) > HALF - r - 300.0 or abs(y) > HALF - r - 300.0:
            return False
        reach = r + gap + self.max_radius
        cx0, cx1 = int(math.floor((x - reach) / self.CELL)), int(math.floor((x + reach) / self.CELL))
        cy0, cy1 = int(math.floor((y - reach) / self.CELL)), int(math.floor((y + reach) / self.CELL))
        for cx in range(cx0, cx1 + 1):
            for cy in range(cy0, cy1 + 1):
                for ox, oy, orad in self.grid.get((cx, cy), ()):
                    if (x - ox) ** 2 + (y - oy) ** 2 < (r + orad + gap) ** 2:
                        return False
        return True

    def spawn(self, path, x, y, yaw, scale, kind, collision, shadow, cull, sink=0.06, folder=None):
        info = self.mesh(path)
        if not info:
            return None
        o, e = info['origin'], info['extent']
        z = -(o.z - e.z) * scale - e.z * 2.0 * scale * sink
        actor = ELL.spawn_actor_from_object(info['mesh'], unreal.Vector(x, y, z), rot(yaw=yaw))
        if not actor:
            warn('놓기 실패: ' + path)
            return None
        actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        tag_actor(actor, folder or kind)
        comp = actor.get_editor_property('static_mesh_component')
        if collision == 'none':
            comp.set_collision_profile_name('NoCollision')
        elif collision == 'trunk':
            # 잎/가지는 통과 (겹침만: 카메라 가림 처리가 찾을 수 있게), 줄기는 보이지 않는 원기둥으로 막는다
            comp.set_collision_profile_name('OverlapAll')
            no_overlap_events(comp)
            self.blocker(x, y, max(min(e.x, e.y) * scale * 0.08, 45.0), e.z * 2.0 * scale * 0.5)
        elif info['simple'] == 0 and kind != 'cliff':
            # 단순 충돌이 없는 메시: 캡슐이 통과하므로 보이지 않는 원기둥으로 막는다 (가장자리 절벽은 보이지 않는 벽이 막는다)
            self.blocker(x, y, max(e.x, e.y) * scale * 0.75, e.z * 2.0 * scale)
        no_overlap_events(comp)
        if not shadow:
            setp(comp, 'cast_shadow', False)
        if cull > 0.0:
            set_cull(comp, cull)
            self.cull.append((comp, cull))
        self.actors.append(actor)
        self.by_kind.setdefault(kind, []).append(actor)
        REPORT['placed'][kind] = REPORT['placed'].get(kind, 0) + 1
        return actor

    def blocker(self, x, y, radius, height):
        if not self.cylinder:
            return
        actor = ELL.spawn_actor_from_object(self.cylinder, unreal.Vector(x, y, height * 0.5), rot())
        actor.set_actor_scale3d(unreal.Vector(radius / 50.0, radius / 50.0, max(height, 100.0) / 100.0))
        tag_actor(actor, 'Blockers')
        label(actor, 'BlockerCylinder')
        actor.set_actor_hidden_in_game(True)
        comp = actor.get_editor_property('static_mesh_component')
        comp.set_collision_profile_name('BlockAll')
        no_overlap_events(comp)
        setp(comp, 'cast_shadow', False)
        self.hidden.append(actor)
        REPORT['blockers'] += 1

    def place_kind(self, kind, cx, cy, spread, gap=150.0, yaw=None):
        paths, basis, size_range, collision, shadow, cull = KINDS[kind]
        for _ in range(12):
            path = self.rng.choice(paths)
            info = self.mesh(path)
            if not info:
                continue
            scale = self.scale_for(info, basis, size_range)
            r = self.radius_of(info, scale)
            x = cx + self.rng.uniform(-spread, spread)
            y = cy + self.rng.uniform(-spread, spread)
            if not self.free(x, y, r, gap):
                continue
            actor = self.spawn(path, x, y, self.rng.uniform(0.0, 360.0) if yaw is None else yaw, scale, kind, collision, shadow, cull)
            if actor:
                self.occupy(x, y, r)
            return actor
        return None

    def ground(self, material):
        # 보이는 땅은 벽 바깥(절벽 밑)까지, 밟히는 땅(보이지 않음)은 벽 안쪽만 → 몬스터가 벽 밖에서 나오지 않는다
        for name, size, visible in (('Ground', (HALF + GROUND_MARGIN) * 2.0, True), ('GroundCollision', HALF * 2.0 + 200.0, False)):
            actor = ELL.spawn_actor_from_object(self.cube, unreal.Vector(0.0, 0.0, -50.0), rot())
            actor.set_actor_scale3d(unreal.Vector(size / 100.0, size / 100.0, 1.0))
            tag_actor(actor, 'Ground')
            label(actor, name)
            comp = actor.get_editor_property('static_mesh_component')
            no_overlap_events(comp)
            if visible:
                comp.set_material(0, material)
                comp.set_collision_profile_name('NoCollision')
                self.actors.append(actor)
                self.ground_actor = actor
            else:
                comp.set_collision_profile_name('BlockAll')
                setp(comp, 'cast_shadow', False)
                actor.set_actor_hidden_in_game(True)
                self.hidden.append(actor)

    def center(self):
        # 시작점 둘레 대각선에 기둥 4개 (사이는 비워 둔다)
        for i in range(0, 8, 2):
            angle = math.radians(i * 45.0 + 45.0)
            radius = CLEAR_RADIUS - 400.0
            x, y = math.cos(angle) * radius, math.sin(angle) * radius
            path = KINDS['pillar'][0][i // 2 % len(KINDS['pillar'][0])]
            info = self.mesh(path)
            if info:
                self.spawn(path, x, y, math.degrees(angle), 1.0, 'pillar', 'mesh', True, KINDS['pillar'][5], sink=0.02)
                self.occupy(x, y, self.radius_of(info, 1.0))

    def landmarks(self):
        paths = KINDS['landmark'][0]
        count = 0
        for attempt in range(LANDMARK_COUNT * 20):
            if count >= LANDMARK_COUNT:
                break
            angle = self.rng.uniform(0.0, 2.0 * math.pi)
            dist = self.rng.uniform(*LANDMARK_RING)
            x, y = math.cos(angle) * dist, math.sin(angle) * dist
            path = paths[count % len(paths)]
            info = self.mesh(path)
            if not info:
                count += 1
                continue
            scale = self.scale_for(info, KINDS['landmark'][1], KINDS['landmark'][2])
            r = self.radius_of(info, scale)
            if not self.free(x, y, r, 1500.0):
                continue
            yaw = math.degrees(math.atan2(-y, -x)) + self.rng.choice((0.0, 90.0, 180.0, 270.0))
            if self.spawn(path, x, y, yaw, scale, 'landmark', 'mesh', True, KINDS['landmark'][5], sink=0.05):
                self.occupy(x, y, r)
            count += 1

    def zones(self):
        for name, a0, a1, counts, group in ZONES:
            for kind, groups in counts.items():
                spread = 600.0 if kind in ('pebble', 'flower', 'bush') else 1400.0
                for _ in range(groups):
                    for _try in range(30):
                        angle = math.radians(self.rng.uniform(a0, a1))
                        dist = math.sqrt(self.rng.uniform((CLEAR_RADIUS + 800.0) ** 2, (HALF * 1.35) ** 2))
                        cx, cy = math.cos(angle) * dist, math.sin(angle) * dist
                        if abs(cx) < HALF - 800.0 and abs(cy) < HALF - 800.0:
                            break
                    else:
                        continue
                    for _n in range(self.rng.randint(*group)):
                        self.place_kind(kind, cx, cy, spread, gap=60.0 if kind in ('pebble', 'flower') else 220.0)

    def border(self):
        paths, basis, size_range, collision, shadow, cull = KINDS['cliff']
        for side in range(4):
            along = -HALF - 2000.0
            while along < HALF + 2000.0:
                path = self.rng.choice(paths)
                info = self.mesh(path)
                if not info:
                    along += 2000.0
                    continue
                scale = self.scale_for(info, basis, size_range)
                width = max(info['extent'].x, info['extent'].y) * 2.0 * scale
                out = HALF + 300.0 + width * 0.25
                if side == 0:
                    x, y = out, along
                elif side == 1:
                    x, y = -out, along
                elif side == 2:
                    x, y = along, out
                else:
                    x, y = along, -out
                self.spawn(path, x, y, self.rng.uniform(0.0, 360.0), scale, 'cliff', 'mesh', True, cull, sink=0.12, folder='Border')
                along += max(width * 0.55, 800.0)
        # 보이지 않는 벽 (높이 60 m)
        for x, y, sx, sy in ((HALF + 50.0, 0.0, 1.0, HALF * 2.0 / 100.0 + 2.0), (-HALF - 50.0, 0.0, 1.0, HALF * 2.0 / 100.0 + 2.0),
                             (0.0, HALF + 50.0, HALF * 2.0 / 100.0 + 2.0, 1.0), (0.0, -HALF - 50.0, HALF * 2.0 / 100.0 + 2.0, 1.0)):
            actor = ELL.spawn_actor_from_object(self.cube, unreal.Vector(x, y, 3000.0), rot())
            actor.set_actor_scale3d(unreal.Vector(sx, sy, 60.0))
            tag_actor(actor, 'Border')
            label(actor, 'InvisibleWall')
            actor.set_actor_hidden_in_game(True)
            comp = actor.get_editor_property('static_mesh_component')
            comp.set_collision_profile_name('BlockAll')
            setp(comp, 'cast_shadow', False)
            self.hidden.append(actor)

    def lighting(self):
        sun = ELL.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 3000.0), rot(pitch=-42.0, yaw=-35.0))
        tag_actor(sun, 'Lighting')
        lc = sun.get_component_by_class(unreal.DirectionalLightComponent)
        lc.set_mobility(unreal.ComponentMobility.MOVABLE)
        lc.set_intensity(7.0)
        lc.set_light_color(unreal.LinearColor(1.0, 0.96, 0.88, 1.0))
        try:
            lc.set_atmosphere_sun_light(True)  # 4.27: bUsedAsAtmosphereSunLight
        except Exception:
            setp(lc, 'used_as_atmosphere_sun_light', True)
        setp(lc, 'dynamic_shadow_distance_movable_light', 9000.0)
        setp(lc, 'dynamic_shadow_cascades', 3)

        sky = ELL.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0.0, 0.0, 3200.0), rot())
        tag_actor(sky, 'Lighting')
        sc = sky.get_component_by_class(unreal.SkyLightComponent)
        sc.set_mobility(unreal.ComponentMobility.MOVABLE)
        setp(sc, 'real_time_capture', True)
        sc.set_intensity(1.2)

        try:
            atmosphere = ELL.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0), rot())
            tag_actor(atmosphere, 'Lighting')
        except Exception as e:
            warn('하늘(SkyAtmosphere)을 못 놓음: %s' % e)

        fog = ELL.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, -200.0), rot())
        tag_actor(fog, 'Lighting')
        fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        setp(fc, 'fog_density', 0.008)
        setp(fc, 'fog_height_falloff', 0.08)
        setp(fc, 'start_distance', 3000.0)
        setp(fc, 'fog_inscattering_color', unreal.LinearColor(0.5, 0.65, 0.8, 1.0))


# ---------------------------------------------------------------- 찍기 (미니맵 / 로딩 화면)

def mean_brightness(world, target, width, height, lit_only=False):
    pixels = None
    try:
        result = unreal.RenderingLibrary.read_render_target(world, target, False)
        pixels = result[-1] if isinstance(result, tuple) else result
        if pixels and not hasattr(pixels[0], 'r'):
            pixels = None
    except Exception:
        pixels = None
    if not pixels:
        pixels = [unreal.RenderingLibrary.read_render_target_pixel(world, target, x, y)
                  for y in range(0, height, max(height // 24, 1)) for x in range(0, width, max(width // 24, 1))]
    if not pixels:
        return 0.0
    step = max(len(pixels) // 4000, 1)
    lums = [0.299 * c.r + 0.587 * c.g + 0.114 * c.b for c in pixels[::step]]
    if lit_only:
        lums = [v for v in lums if v > 8.0]
    return sum(lums) / len(lums) if lums else 0.0


def make_capture(world, target, location, rotation, hidden, ortho_width=0.0, fov=60.0, grayscale=False):
    capture = ELL.spawn_actor_from_class(unreal.SceneCapture2D, location, rotation)
    cc = capture.get_editor_property('capture_component2d')
    setp(cc, 'texture_target', target)
    setp(cc, 'capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    setp(cc, 'capture_every_frame', False)
    setp(cc, 'capture_on_movement', False)
    if ortho_width > 0.0:
        setp(cc, 'projection_type', unreal.CameraProjectionMode.ORTHOGRAPHIC)
        setp(cc, 'ortho_width', ortho_width)
        flags = []
        for name in ('Fog', 'Atmosphere', 'VolumetricFog'):
            try:
                flags.append(unreal.EngineShowFlagsSetting(show_flag_name=name, enabled=False))
            except Exception:
                pass
        if flags:
            setp(cc, 'show_flag_settings', flags)
    else:
        setp(cc, 'fov_angle', fov)
    for actor in hidden:
        try:
            cc.hide_actor_components(actor)
        except Exception:
            pass
    if grayscale:
        pp = cc.get_editor_property('post_process_settings')
        setp(pp, 'override_color_saturation', True)
        setp(pp, 'color_saturation', unreal.Vector4(0.0, 0.0, 0.0, 1.0))
        setp(cc, 'post_process_settings', pp)
    return capture, cc


def shoot(world, cc, target, width, height, folder, filename, bias=0.0, lit_only=False, goal=(85.0, 165.0)):
    """노출(EV)을 맞춰 가며 최대 5번 찍고 PNG 로 내보낸다. lit_only = 검은 바탕을 빼고 잰다"""
    mean = 0.0
    for attempt in range(5):
        pp = cc.get_editor_property('post_process_settings')
        for prop, value in (('override_auto_exposure_min_brightness', True), ('auto_exposure_min_brightness', 1.0),
                            ('override_auto_exposure_max_brightness', True), ('auto_exposure_max_brightness', 1.0),
                            ('override_auto_exposure_bias', True), ('auto_exposure_bias', bias)):
            setp(pp, prop, value)
        setp(cc, 'post_process_settings', pp)
        cc.capture_scene()
        mean = mean_brightness(world, target, width, height, lit_only)
        if goal[0] <= mean <= goal[1]:
            break
        bias = max(min(bias + math.log((goal[0] + goal[1]) * 0.5 / max(mean, 3.0), 2.0), 8.0), -8.0)
    unreal.RenderingLibrary.export_render_target(world, target, folder, filename)
    return mean, bias


def import_texture(path, name, minimap):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', path)
    task.set_editor_property('destination_path', MAP_DIR)
    task.set_editor_property('destination_name', name)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save', True)
    AT.import_asset_tasks([task])
    tex = load('%s/%s' % (MAP_DIR, name))
    if not tex:
        warn('그림 가져오기 실패: ' + path)
        return None
    setp(tex, 'lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    setp(tex, 'mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    setp(tex, 'never_stream', True)
    if minimap:
        setp(tex, 'compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)  # UserInterface2D (무압축)
    else:
        setp(tex, 'compression_no_alpha', True)
    EAL.save_loaded_asset(tex)
    return tex


class CaptureJob(object):
    def __init__(self, placer):
        self.placer = placer
        self.elapsed = 0.0
        self.handle = None

    def start(self):
        world = ELL.get_editor_world()
        try:
            unreal.SystemLibrary.execute_console_command(world, 'r.Streaming.FullyLoadUsedTextures 1')
        except Exception:
            pass
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        log('%.0f초 뒤에 미니맵/로딩 그림을 찍는다 (텍스처/셰이더 준비 시간).' % WAIT_SECONDS)

    def tick(self, delta):
        self.elapsed += delta
        if self.elapsed < WAIT_SECONDS:
            return
        # 플레이(PIE) 중에는 에디터 레벨을 건드릴 수 없다 → 플레이가 끝날 때까지 기다린다
        try:
            playing = ELL.get_game_world() is not None
        except Exception:
            playing = False
        if playing:
            if not getattr(self, 'told_pie', False):
                self.told_pie = True
                log('플레이 중이라 미니맵/로딩 그림은 플레이를 끝낸 뒤에 찍는다.')
            return
        unreal.unregister_slate_post_tick_callback(self.handle)
        try:
            self.capture()
        except Exception:
            warn('찍기 오류:\n' + traceback.format_exc())
        finally:
            finish(success=True)

    def capture(self):
        world = ELL.get_editor_world()
        shots = os.path.join(OUT_DIR, 'Maps')
        if not os.path.isdir(shots):
            os.makedirs(shots)
        hidden = list(self.placer.hidden) if self.placer else hidden_arena_actors()
        temp = []
        # 위에서 보면 거리 컬링에 다 사라지므로 찍는 동안 보이는 거리 제한을 푼다
        culled = list(self.placer.cull) if self.placer else culled_arena_components()
        for comp, _ in culled:
            set_cull(comp, 0.0)
        try:
            # 미니맵: 정사영, 위쪽 = +X, 오른쪽 = +Y (pitch -90, yaw 0)
            size = HALF * 2.0
            target = unreal.RenderingLibrary.create_render_target2d(world, MINIMAP_SIZE, MINIMAP_SIZE, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            minimap_hidden = hidden + minimap_hidden_actors(self.placer)
            capture, cc = make_capture(world, target, unreal.Vector(0.0, 0.0, 60000.0), rot(pitch=-90.0, yaw=0.0), minimap_hidden,
                                       ortho_width=size, grayscale=True)
            temp.append(capture)
            mean, bias = shoot(world, cc, target, MINIMAP_SIZE, MINIMAP_SIZE, shots, MINIMAP_TEX + '.png', lit_only=True, goal=(120.0, 175.0))
            REPORT['minimap'] = {'texture': '%s/%s.%s' % (MAP_DIR, MINIMAP_TEX, MINIMAP_TEX), 'world_min': [-HALF, -HALF],
                                 'world_size': size, 'brightness': round(mean, 1), 'exposure_bias': round(bias, 2)}
            log('미니맵 찍음 (밝기 %.0f)' % mean)
            # 로딩 화면: 시작점 뒤 낮은 곳에서 숲과 유적 사이(+X+Y)를 멀리까지 (거리 제한은 풀어 둔 채)
            target2 = unreal.RenderingLibrary.create_render_target2d(world, LOADING_W, LOADING_H, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            eye = unreal.Vector(-1800.0, -1100.0, 650.0)
            look = unreal.Vector(9000.0, 5200.0, 350.0)
            yaw = math.degrees(math.atan2(look.y - eye.y, look.x - eye.x))
            pitch = math.degrees(math.atan2(look.z - eye.z, math.hypot(look.x - eye.x, look.y - eye.y)))
            capture2, cc2 = make_capture(world, target2, eye, rot(pitch=pitch, yaw=yaw), hidden, fov=75.0)
            temp.append(capture2)
            mean2, bias2 = shoot(world, cc2, target2, LOADING_W, LOADING_H, shots, LOADING_TEX + '.png')
            REPORT['loading'] = {'texture': '%s/%s.%s' % (MAP_DIR, LOADING_TEX, LOADING_TEX), 'brightness': round(mean2, 1),
                                 'exposure_bias': round(bias2, 2)}
            log('로딩 그림 찍음 (밝기 %.0f)' % mean2)
        finally:
            for comp, dist in culled:
                set_cull(comp, dist)
            for actor in temp:
                try:
                    ELL.destroy_actor(actor)
                except Exception:
                    pass
        import_texture(os.path.join(shots, MINIMAP_TEX + '.png'), MINIMAP_TEX, True)
        import_texture(os.path.join(shots, LOADING_TEX + '.png'), LOADING_TEX, False)


def arena_actors():
    result = []
    for actor in ELL.get_all_level_actors():
        try:
            if TAG in [str(t) for t in actor.get_editor_property('tags')]:
                result.append(actor)
        except Exception:
            pass
    return result


def hidden_arena_actors():
    result = []
    for actor in arena_actors():
        try:
            if actor.get_editor_property('hidden'):
                result.append(actor)
        except Exception:
            pass
    return result


def minimap_hidden_actors(placer):
    """미니맵에는 장애물만: 보이는 땅, 자갈, 꽃, 덤불을 숨긴다 (바탕은 검정)"""
    if placer:
        result = list(placer.by_kind.get('pebble', [])) + list(placer.by_kind.get('flower', [])) + list(placer.by_kind.get('bush', []))
        if placer.ground_actor:
            result.append(placer.ground_actor)
        return result
    decor = set(p.split('.')[0] for p in KINDS['pebble'][0] + KINDS['flower'][0] + KINDS['bush'][0])
    result = []
    for actor in arena_actors():
        try:
            if actor.get_actor_label() == 'Ground':
                result.append(actor)
                continue
            comp = actor.get_component_by_class(unreal.StaticMeshComponent)
            mesh = comp.get_editor_property('static_mesh') if comp else None
            if mesh and mesh.get_path_name().split('.')[0] in decor:
                result.append(actor)
        except Exception:
            pass
    return result


def culled_arena_components():
    result = []
    for actor in arena_actors():
        comp = actor.get_component_by_class(unreal.StaticMeshComponent)
        if comp:
            dist = get_cull(comp)
            if dist > 0.0:
                result.append((comp, dist))
    return result


# ---------------------------------------------------------------- LowPoly.json

def write_style_json():
    with open(STYLE_JSON, 'rb') as f:
        raw = f.read()
    style = json.loads(raw.decode('utf-8-sig'))
    objects = style.setdefault('Objects', {})
    minimap = REPORT.get('minimap') or {'texture': '%s/%s.%s' % (MAP_DIR, MINIMAP_TEX, MINIMAP_TEX), 'world_min': [-HALF, -HALF],
                                        'world_size': HALF * 2.0}
    objects['TitlePlayerController'] = {'GameMap': MAP_OBJECT}
    objects['SurvivorGameMode'] = {'bUseConfiguredSpawn': True, 'SpawnLocation': {'X': 0.0, 'Y': 0.0, 'Z': 0.0}, 'SpawnYaw': 0.0}
    objects.setdefault('SurvivorMonsterSettings', {})['bRequireLandscapeGround'] = False
    # 그림은 실제로 가져왔을 때만 적는다 (못 찍었으면 미니맵은 지형 없이, 로딩 화면은 기본 배경)
    if EAL.does_asset_exist('%s/%s' % (MAP_DIR, MINIMAP_TEX)):
        objects['SurvivorMinimapWidget'] = {'MapImages': {'$key': 'Map', MAP_OBJECT: {
            'Texture': minimap['texture'], 'WorldMin': {'X': minimap['world_min'][0], 'Y': minimap['world_min'][1]},
            'WorldSize': minimap['world_size']}}}
    else:
        objects.pop('SurvivorMinimapWidget', None)
    screen = {'Title': MAP_TITLE}
    if EAL.does_asset_exist('%s/%s' % (MAP_DIR, LOADING_TEX)):
        screen['Background'] = '%s/%s.%s' % (MAP_DIR, LOADING_TEX, LOADING_TEX)
    objects['SurvivorLoadingSettings'] = {'Screens': {'$key': 'Map', MAP_OBJECT: screen}}
    style['_MapComment'] = ('Objects 의 TitlePlayerController / SurvivorGameMode / SurvivorMinimapWidget / SurvivorLoadingSettings 와 '
                            'SurvivorMonsterSettings.bRequireLandscapeGround 는 Tools/ArtImport/lowpoly_map.py 가 쓴다 (맵 %s).' % MAP)
    text = json.dumps(style, indent='\t', ensure_ascii=False).replace('\n', '\r\n')
    with open(STYLE_JSON, 'wb') as f:
        f.write((b'\xef\xbb\xbf' if raw.startswith(b'\xef\xbb\xbf') else b'') + text.encode('utf-8'))
    log('LowPoly.json 에 맵 설정을 적었다.')


def finish(success):
    """success = 맵을 다 놓았을 때만 맵을 저장하고 LowPoly.json 에 적는다 (중간에 실패하면 LowPoly.json 은 그대로)"""
    try:
        if success:
            ELL.save_current_level()
            write_style_json()
    except Exception:
        warn('마무리 오류:\n' + traceback.format_exc())
    if not os.path.isdir(OUT_DIR):
        os.makedirs(OUT_DIR)
    with open(os.path.join(OUT_DIR, 'map_report.json'), 'w', encoding='utf-8') as f:
        json.dump(REPORT, f, ensure_ascii=False, indent=1)
    log('끝: 놓은 것 %s, 보이지 않는 원기둥 %d, 못 찾은 메시 %d, 오류 %d. 보고서: %s' % (
        json.dumps(REPORT['placed']), REPORT['blockers'], len(REPORT['missing_meshes']), len(ERRORS),
        os.path.join(OUT_DIR, 'map_report.json')))


def main():
    steps = [a.lower() for a in sys.argv[1:] if not a.lower().endswith('.py')]
    try:
        if 'capture' in steps:
            REPORT['mode'] = 'capture'
            world = ELL.get_editor_world()
            if world.get_path_name().split('.')[0] != MAP and not ELL.load_level(MAP):
                raise RuntimeError('맵을 열지 못함 (먼저 인자 없이 실행해 맵을 만든다): ' + MAP)
            CaptureJob(None).start()
            return
        world = open_map()
        material = ensure_ground_material()
        placer = Placer(world)
        placer.ground(material)
        placer.lighting()
        placer.center()
        placer.landmarks()
        placer.zones()
        placer.border()
        log('놓기 끝: %s' % json.dumps(REPORT['placed']))
        ELL.save_current_level()
        CaptureJob(placer).start()
    except Exception:
        warn('오류:\n' + traceback.format_exc())
        finish(success=False)


main()
