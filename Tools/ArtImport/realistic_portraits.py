# -*- coding: utf-8 -*-
"""사실적 스타일(Paragon) 캐릭터의 선택 화면 초상화를 찍고, 메시 크기/앞 방향과 Realistic.json 경로 확인 결과를 보고서로 남긴다.

UE 4.27 에디터 전용 (Python Editor Script Plugin + Editor Scripting Utilities).
실행: 에디터 메뉴 File > Execute Python Script... 에서 이 파일. 다시 실행해도 된다 (덮어쓰기).
  - 열린 레벨 아래 먼 곳(Z -200000)에 캐릭터/조명/캡처 카메라를 잠깐 놓고, 대기 애니 자세가 잡히도록 몇 초 기다린 뒤 찍고 지운다.
    레벨이 '수정됨' 이 될 수 있는데 저장하지 않아도 된다.
  - 처음 여는 Paragon 머티리얼은 셰이더를 컴파일하느라 회색으로 찍힐 수 있다 → 컴파일이 끝난 뒤(오른쪽 아래 'Compiling Shaders' 가 사라진 뒤) 한 번 더 실행.
결과
  - ArtSource/Realistic/Portraits/T_Portrait_<이름>.png (338x520) -> /Game/Art/Realistic/Portraits/T_Portrait_<이름>
  - ArtSource/Realistic/report.json: 키(head_height = 머리 뼈 높이), 메시 bounds(무기/옷자락 여유가 들어 있어 키보다 크다),
    앞 방향(facing_yaw, 90 = +Y = 게임이 기대하는 방향), 초상화 밝기, Realistic.json 에서 못 찾은 경로
  - 찍은 그림이 너무 어둡거나 밝으면 조명 세기를 바꿔 최대 5번 다시 찍는다.
"""
import json
import math
import os
import time
import traceback

import unreal

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else ''
PROJECT_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, '..', '..')) if SCRIPT_DIR else \
    os.path.normpath(os.path.abspath(unreal.SystemLibrary.get_project_directory()))
OUT_DIR = os.path.join(PROJECT_DIR, 'ArtSource', 'Realistic')
PORTRAIT_DIR = os.path.join(OUT_DIR, 'Portraits')
STYLE_JSON = os.path.join(PROJECT_DIR, 'Content', 'Data', 'ArtSets', 'Realistic.json')
PORTRAIT_ASSET_DIR = '/Game/Art/Realistic/Portraits'
WIDTH, HEIGHT = 338, 520
WAIT_SECONDS = 4.0

# (초상화 이름, 메시, 대기 애니)
HEROES = [
    ('FengMao', '/Game/ParagonFengMao/Characters/Heroes/FengMao/Meshes/FengMao_GDC', '/Game/ParagonFengMao/Characters/Heroes/FengMao/Animations/Idle'),
    ('Kallari', '/Game/ParagonKallari/Characters/Heroes/Kallari/Meshes/Kallari', '/Game/ParagonKallari/Characters/Heroes/Kallari/Animations/Idle'),
    ('Shinbi', '/Game/ParagonShinbi/Characters/Heroes/Shinbi/Meshes/Shinbi', '/Game/ParagonShinbi/Characters/Heroes/Shinbi/Animations/Idle'),
    ('Greystone', '/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone', '/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations/Idle'),
    ('Sevarog', '/Game/ParagonSevarog/Characters/Heroes/Sevarog/Meshes/Sevarog', '/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Idle'),
    ('Sparrow', '/Game/ParagonSparrow/Characters/Heroes/Sparrow/Meshes/Sparrow', '/Game/ParagonSparrow/Characters/Heroes/Sparrow/Animations/idle'),
    ('Belica', '/Game/ParagonLtBelica/Characters/Heroes/Belica/Meshes/Belica', '/Game/ParagonLtBelica/Characters/Heroes/Belica/Animations/Idle'),
    ('Fey', '/Game/ParagonFey/Characters/Heroes/Fey/Meshes/Fey_GDC', '/Game/ParagonFey/Characters/Heroes/Fey/Animations/Idle'),
    ('Morigesh', '/Game/ParagonMorigesh/Characters/Heroes/Morigesh/Meshes/Morigesh', '/Game/ParagonMorigesh/Characters/Heroes/Morigesh/Animations/Idle'),
    ('Gideon', '/Game/ParagonGideon/Characters/Heroes/Gideon/Meshes/Gideon', '/Game/ParagonGideon/Characters/Heroes/Gideon/Animations/Idle'),
]
# 크기/방향만 재는 메시
MEASURE_ONLY = [
    '/Game/ParagonMinions/Characters/Minions/Down_Minions/Meshes/Minion_Lane_Melee_Dawn',
    '/Game/ParagonMinions/Characters/Minions/Dusk_Minions/Meshes/Minion_Lane_Melee_Dusk',
    '/Game/ParagonMinions/Characters/Minions/Down_Minions/Meshes/Minion_Lane_Ranged_Dawn',
    '/Game/ParagonMinions/Characters/Minions/Dusk_Minions/Meshes/Minion_Lane_Ranged_Dusk',
    '/Game/ParagonMinions/Characters/Minions/Down_Minions/Meshes/Minion_Lane_Super_Dawn',
    '/Game/ParagonMinions/Characters/Buff/Buff_Red/Meshes/Buff_Red',
    '/Game/ParagonMinions/Characters/Buff/Buff_Black/Meshes/Buff_Black',
    '/Game/ParagonRampage/Characters/Heroes/Rampage/Meshes/Rampage',
    '/Game/ParagonGrux/Characters/Heroes/Grux/Meshes/Grux',
]
FACING_PAIRS = (('foot_l', 'ball_l'), ('foot_r', 'ball_r'))
HEAD_BONES = ('head', 'Head', 'neck_01')
BASE = unreal.Vector(0.0, 0.0, -200000.0)

EAL = unreal.EditorAssetLibrary
ELL = unreal.EditorLevelLibrary
ERRORS = []


def log(msg):
    unreal.log('[RealisticPortraits] ' + msg)


def warn(msg):
    ERRORS.append(msg)
    unreal.log_warning('[RealisticPortraits] ' + msg)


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


def bounds_of(mesh):
    try:
        b = mesh.get_bounds()
        o, e = b.get_editor_property('origin'), b.get_editor_property('box_extent')
        return {'origin': [round(o.x, 1), round(o.y, 1), round(o.z, 1)],
                'size': [round(e.x * 2, 1), round(e.y * 2, 1), round(e.z * 2, 1)],
                'top': round(o.z + e.z, 1), 'bottom': round(o.z - e.z, 1)}
    except Exception as e:
        warn('크기 측정 실패 %s: %s' % (mesh.get_path_name(), e))
        return None


def facing_of(comp):
    x = y = 0.0
    for a, b in FACING_PAIRS:
        if comp.does_socket_exist(a) and comp.does_socket_exist(b):
            pa, pb = comp.get_socket_location(a), comp.get_socket_location(b)
            x += pb.x - pa.x
            y += pb.y - pa.y
    if math.hypot(x, y) < 0.01:
        return None
    return round(math.degrees(math.atan2(y, x)), 1)


def head_height(actor, comp):
    for bone in HEAD_BONES:
        if comp.does_socket_exist(bone):
            return round(comp.get_socket_location(bone).z - actor.get_actor_location().z, 1)
    return None


def brightness(world, target):
    """(캐릭터가 찍힌 칸의 평균 밝기 0~255, 찍힌 칸 비율). 배경은 검정"""
    pixels = None
    try:
        result = unreal.RenderingLibrary.read_render_target(world, target, False)
        pixels = result[-1] if isinstance(result, tuple) else result  # (성공 여부, 색 목록) 으로 올 수 있다
        if pixels and not hasattr(pixels[0], 'r'):
            pixels = None
    except Exception:
        pixels = None
    if not pixels:
        pixels = []
        for y in range(0, HEIGHT, HEIGHT // 24):
            for x in range(0, WIDTH, WIDTH // 16):
                pixels.append(unreal.RenderingLibrary.read_render_target_pixel(world, target, x, y))
    lit = []
    for c in pixels:
        lum = 0.299 * c.r + 0.587 * c.g + 0.114 * c.b
        if lum > 6:
            lit.append(lum)
    if not lit:
        return 0.0, 0.0
    return sum(lit) / len(lit), float(len(lit)) / len(pixels)


def spawn_mesh(mesh, location, idle=None):
    actor = ELL.spawn_actor_from_class(unreal.SkeletalMeshActor, location, unreal.Rotator(0, 0, 0))
    comp = actor.get_editor_property('skeletal_mesh_component')
    comp.set_skeletal_mesh(mesh)
    if idle:
        comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        comp.override_animation_data(idle, True, True, 0.0, 1.0)
        try:
            comp.set_update_animation_in_editor(True)
        except Exception as e:
            warn('애니 갱신 켜기 실패: %s' % e)
    return actor, comp


def check_style_paths():
    """Realistic.json 의 /Game/ 경로 중 프로젝트에 없는 것"""
    missing = []
    try:
        with open(STYLE_JSON, 'r', encoding='utf-8-sig') as f:
            data = json.load(f)
    except Exception as e:
        return ['Realistic.json 을 읽지 못함: %s' % e]

    def walk(x, key=''):
        if isinstance(x, dict):
            for k, v in x.items():
                if not k.startswith('_'):
                    walk(v, k)
        elif isinstance(x, list):
            for v in x:
                walk(v, key)
        elif isinstance(x, str) and x.startswith('/Game/') and not EAL.does_asset_exist(x.split('.')[0]):
            missing.append(x)
    walk(data)
    return sorted(set(missing))


class Job(object):
    def __init__(self):
        self.actors = []
        self.heroes = []      # (name, actor, comp, mesh)
        self.report = {'generated': time.strftime('%Y-%m-%d %H:%M:%S'), 'heroes': {}, 'measured': {}, 'missing_paths': [],
                       'errors': ERRORS}
        self.elapsed = 0.0
        self.handle = None

    def start(self):
        world = ELL.get_editor_world()
        for index, (name, mesh_path, idle_path) in enumerate(HEROES):
            mesh, idle = load(mesh_path), load(idle_path)
            if not mesh:
                warn('메시 없음: ' + mesh_path)
                continue
            if not idle:
                warn('대기 애니 없음: ' + idle_path)
            location = BASE + unreal.Vector(index * 2000.0, 0.0, 0.0)
            actor, comp = spawn_mesh(mesh, location, idle)
            self.actors.append(actor)
            self.heroes.append((name, actor, comp, mesh))
        for index, mesh_path in enumerate(MEASURE_ONLY):
            mesh = load(mesh_path)
            if not mesh:
                warn('메시 없음: ' + mesh_path)
                continue
            actor, comp = spawn_mesh(mesh, BASE + unreal.Vector(index * 2000.0, 10000.0, 0.0))
            self.actors.append(actor)
            self.report['measured'][mesh_path] = {'bounds': bounds_of(mesh), 'facing_yaw': None, '_comp': comp}
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        log('캐릭터 %d명을 놓았다. %.0f초 뒤에 찍는다.' % (len(self.heroes), WAIT_SECONDS))

    def tick(self, delta):
        self.elapsed += delta
        if self.elapsed < WAIT_SECONDS:
            return
        unreal.unregister_slate_post_tick_callback(self.handle)
        try:
            self.capture_all()
        except Exception:
            warn('찍기 오류:\n' + traceback.format_exc())
        finally:
            self.finish()

    def capture_all(self):
        world = ELL.get_editor_world()
        if not os.path.isdir(PORTRAIT_DIR):
            os.makedirs(PORTRAIT_DIR)
        target = unreal.RenderingLibrary.create_render_target2d(world, WIDTH, HEIGHT, unreal.TextureRenderTargetFormat.RTF_RGBA8)
        for name, actor, comp, mesh in self.heroes:
            try:
                self.capture_one(world, target, name, actor, comp, mesh)
            except Exception:
                warn('%s 찍기 실패:\n%s' % (name, traceback.format_exc()))
        for path, entry in self.report['measured'].items():
            comp = entry.pop('_comp')
            entry['facing_yaw'] = facing_of(comp)
            entry['head_height'] = head_height(comp.get_owner(), comp)
        self.import_portraits()

    def capture_one(self, world, target, name, actor, comp, mesh):
        bounds = bounds_of(mesh)
        facing = facing_of(comp)
        head = head_height(actor, comp)
        entry = {'mesh': mesh.get_path_name(), 'head_height': head, 'bounds': bounds, 'facing_yaw': facing}
        self.report['heroes'][name] = entry
        # 키 = 머리 뼈 + 약간. 허벅지 위 ~ 머리 위를 338x520 에 담는다
        height = (head * 1.08) if head else ((bounds['top'] * 0.8) if bounds else 180.0)
        frame_top = height * 1.06
        frame_bottom = height * 0.36
        frame_h = frame_top - frame_bottom
        hfov = 20.0
        distance = (frame_h * WIDTH / HEIGHT * 0.5) / math.tan(math.radians(hfov * 0.5))
        yaw = math.radians((facing if facing is not None else 90.0) + 25.0)  # 정면에서 25도 비켜 3/4
        center = actor.get_actor_location() + unreal.Vector(0.0, 0.0, (frame_top + frame_bottom) * 0.5)
        cam_loc = center + unreal.Vector(math.cos(yaw) * distance, math.sin(yaw) * distance, 0.0)
        cam_rot = unreal.Rotator(0.0, 0.0, math.degrees(math.atan2(center.y - cam_loc.y, center.x - cam_loc.x)))  # (roll, pitch, yaw)

        light_yaw = yaw - math.radians(55.0)
        key = ELL.spawn_actor_from_class(unreal.PointLight, center + unreal.Vector(math.cos(light_yaw) * distance * 0.8,
                                                                                math.sin(light_yaw) * distance * 0.8, height * 0.3))
        rim = ELL.spawn_actor_from_class(unreal.PointLight, center + unreal.Vector(-math.cos(yaw) * distance * 0.6,
                                                                                -math.sin(yaw) * distance * 0.6, height * 0.4))
        lights = []
        for light, share in ((key, 1.0), (rim, 0.5)):
            lc = light.get_editor_property('point_light_component')
            setp(lc, 'intensity_units', unreal.LightUnits.CANDELAS)
            setp(lc, 'attenuation_radius', distance * 3.0)
            lights.append((lc, share))
            self.actors.append(light)

        capture = ELL.spawn_actor_from_class(unreal.SceneCapture2D, cam_loc, cam_rot)
        self.actors.append(capture)
        cc = capture.get_editor_property('capture_component2d')
        setp(cc, 'fov_angle', hfov)
        setp(cc, 'texture_target', target)
        setp(cc, 'capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        setp(cc, 'capture_every_frame', False)
        setp(cc, 'capture_on_movement', False)
        setp(cc, 'primitive_render_mode', unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
        cc.show_only_actor_components(actor, False)  # ShowOnlyActors 는 속성으로 못 바꾼다
        pp = cc.get_editor_property('post_process_settings')
        for prop, value in (('override_auto_exposure_min_brightness', True), ('auto_exposure_min_brightness', 1.0),
                            ('override_auto_exposure_max_brightness', True), ('auto_exposure_max_brightness', 1.0)):
            setp(pp, prop, value)
        setp(cc, 'post_process_settings', pp)

        candela = 40.0
        mean = coverage = 0.0
        for attempt in range(5):
            for lc, share in lights:
                lc.set_intensity(candela * share)
            cc.capture_scene()
            mean, coverage = brightness(world, target)
            if coverage < 0.02:
                break  # 캐릭터가 화면에 없다 (밝기 문제가 아님)
            if 70.0 <= mean <= 190.0:
                break
            candela *= (110.0 / max(mean, 5.0)) ** 1.5 if mean < 70.0 else 0.45
        entry.update({'brightness': round(mean, 1), 'coverage': round(coverage, 3), 'light_candela': round(candela, 2)})
        if coverage < 0.02:
            warn('%s: 화면에 캐릭터가 거의 안 찍힘 (찍힌 칸 %.1f%%)' % (name, coverage * 100))
        elif not 40.0 <= mean <= 220.0:
            warn('%s: 밝기 %.0f (조명을 바꿔도 맞지 않음)' % (name, mean))
        unreal.RenderingLibrary.export_render_target(world, target, PORTRAIT_DIR, 'T_Portrait_%s.png' % name)
        log('찍음: %s (밝기 %.0f, 찍힌 칸 %.0f%%)' % (name, mean, coverage * 100))

    def import_portraits(self):
        tasks = []
        for name, _, _, _ in self.heroes:
            path = os.path.join(PORTRAIT_DIR, 'T_Portrait_%s.png' % name)
            if not os.path.isfile(path):
                warn('초상화 파일이 안 만들어짐: ' + path)
                continue
            t = unreal.AssetImportTask()
            t.set_editor_property('filename', path)
            t.set_editor_property('destination_path', PORTRAIT_ASSET_DIR)
            t.set_editor_property('automated', True)
            t.set_editor_property('replace_existing', True)
            t.set_editor_property('save', True)
            tasks.append((name, t))
        if not tasks:
            return
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t for _, t in tasks])
        for name, _ in tasks:
            tex = load('%s/T_Portrait_%s' % (PORTRAIT_ASSET_DIR, name))
            if not tex:
                warn('초상화 가져오기 실패: ' + name)
                continue
            setp(tex, 'lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
            setp(tex, 'mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            setp(tex, 'compression_no_alpha', True)  # 캡처의 알파는 쓰지 않는다
            setp(tex, 'never_stream', True)
            EAL.save_loaded_asset(tex)

    def finish(self):
        for actor in self.actors:
            try:
                ELL.destroy_actor(actor)
            except Exception:
                pass
        for entry in self.report['measured'].values():
            entry.pop('_comp', None)
        self.report['missing_paths'] = check_style_paths()
        if not os.path.isdir(OUT_DIR):
            os.makedirs(OUT_DIR)
        with open(os.path.join(OUT_DIR, 'report.json'), 'w', encoding='utf-8') as f:
            json.dump(self.report, f, ensure_ascii=False, indent=1)
        log('끝: 초상화 %d, 못 찾은 경로 %d, 오류 %d. 보고서: %s' % (
            len(self.report['heroes']), len(self.report['missing_paths']), len(ERRORS), os.path.join(OUT_DIR, 'report.json')))


JOB = Job()
JOB.start()
