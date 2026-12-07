# -*- coding: utf-8 -*-
"""ArtSource/LowPoly 의 무료 로우폴리 FBX 를 /Game/Art/LowPoly 로 가져온다 (UE 4.27 에디터 전용).

필요: 플러그인 Python Editor Script Plugin + Editor Scripting Utilities (SurvivorArena.uproject 에 켜 둠).
실행: 에디터 메뉴 File > Execute Python Script... 에서 이 파일을 고르거나 (= 전부),
      Output Log 입력줄(Cmd)에  py "E:/SurvivorArena/Tools/ArtImport/import_lowpoly.py" [단계...]
      단계: meshes (메시/애니), materials (텍스처·인스턴스·슬롯 꽂기), portraits (선택 화면 초상화), report (보고서만). 없으면 전부.
      dungeon: KayKit Dungeon 소품만 (보물 상자 chest_gold, 성소 기둥 pillar_decorated 등 → /Game/Art/LowPoly/KayKit/Dungeon) + 머티리얼.
      예) py "E:/SurvivorArena/Tools/ArtImport/import_lowpoly.py" materials portraits
      animfix: 애니 묶음(ANIM_SETS: KayKit, Quaternius UAL/몬스터)마다 애니를 틀었을 때 캐릭터 크기가 기준 자세와 같은지 재고,
               다르면 애니만 따로(애니 전용으로) 단위 설정을 바꿔 다시 가져온다 (Quaternius 를 메시와 같이 가져오면 애니가 1/100 크기 → 몬스터가 안 보임).
               결과는 ArtSource/LowPoly/anim_scale_check.json, 고른 설정은 anim_units.json (다음 meshes 단계도 이 설정을 쓴다).
      retarget: 비율이 다른 메시가 같이 쓰는 뼈대(Quaternius UAL: 사람/Puglin/Imp)의 뼈 위치를 각 메시 비율로 (C++ 빌드 필요).
      check: LowPoly.json 의 캐릭터/몬스터/장비마다 머티리얼·텍스처·애니 크기를 점검해 ArtSource/LowPoly/lowpoly_check.json 에 쓰고,
             안전한 수정을 한다 (마스터 머티리얼 '스켈레탈 메시에 사용' 켜기, KayKit 팔레트 텍스처 스트리밍 끄기).
다시 실행해도 된다: 같은 경로는 덮어쓰고, 뼈대·마스터 머티리얼·머티리얼 인스턴스는 있으면 다시 쓴다.

하는 일
  1. 마스터 머티리얼 2개 (불투명 / 마스크+양면) 를 만든다.
  2. 텍스처를 가져오고 노멀맵 설정을 맞춘다.
  3. lowpoly_materials.json (머티리얼 슬롯 이름 -> 텍스처/색) 대로 머티리얼 인스턴스를 만든다.
  4. 메시/애니를 정해진 순서로 가져온다 (같은 뼈대를 쓰는 것은 기준 메시의 뼈대를 지정).
  5. 메시의 머티리얼 슬롯에 3 의 인스턴스를 꽂는다.
  6. 결과(에셋 경로, 크기, 앞 방향, 애니 길이, 못 찾은 슬롯, 오류)를 ArtSource/LowPoly/import_report.json 에 쓴다.
     앞 방향은 열린 레벨에 잠깐 액터를 놓고 발/코 뼈 위치로 잰 뒤 바로 지운다 (레벨이 '수정됨' 이 될 수 있음, 저장 안 해도 됨).
"""
import glob
import json
import math
import os
import sys
import time
import traceback

import unreal

ROOT = '/Game/Art/LowPoly'
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else ''


def _project_dir():
    if SCRIPT_DIR:
        cand = os.path.normpath(os.path.join(SCRIPT_DIR, '..', '..'))
        if os.path.isdir(os.path.join(cand, 'ArtSource')):
            return cand
    try:
        return os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    except Exception:
        return os.path.normpath(os.path.abspath(unreal.SystemLibrary.get_project_directory()))


PROJECT_DIR = _project_dir()
SRC = os.path.join(PROJECT_DIR, 'ArtSource', 'LowPoly')
MATERIALS_JSON = os.path.join(PROJECT_DIR, 'Tools', 'ArtImport', 'lowpoly_materials.json')
REPORT_PATH = os.path.join(SRC, 'import_report.json')
ANIM_UNITS_PATH = os.path.join(SRC, 'anim_units.json')
ANIM_CHECK_PATH = os.path.join(SRC, 'anim_scale_check.json')
CHECK_PATH = os.path.join(SRC, 'lowpoly_check.json')
ART_JSON = os.path.join(PROJECT_DIR, 'Content', 'Data', 'ArtSets', 'LowPoly.json')

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

ERRORS = []
_WARNED_PROPS = set()


def log(msg):
    unreal.log('[LowPolyImport] ' + msg)


def warn(msg):
    ERRORS.append(msg)
    unreal.log_warning('[LowPolyImport] ' + msg)


def setp(obj, name, value):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as e:  # 엔진 버전에 따라 없는 속성은 건너뛴다
        key = (type(obj).__name__, name)
        if key not in _WARNED_PROPS:
            _WARNED_PROPS.add(key)
            warn('속성 설정 실패 %s.%s: %s' % (key[0], name, e))
        return False


def src(rel):
    return os.path.join(SRC, *rel.split('/'))


def files(pattern):
    return sorted(glob.glob(os.path.join(SRC, *pattern.split('/'))))


def asset_name(path):
    return os.path.splitext(os.path.basename(path))[0]


def load(path):
    return unreal.load_asset(path) if EAL.does_asset_exist(path) else None


# ---------------------------------------------------------------- 가져오기 옵션

def _scene(data, unit=True, uniform=1.0):
    setp(data, 'convert_scene', True)
    setp(data, 'convert_scene_unit', unit)   # m 단위 FBX(KayKit/Quaternius 캐릭터)를 cm 로
    setp(data, 'force_front_x_axis', False)
    setp(data, 'import_uniform_scale', uniform)


def _read_anim_units():
    try:
        with open(ANIM_UNITS_PATH, 'r', encoding='utf-8') as f:
            data = json.load(f)
        return data if isinstance(data, dict) else {}
    except Exception:
        return {}


def anim_units(set_name):
    """애니 묶음을 따로 가져올 때의 단위 설정 (animfix 가 고른 것, 없으면 메시와 같은 설정)"""
    entry = _read_anim_units().get(set_name)
    if not isinstance(entry, dict):
        return True, 1.0
    return bool(entry['convert_scene_unit']), float(entry['import_uniform_scale'])


def _base_options(mesh_type):
    o = unreal.FbxImportUI()
    setp(o, 'automated_import_should_detect_type', False)
    setp(o, 'mesh_type_to_import', mesh_type)
    setp(o, 'original_import_type', mesh_type)
    setp(o, 'import_materials', False)       # 머티리얼은 아래 인스턴스로 꽂는다
    setp(o, 'import_textures', False)
    _scene(o.get_editor_property('static_mesh_import_data'))
    _scene(o.get_editor_property('skeletal_mesh_import_data'))
    anim = o.get_editor_property('anim_sequence_import_data')
    _scene(anim)
    setp(anim, 'animation_length', unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    setp(anim, 'remove_redundant_keys', False)
    setp(anim, 'import_bone_tracks', True)
    return o


def skeletal_options(skeleton=None, animations=False):
    o = _base_options(unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    setp(o, 'import_mesh', True)
    setp(o, 'import_as_skeletal', True)
    setp(o, 'skeleton', skeleton)
    setp(o, 'create_physics_asset', False)
    setp(o, 'import_animations', animations)
    data = o.get_editor_property('skeletal_mesh_import_data')
    setp(data, 'import_morph_targets', False)
    setp(data, 'update_skeleton_reference_pose', False)
    setp(data, 'import_meshes_in_bone_hierarchy', True)
    return o


def animation_options(skeleton, units=None):
    o = _base_options(unreal.FBXImportType.FBXIT_ANIMATION)
    if units:
        _scene(o.get_editor_property('anim_sequence_import_data'), units[0], units[1])
    setp(o, 'import_mesh', False)
    setp(o, 'import_as_skeletal', False)
    setp(o, 'import_animations', True)
    setp(o, 'skeleton', skeleton)
    return o


def static_options(collision):
    o = _base_options(unreal.FBXImportType.FBXIT_STATIC_MESH)
    setp(o, 'import_mesh', True)
    setp(o, 'import_as_skeletal', False)
    setp(o, 'import_animations', False)
    data = o.get_editor_property('static_mesh_import_data')
    setp(data, 'combine_meshes', True)
    setp(data, 'auto_generate_collision', collision)
    setp(data, 'generate_lightmap_u_vs', True)
    return o


def run_tasks(paths, dest, make_options=None, dest_name=None):
    tasks = []
    for path in paths:
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', path)
        t.set_editor_property('destination_path', dest)
        if dest_name:  # 여러 테이크 애니는 '<이름>_<테이크>' 로 만들어진다
            t.set_editor_property('destination_name', dest_name)
        t.set_editor_property('automated', True)
        t.set_editor_property('replace_existing', True)
        t.set_editor_property('save', True)
        if make_options:
            t.set_editor_property('options', make_options())
        tasks.append(t)
    if not tasks:
        return []
    AT.import_asset_tasks(tasks)
    result = []
    for path, t in zip(paths, tasks):
        try:
            got = [str(p) for p in t.get_editor_property('imported_object_paths')]
        except Exception:
            continue  # 결과 목록을 못 읽는 버전이면 확인만 건너뛴다 (보고서가 최종 결과를 다시 센다)
        if not got:
            warn('가져오기 결과 없음: ' + os.path.relpath(path, SRC))
        result += got
    return result


def skeleton_of(mesh_path):
    mesh = load(mesh_path)
    return mesh.get_editor_property('skeleton') if mesh else None


def import_root_mesh(fbx, dest, animations=False):
    """뼈대를 처음 만드는 기준 메시. 이미 있으면 그 뼈대를 그대로 써서 다시 가져온다."""
    mesh_path = '%s/%s' % (dest, asset_name(fbx))
    skeleton = skeleton_of(mesh_path)
    run_tasks([fbx], dest, lambda: skeletal_options(skeleton, animations))
    skeleton = skeleton_of(mesh_path)
    if not skeleton:
        warn('기준 메시의 뼈대를 만들지 못함: ' + os.path.relpath(fbx, SRC))
    return skeleton


def import_static(paths, dest, solid_prefixes):
    solid = [p for p in paths if asset_name(p).startswith(solid_prefixes) and not asset_name(p).startswith('RockPath')]
    soft = [p for p in paths if p not in solid]
    run_tasks(solid, dest, lambda: static_options(True))
    run_tasks(soft, dest, lambda: static_options(False))


# ---------------------------------------------------------------- 머티리얼

def ensure_usage(mat):
    """'스켈레탈 메시에 사용' 을 켠다. 꺼져 있으면 게임 중에 켜고 셰이더를 다시 굽느라 그동안 기본(회색) 머티리얼로 보이고,
    Standalone/패키지에서는 아예 기본 머티리얼로 나온다. 바꿨으면 True"""
    try:
        if mat.get_editor_property('used_with_skeletal_mesh'):
            return False
        mat.set_editor_property('used_with_skeletal_mesh', True)
        MEL.recompile_material(mat)
        EAL.save_loaded_asset(mat)
        return True
    except Exception as e:
        warn('%s: 스켈레탈 메시 사용 플래그를 못 켬 (%s)' % (mat.get_path_name(), e))
        return False


def ensure_master(name, masked):
    folder = ROOT + '/Materials'
    existing = load('%s/%s' % (folder, name))
    if existing:
        ensure_usage(existing)
        return existing
    white = unreal.load_asset('/Engine/EngineResources/WhiteSquareTexture')
    flat = unreal.load_asset('/Engine/EngineMaterials/DefaultNormal')
    mat = AT.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())

    def expr(cls, x, y, param=None, **props):
        e = MEL.create_material_expression(mat, cls, x, y)
        if param:
            e.set_editor_property('parameter_name', param)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    base = expr(unreal.MaterialExpressionTextureSampleParameter2D, -800, -300, 'BaseColor', texture=white)
    tint = expr(unreal.MaterialExpressionVectorParameter, -800, -40, 'Tint', default_value=unreal.LinearColor(1, 1, 1, 1))
    base_mul = expr(unreal.MaterialExpressionMultiply, -450, -200)
    MEL.connect_material_expressions(base, 'RGB', base_mul, 'A')
    MEL.connect_material_expressions(tint, '', base_mul, 'B')
    MEL.connect_material_property(base_mul, '', unreal.MaterialProperty.MP_BASE_COLOR)

    normal = expr(unreal.MaterialExpressionTextureSampleParameter2D, -800, 120, 'Normal', texture=flat,
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    MEL.connect_material_property(normal, 'RGB', unreal.MaterialProperty.MP_NORMAL)

    rough = expr(unreal.MaterialExpressionScalarParameter, -450, 300, 'Roughness', default_value=0.85)
    MEL.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    spec = expr(unreal.MaterialExpressionScalarParameter, -450, 380, 'Specular', default_value=0.25)
    MEL.connect_material_property(spec, '', unreal.MaterialProperty.MP_SPECULAR)

    emissive = expr(unreal.MaterialExpressionTextureSampleParameter2D, -800, 460, 'EmissiveTexture', texture=white)
    emissive_color = expr(unreal.MaterialExpressionVectorParameter, -800, 720, 'EmissiveColor',
                          default_value=unreal.LinearColor(0, 0, 0, 1))
    emissive_mul = expr(unreal.MaterialExpressionMultiply, -450, 560)
    MEL.connect_material_expressions(emissive, 'RGB', emissive_mul, 'A')
    MEL.connect_material_expressions(emissive_color, '', emissive_mul, 'B')
    MEL.connect_material_property(emissive_mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    setp(mat, 'used_with_skeletal_mesh', True)
    if masked:
        setp(mat, 'blend_mode', unreal.BlendMode.BLEND_MASKED)
        setp(mat, 'two_sided', True)
        MEL.connect_material_property(base, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)

    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


def texture_path(vendor, rel):
    return '%s/%s/Textures/%s' % (ROOT, vendor, asset_name(rel))


def import_textures(vendor, table):
    roles = {}
    for spec in table.values():
        for key in ('base', 'emissive'):
            if spec.get(key):
                roles.setdefault(spec[key], ('color', False))
        if spec.get('normal'):
            roles[spec['normal']] = ('normal', bool(spec.get('flip_normal')))
    missing = [rel for rel in roles if not os.path.isfile(src(rel))]
    for rel in missing:
        warn('텍스처 파일 없음: ' + rel)
    present = [rel for rel in sorted(roles) if rel not in missing]
    run_tasks([src(rel) for rel in present], '%s/%s/Textures' % (ROOT, vendor))
    for rel in present:
        tex = load(texture_path(vendor, rel))
        if not tex:
            continue
        role, flip = roles[rel]
        if vendor == 'KayKit':
            palette_texture(tex)
        if role == 'normal':
            setp(tex, 'compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
            setp(tex, 'srgb', False)
            setp(tex, 'flip_green_channel', flip)
            EAL.save_loaded_asset(tex)


def palette_texture(tex):
    """KayKit 텍스처는 색 칸(팔레트) 아틀라스라 메시 UV 가 칸 안의 아주 작은 영역만 쓴다.
    텍스처 스트리밍은 UV 밀도로 필요한 해상도를 계산하므로 작은 밉만 올라와 색이 뭉개질 수 있다 → 스트리밍을 끈다. 바꿨으면 True"""
    try:
        if tex.get_editor_property('never_stream'):
            return False
        tex.set_editor_property('never_stream', True)
        EAL.save_loaded_asset(tex)
        return True
    except Exception as e:
        warn('%s: 스트리밍 끄기 실패 (%s)' % (tex.get_path_name(), e))
        return False


def mic_name(key, spec=None):
    """머티리얼 인스턴스 이름: 표의 "instance" 가 있으면 그것 (슬롯 이름이 'texture' 처럼 흔한 경우)"""
    if spec and spec.get('instance'):
        return spec['instance']
    name = key.replace(':', '_').replace(' ', '_')
    return name if name.startswith('MI_') else 'MI_' + name


def build_instances(vendor, table, masters):
    folder = '%s/%s/Materials' % (ROOT, vendor)
    out = {}
    for key, spec in sorted(table.items()):
        name = mic_name(key, spec)
        mic = load('%s/%s' % (folder, name)) or AT.create_asset(
            name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        if not mic:
            warn('머티리얼 인스턴스를 만들지 못함: ' + name)
            continue
        MEL.set_material_instance_parent(mic, masters['masked' if spec.get('masked') else 'standard'])
        for param, field in (('BaseColor', 'base'), ('Normal', 'normal'), ('EmissiveTexture', 'emissive')):
            if spec.get(field):
                tex = load(texture_path(vendor, spec[field]))
                if tex:
                    MEL.set_material_instance_texture_parameter_value(mic, param, tex)
                else:
                    warn('%s: 텍스처 에셋 없음 %s' % (name, spec[field]))
        if spec.get('tint'):
            MEL.set_material_instance_vector_parameter_value(mic, 'Tint', unreal.LinearColor(*(list(spec['tint']) + [1.0])))
        if spec.get('emissive_color'):
            MEL.set_material_instance_vector_parameter_value(
                mic, 'EmissiveColor', unreal.LinearColor(*(list(spec['emissive_color']) + [1.0])))
        MEL.update_material_instance(mic)
        EAL.save_loaded_asset(mic)
        out[key] = mic
    return out


def apply_instances(mesh, mesh_name, table, unmapped):
    # get_editor_property 로 받은 배열의 원소(구조체)는 복사본이다: 고친 원소를 새 목록에 담아 통째로 다시 넣어야 한다
    # (2026-12-07 까지 원래 배열을 다시 넣어서 KayKit 메시의 슬롯이 모두 비어 있었다 = 게임에서 회색 기본 머티리얼)
    prop = 'materials' if isinstance(mesh, unreal.SkeletalMesh) else 'static_materials'
    slots = []
    changed = False
    names = []
    for slot in mesh.get_editor_property(prop):
        slots.append(slot)
        slot_name = str(slot.get_editor_property('material_slot_name'))
        names.append(slot_name)
        # '메시:슬롯' > '메시이름의 첫 토막:슬롯' (FBX 하나에서 Bat_Bat / Bat_Eyes 로 나뉜 경우) > '슬롯'
        mic = (table.get('%s:%s' % (mesh_name, slot_name)) or table.get('%s:%s' % (mesh_name.split('_')[0], slot_name))
               or table.get(slot_name))
        if mic:
            slot.set_editor_property('material_interface', mic)
            changed = True
        else:
            unmapped.append('%s : %s' % (mesh.get_path_name(), slot_name))
    if changed:
        mesh.set_editor_property(prop, slots)
        EAL.save_loaded_asset(mesh)
        empty = [str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property(prop)
                 if not s.get_editor_property('material_interface')]
        if empty:
            warn('%s: 머티리얼을 꽂았는데 빈 슬롯이 남음 %s' % (mesh.get_path_name(), empty))
    return names


# ---------------------------------------------------------------- 보고서

FACING_PAIRS = (('foot_l', 'toes_l'), ('foot_r', 'toes_r'), ('foot_l', 'ball_l'), ('foot_r', 'ball_r'),
                ('Head', 'Nose'), ('Head', 'LeftEye'), ('Head', 'RightEye'))


def measure_facing(mesh):
    """기준 자세에서 발->발끝 (없으면 머리->코/눈) 방향의 메시 공간 yaw. 90 = +Y (게임이 기대하는 방향, UE 마네킹과 같음)."""
    actor = None
    try:
        actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
            unreal.SkeletalMeshActor, unreal.Vector(0, 0, -100000), unreal.Rotator(0, 0, 0))
        comp = actor.get_editor_property('skeletal_mesh_component')
        comp.set_skeletal_mesh(mesh)
        x = y = 0.0
        for a, b in FACING_PAIRS:
            if comp.does_socket_exist(a) and comp.does_socket_exist(b):
                pa, pb = comp.get_socket_location(a), comp.get_socket_location(b)
                x += pb.x - pa.x
                y += pb.y - pa.y
        if math.hypot(x, y) < 0.01:
            return None
        return round(math.degrees(math.atan2(y, x)), 1)
    except Exception as e:
        warn('앞 방향 측정 실패 %s: %s' % (mesh.get_path_name(), e))
        return None
    finally:
        if actor:
            unreal.EditorLevelLibrary.destroy_actor(actor)


def bounds_of(mesh):
    try:
        b = mesh.get_bounds()
        o, e = b.get_editor_property('origin'), b.get_editor_property('box_extent')
        return {'origin': [round(o.x, 1), round(o.y, 1), round(o.z, 1)],
                'size': [round(e.x * 2, 1), round(e.y * 2, 1), round(e.z * 2, 1)]}
    except Exception as e:
        warn('크기 측정 실패 %s: %s' % (mesh.get_path_name(), e))
        return None


def anim_length(anim):
    for getter in (lambda: anim.get_play_length(), lambda: anim.get_editor_property('sequence_length')):
        try:
            return round(float(getter()), 3)
        except Exception:
            pass
    return None


def path_of(obj):
    return obj.get_path_name() if obj else None


def finish(instances):
    report = {'generated': time.strftime('%Y-%m-%d %H:%M:%S'), 'root': ROOT,
              'skeletons': [], 'skeletal_meshes': [], 'animations': [], 'static_meshes': [],
              'unmapped_slots': [], 'errors': ERRORS}
    for obj_path in EAL.list_assets(ROOT, recursive=True, include_folder=False):
        data = EAL.find_asset_data(obj_path)
        cls = str(data.get_editor_property('asset_class'))
        if cls not in ('Skeleton', 'SkeletalMesh', 'StaticMesh', 'AnimSequence'):
            continue
        obj = unreal.load_asset(obj_path)
        name = str(data.get_editor_property('asset_name'))
        vendor = 'KayKit' if obj_path.startswith(ROOT + '/KayKit') else 'Quaternius'
        if cls == 'Skeleton':
            report['skeletons'].append(path_of(obj))
        elif cls == 'AnimSequence':
            report['animations'].append({'path': path_of(obj), 'skeleton': path_of(obj.get_editor_property('skeleton')),
                                         'length': anim_length(obj)})
        else:
            slots = apply_instances(obj, name, instances.get(vendor, {}), report['unmapped_slots'])
            entry = {'path': path_of(obj), 'bounds': bounds_of(obj), 'slots': slots}
            if cls == 'SkeletalMesh':
                entry['skeleton'] = path_of(obj.get_editor_property('skeleton'))
                entry['facing_yaw'] = measure_facing(obj)
                report['skeletal_meshes'].append(entry)
            else:
                report['static_meshes'].append(entry)
    EAL.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
    with open(REPORT_PATH, 'w', encoding='utf-8') as f:
        json.dump(report, f, ensure_ascii=False, indent=1)
    log('끝: 스켈레탈 메시 %d, 애니 %d, 스태틱 메시 %d, 뼈대 %d, 못 찾은 슬롯 %d, 오류 %d' % (
        len(report['skeletal_meshes']), len(report['animations']), len(report['static_meshes']),
        len(report['skeletons']), len(report['unmapped_slots']), len(ERRORS)))
    log('보고서: ' + REPORT_PATH)


# ---------------------------------------------------------------- 순서

KAYKIT_ANIM_FILES = 'KayKit_CharacterAnimations/Animations/fbx/Rig_Medium/*.fbx'
# 애니만 따로 가져오는 묶음: (이름, FBX, 넣을 폴더, 에셋 이름 앞부분(없으면 파일 이름), 뼈대를 가진 메시, 크기 확인용 애니)
# 애니 이름은 '<앞부분>_<테이크>' (테이크의 | 는 _). Quaternius 는 예전에 메시와 같이 가져와 이름이 '<메시>_Anim_<테이크>' 였으므로 같은 이름이 되게 앞부분을 준다.
# Quaternius 를 메시와 같이 가져오면 애니의 뿌리 뼈 배율이 빠져 1/100 크기가 된다 (2026-12-07 check: 몬스터가 안 보임)
ANIM_SETS = [
    ('KayKit', KAYKIT_ANIM_FILES, '/KayKit/Animations', None, '/KayKit/Characters/Knight', 'Rig_Medium_General_Idle_A'),
    ('UAL', 'Quaternius_UniversalAnimationLibrary/Unity/UAL1_Standard.fbx', '/Quaternius/UAL', 'UAL1_Standard_Anim',
     '/Quaternius/UAL/UAL1_Standard', 'UAL1_Standard_Anim_Armature_Idle_Loop'),
    ('Slime', 'Quaternius_AnimatedMonsters/FBX/Slime.fbx', '/Quaternius/Monsters', 'Slime_Anim',
     '/Quaternius/Monsters/Slime', 'Slime_Anim_Armature_Slime_Idle'),
    ('Skeleton', 'Quaternius_AnimatedMonsters/FBX/Skeleton.fbx', '/Quaternius/Monsters', 'Skeleton_Anim',
     '/Quaternius/Monsters/Skeleton', 'Skeleton_Anim_SkeletonArmature_Skeleton_Idle'),
    ('Bat', 'Quaternius_AnimatedMonsters/FBX/Bat.fbx', '/Quaternius/Monsters', 'Bat_Bat_Anim',
     '/Quaternius/Monsters/Bat.Bat_Bat', 'Bat_Bat_Anim_BatArmature_Bat_Flying'),
    ('Dragon', 'Quaternius_AnimatedMonsters/FBX/Dragon.fbx', '/Quaternius/Monsters', 'Dragon_Dragon_Anim',
     '/Quaternius/Monsters/Dragon.Dragon_Dragon', 'Dragon_Dragon_Anim_DragonArmature_Dragon_Flying'),
]


def import_anim_set(entry, units=None):
    """애니 묶음 하나를 애니 전용으로 가져온다 (뼈대는 기준 메시의 것)"""
    name, pattern, folder, dest_name, mesh_path, _ = entry
    mesh = load(ROOT + mesh_path)
    skeleton = mesh.get_editor_property('skeleton') if mesh else None
    paths = files(pattern)
    if not skeleton or not paths:
        warn('애니 묶음 %s: 뼈대(%s) 또는 FBX(%s) 없음' % (name, mesh_path, pattern))
        return []
    trial = units is not None  # animfix 시험 중이면 뿌리 트랙 지우기는 animfix 가 따로 한다
    units = units or anim_units(name)
    result = run_tasks(paths, ROOT + folder, lambda: animation_options(skeleton, units), dest_name)
    strip = (_read_anim_units().get(name) or {}).get('strip_root')
    if strip and not trial:
        strip_root_tracks(entry, strip)
    return result


def anim_set_sequences(entry):
    """애니 묶음으로 가져온 AnimSequence 들 (폴더 + 이름 앞부분 + 뼈대로 고른다)"""
    name, _, folder, dest_name, mesh_path, _ = entry
    mesh = load(ROOT + mesh_path)
    skeleton = mesh.get_editor_property('skeleton') if mesh else None
    prefix = dest_name + '_' if dest_name else ''
    out = []
    for obj_path in EAL.list_assets(ROOT + folder, recursive=False, include_folder=False):
        data = EAL.find_asset_data(obj_path)
        if str(data.get_editor_property('asset_class')) != 'AnimSequence':
            continue
        if not str(data.get_editor_property('asset_name')).startswith(prefix):
            continue
        anim = unreal.load_asset(obj_path)
        if anim and anim.get_editor_property('skeleton') == skeleton:
            out.append(anim)
    return out


def strip_root_tracks(entry, bone):
    """애니 묶음의 모든 애니에서 뿌리 뼈 트랙을 지운다 → 그 뼈는 메시 기준 자세(뿌리 배율 x100 포함)를 쓴다.
    Blender 'Armature' 노드는 UE 가 뼈대에서 빼면서 그 배율/축 변환을 메시 기준 자세의 뿌리 뼈에는 넣지만 애니의 뿌리 트랙에는 넣지 않는다
    (UAL / Slime: 애니가 1/100 크기). 제자리 애니라 뿌리 이동(루트 모션)은 없다. 지운 애니 수"""
    count = 0
    for anim in anim_set_sequences(entry):
        unreal.AnimationLibrary.remove_bone_animation(anim, bone, False, True)
        EAL.save_loaded_asset(anim)
        count += 1
    return count


def import_kaykit():
    base = ROOT + '/KayKit'
    rig = import_root_mesh(src('KayKit_Adventurers/Characters/fbx/Knight.fbx'), base + '/Characters')
    if not rig:
        return
    heroes = [p for p in files('KayKit_Adventurers/Characters/fbx/*.fbx') if asset_name(p) != 'Knight']
    run_tasks(heroes, base + '/Characters', lambda: skeletal_options(rig))
    run_tasks(files('KayKit_Skeletons/characters/fbx/*.fbx'), base + '/Enemies', lambda: skeletal_options(rig))
    import_anim_set(ANIM_SETS[0])


def import_kaykit_props():
    base = ROOT + '/KayKit'
    import_static(files('KayKit_Adventurers/Assets/fbx/*.fbx') + files('KayKit_Skeletons/assets/fbx/*.fbx'),
                  base + '/Props', ())
    import_static(files('KayKit_Forest/Assets/fbx/*.fbx'), base + '/Forest', ('Tree', 'Rock'))


def import_kaykit_dungeon():
    """KayKit Dungeon Remastered (CC0) 에서 고른 소품: 보물 상자, 성소 기둥, 기둥/잔해/횃불/바닥 (로우폴리 맵용)"""
    import_static(files('KayKit_Dungeon/Assets/fbx/*.fbx'), ROOT + '/KayKit/Dungeon',
                  ('chest', 'pillar', 'column', 'rubble', 'floor', 'torch'))


def import_quaternius():
    base = ROOT + '/Quaternius'
    ual = import_root_mesh(src('Quaternius_UniversalAnimationLibrary/Unity/UAL1_Standard.fbx'), base + '/UAL')
    if ual:
        run_tasks(files('Quaternius_FantasyRaces/Exports/FBX (Unity)/*.fbx'), base + '/Characters',
                  lambda: skeletal_options(ual))
        run_tasks(files('Quaternius_Bestiary/Exports/FBX (Unity)/*.fbx'), base + '/Enemies',
                  lambda: skeletal_options(ual))
    for fbx in files('Quaternius_AnimatedMonsters/FBX/*.fbx'):  # 뼈대가 저마다 달라 하나씩
        import_root_mesh(fbx, base + '/Monsters')
    for entry in ANIM_SETS[1:]:  # 애니는 메시와 따로 (같이 가져오면 1/100 크기)
        import_anim_set(entry)


def import_portraits():
    """ArtSource/LowPoly/_Generated/Portraits (KayKit 샘플 그림에서 잘라 만든 것) -> /Game/Art/LowPoly/Portraits"""
    folder = ROOT + '/Portraits'
    paths = files('_Generated/Portraits/*.png')
    run_tasks(paths, folder)
    for path in paths:
        tex = load('%s/%s' % (folder, asset_name(path)))
        if tex:
            setp(tex, 'lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
            setp(tex, 'mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            setp(tex, 'compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
            setp(tex, 'never_stream', True)
            EAL.save_loaded_asset(tex)


def import_quaternius_nature():
    import_static(files('Quaternius_StylizedNatureMegaKit/FBX/*.fbx'), ROOT + '/Quaternius/Nature',
                  ('CommonTree', 'Pine', 'TwistedTree', 'DeadTree', 'Rock'))


def main():
    if not os.path.isdir(SRC):
        unreal.log_error('[LowPolyImport] 원본 폴더가 없습니다: ' + SRC)
        return
    with open(MATERIALS_JSON, 'r', encoding='utf-8') as f:
        tables = json.load(f)
    all_steps = [
        ('마스터 머티리얼', 'materials dungeon', None),
        ('텍스처', 'materials dungeon', None),
        ('머티리얼 인스턴스', 'materials dungeon', None),
        ('KayKit 캐릭터/애니', 'meshes', import_kaykit),
        ('KayKit 소품/숲', 'meshes', import_kaykit_props),
        ('KayKit 던전 소품', 'meshes dungeon', import_kaykit_dungeon),
        ('Quaternius 캐릭터/몬스터/애니', 'meshes', import_quaternius),
        ('Quaternius 자연', 'meshes', import_quaternius_nature),
        ('초상화', 'portraits', import_portraits),
        ('머티리얼 꽂기 + 보고서', 'materials meshes report dungeon', None),
    ]
    wanted = set(a.lower() for a in sys.argv[1:]) - {'all', 'animfix', 'retarget', 'check'}
    steps = [(label, fn) for label, tags, fn in all_steps if not wanted or wanted & set(tags.split())]
    log('단계: ' + ', '.join(label for label, _ in steps))
    instances = {}
    masters = {}
    with unreal.ScopedSlowTask(len(steps), 'LowPoly 가져오기') as task:
        task.make_dialog(True)
        for label, fn in steps:
            if task.should_cancel():
                warn('사용자가 중간에 멈춤: ' + label)
                break
            task.enter_progress_frame(1, 'LowPoly 가져오기: ' + label)
            log(label)
            try:
                if label == '머티리얼 인스턴스' and not masters:
                    masters = {'standard': ensure_master('M_LP_Standard', False), 'masked': ensure_master('M_LP_Masked', True)}
                if label == '마스터 머티리얼':
                    masters = {'standard': ensure_master('M_LP_Standard', False),
                               'masked': ensure_master('M_LP_Masked', True)}
                elif label == '텍스처':
                    for vendor, table in tables.items():
                        import_textures(vendor, table)
                elif label == '머티리얼 인스턴스':
                    for vendor, table in tables.items():
                        instances[vendor] = build_instances(vendor, table, masters)
                elif label == '머티리얼 꽂기 + 보고서':
                    if not instances:  # 이번에 인스턴스를 만들지 않았으면 있는 것을 읽는다
                        for vendor, table in tables.items():
                            folder = '%s/%s/Materials' % (ROOT, vendor)
                            instances[vendor] = {k: m for k, m in ((k, load('%s/%s' % (folder, mic_name(k, s)))) for k, s in table.items()) if m}
                    finish(instances)
                else:
                    fn()
            except Exception:
                warn('%s 단계 오류:\n%s' % (label, traceback.format_exc()))
    if ERRORS:
        unreal.log_warning('[LowPolyImport] 경고/오류 %d개 — 보고서의 errors 참고' % len(ERRORS))


# ---------------------------------------------------------------- animfix: 애니 크기 확인/고침

# (설명, convert_scene_unit, import_uniform_scale). 첫 번째는 '지금 가져와 있는 것' 을 잰다 (다시 가져오지 않음)
ANIMFIX_CANDIDATES = [
    ('지금 애니', None, None),
    ('애니 전용 + 단위 변환 x1', True, 1.0),
    ('애니 전용 + 단위 변환 없이 x100', False, 100.0),
    ('애니 전용 + 단위 변환 없이 x1', False, 1.0),
]


def _vec(v):
    return [round(v.x, 3), round(v.y, 3), round(v.z, 3)]


def _reference_chain(mesh):
    """기준 자세에서 가장 높은 뼈까지의 뿌리->끝 뼈 사슬, 그 뼈 높이, 사슬의 부모 기준 변환, 컬링용 크기 (빈 곳에 잠깐 놓고 잰다)"""
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SkeletalMeshActor, unreal.Vector(0.0, 0.0, -150000.0), unreal.Rotator(0, 0, 0))
    try:
        comp = actor.get_editor_property('skeletal_mesh_component')
        comp.set_skeletal_mesh(mesh)
        space = unreal.RelativeTransformSpace
        top, top_z = None, None
        for i in range(comp.get_num_bones()):
            name = str(comp.get_bone_name(i))
            z = comp.get_socket_transform(name, space.RTS_COMPONENT).translation.z
            if top_z is None or z > top_z:
                top, top_z = name, z
        chain, bone = [], top
        while bone and bone != 'None':
            chain.append(bone)
            bone = str(comp.get_parent_bone(bone))
        chain.reverse()
        local = [comp.get_socket_transform(b, space.RTS_PARENT_BONE_SPACE) for b in chain]
        origin, extent = actor.get_actor_bounds(False)
        loc = actor.get_actor_location()
        bounds = {'origin': [round(origin.x - loc.x, 1), round(origin.y - loc.y, 1), round(origin.z - loc.z, 1)],
                  'extent': _vec(extent)}
        return chain, top_z, local, bounds
    finally:
        unreal.EditorLevelLibrary.destroy_actor(actor)


def _measure_anim(anim, chain):
    """애니 첫 프레임에서 뿌리->끝 뼈 사슬을 이어 붙여 끝 뼈 높이를 구한다 (뼈 위치 리타기팅은 반영하지 않음)"""
    lib = unreal.AnimationLibrary
    total = unreal.Transform()
    local = []
    for bone in chain:
        pose = lib.get_bone_pose_for_time(anim, bone, 0.0, False)
        local.append(pose)
        total = unreal.MathLibrary.compose_transforms(pose, total)
    return total.translation.z, local


def _chain_info(chain, transforms):
    return [{'bone': b, 'location': _vec(t.translation), 'scale': _vec(t.scale3d)} for b, t in zip(chain, transforms)]


def _fix_anim_set(entry, report):
    """크기가 맞으면 None, 아니면 고쳐 보고 anim_units.json 에 남길 설정 (dict)"""
    name, _, folder, _, mesh_path, anim_name = entry
    anim_path = '%s%s/%s' % (ROOT, folder, anim_name)
    mesh = load(ROOT + mesh_path)
    out = report['sets'][name] = {'mesh': ROOT + mesh_path, 'anim': anim_path, 'ok': False, 'results': []}
    if not mesh or not load(anim_path):
        out['error'] = '메시 또는 애니 없음'
        warn('animfix %s: %s 또는 %s 가 없음' % (name, ROOT + mesh_path, anim_path))
        return None
    chain, ref_h, ref_local, _ = _reference_chain(mesh)
    out['chain'] = chain
    out['reference'] = _chain_info(chain, ref_local)
    root = chain[0]

    def measure(label, settings):
        anim = load(anim_path)
        if not anim:
            out['results'].append({'candidate': label, 'error': '%s 가 없음' % anim_path})
            return False
        anim_h, anim_local = _measure_anim(anim, chain)
        ratio = anim_h / ref_h if abs(ref_h) > 0.01 else None
        out['results'].append(dict(settings or {}, candidate=label, ref_height=round(ref_h, 2), anim_height=round(anim_h, 2),
                                   ratio=round(ratio, 4) if ratio is not None else None,
                                   anim_chain=_chain_info(chain, anim_local)))
        log('animfix %s: %s -> 기준 자세 %.1f cm, 애니 %.1f cm, 비율 %s' % (
            name, label, ref_h, anim_h, '%.3f' % ratio if ratio is not None else '?'))
        out['ok'] = ratio is not None and 0.8 <= ratio <= 1.25
        return out['ok']

    if measure('지금 애니', None):
        return None
    current = (_read_anim_units().get(name) or {'convert_scene_unit': True, 'import_uniform_scale': 1.0})
    current = {'convert_scene_unit': current.get('convert_scene_unit', True), 'import_uniform_scale': current.get('import_uniform_scale', 1.0)}
    # 1) 지금 애니에서 뿌리 뼈 트랙만 지운다 (Blender Armature 가 빠진 뼈대)
    stripped = strip_root_tracks(entry, root)
    settings = dict(current, strip_root=root)
    if measure('뿌리 뼈 %s 트랙 지우기 (애니 %d개)' % (root, stripped), settings):
        return settings
    # 2) 단위 설정을 바꿔 다시 가져오고, 그래도 안 맞으면 뿌리 트랙도 지워 본다
    for label, unit, uniform in ANIMFIX_CANDIDATES[1:]:
        settings = {'convert_scene_unit': unit, 'import_uniform_scale': uniform}
        log('animfix %s: 애니를 다시 가져온다 (%s)' % (name, label))
        import_anim_set(entry, (unit, uniform))
        if measure(label, settings):
            return settings
        strip_root_tracks(entry, root)
        settings = dict(settings, strip_root=root)
        if measure(label + ' + 뿌리 트랙 지우기', settings):
            return settings
    # 맞는 게 없으면 처음 설정으로 돌려놓는다
    import_anim_set(entry, (True, 1.0))
    return {'convert_scene_unit': True, 'import_uniform_scale': 1.0}


def animfix():
    """애니 묶음마다 크기를 재고, 다르면 뿌리 트랙 지우기 / 단위 설정을 바꿔 다시 가져오기를 해 보며 또 잰다"""
    report = {'generated': time.strftime('%Y-%m-%d %H:%M:%S'), 'sets': {}}
    for entry in ANIM_SETS:
        try:
            chosen = _fix_anim_set(entry, report)
        except Exception:
            warn('animfix %s 오류:\n%s' % (entry[0], traceback.format_exc()))
            continue
        if chosen:
            units = _read_anim_units()
            units[entry[0]] = chosen
            with open(ANIM_UNITS_PATH, 'w', encoding='utf-8') as f:
                json.dump(units, f, indent=1)
            report['sets'][entry[0]]['chosen'] = chosen
    report['errors'] = ERRORS
    with open(ANIM_CHECK_PATH, 'w', encoding='utf-8') as f:
        json.dump(report, f, ensure_ascii=False, indent=1)
    bad = [k for k, v in report['sets'].items() if not v.get('ok')]
    if bad:
        unreal.log_warning('[LowPolyImport] animfix: 크기가 안 맞는 묶음 %s. 결과: %s' % (bad, ANIM_CHECK_PATH))
    else:
        log('animfix: 끝 - 모든 애니 크기가 맞다. 결과: ' + ANIM_CHECK_PATH)


# ---------------------------------------------------------------- retarget: 같이 쓰는 뼈대의 뼈 위치를 메시 비율로

# 비율이 다른 메시들이 같이 쓰는 뼈대 (UAL: 사람 UAL1_Standard / 엘프 / 오크 / Puglin / Imp). KayKit 은 모두 같은 비율이라 그대로
RETARGET_MESHES = ['/Quaternius/UAL/UAL1_Standard']


def retarget():
    fn = getattr(getattr(unreal, 'SurvivorArtStyleSubsystem', None), 'use_mesh_proportions_for_skeleton', None)
    if not fn:
        unreal.log_error('[LowPolyImport] retarget: C++ 함수 SurvivorArtStyleSubsystem.UseMeshProportionsForSkeleton 이 없습니다 '
                         '(SurvivorArena 를 빌드하고 에디터를 다시 연 뒤 실행).')
        return
    for mesh_path in RETARGET_MESHES:
        mesh = load(ROOT + mesh_path)
        skeleton = mesh.get_editor_property('skeleton') if mesh else None
        if not skeleton:
            warn('retarget: %s 의 뼈대가 없음' % mesh_path)
            continue
        changed = fn(skeleton)
        if changed > 0:
            EAL.save_loaded_asset(skeleton)
        log('retarget: %s 뼈 %d 개를 바꿈' % (skeleton.get_path_name(), changed))


# ---------------------------------------------------------------- check: 게임에 쓰는 것 점검 + 안전한 수정

def _try(fn, default=None):
    try:
        return fn()
    except Exception:
        return default


def _asset(path):
    """'/Game/A/B.C' 또는 '/Game/A/B' -> 에셋 (없으면 None). 패키지 이름과 에셋 이름이 다른 것(Dragon.Dragon_Dragon)도 있다"""
    if not path or path == 'None':
        return None
    return _try(lambda: unreal.load_asset(path)) or load(path.split('.')[0])


def _texture_info(tex):
    if not tex:
        return None
    return {'path': path_of(tex),
            'size': [_try(tex.blueprint_get_size_x), _try(tex.blueprint_get_size_y)],
            'never_stream': _try(lambda: tex.get_editor_property('never_stream')),
            'virtual_texture_streaming': _try(lambda: tex.get_editor_property('virtual_texture_streaming')),
            'srgb': _try(lambda: tex.get_editor_property('srgb')),
            'compression': str(_try(lambda: tex.get_editor_property('compression_settings'))),
            'lod_group': str(_try(lambda: tex.get_editor_property('lod_group'))),
            'mip_gen': str(_try(lambda: tex.get_editor_property('mip_gen_settings')))}


def _material_info(mat):
    if not mat:
        return None
    info = {'path': path_of(mat), 'class': mat.get_class().get_name()}
    if isinstance(mat, unreal.MaterialInstance):
        info['parent'] = path_of(_try(lambda: mat.get_editor_property('parent')))
        info['base_color'] = _texture_info(_try(lambda: MEL.get_material_instance_texture_parameter_value(mat, 'BaseColor')))
        info['tint'] = str(_try(lambda: MEL.get_material_instance_vector_parameter_value(mat, 'Tint')))
    base = _try(mat.get_base_material)
    if base:
        info['base_material'] = path_of(base)
        info['used_with_skeletal_mesh'] = _try(lambda: base.get_editor_property('used_with_skeletal_mesh'))
        info['blend_mode'] = str(_try(lambda: base.get_editor_property('blend_mode')))
    return info


def _mesh_slots(mesh):
    prop = 'materials' if isinstance(mesh, unreal.SkeletalMesh) else 'static_materials'
    return [{'slot': str(s.get_editor_property('material_slot_name')),
             'material': _material_info(s.get_editor_property('material_interface'))}
            for s in mesh.get_editor_property(prop)]


def _anim_size_ratio(mesh, anim):
    """기준 자세에서 가장 높은 뼈의 높이 대비, 애니 첫 프레임에서 그 뼈의 높이 (1 이면 정상).
    애니 묶음(ANIM_SETS)의 애니면 그 묶음의 기준 메시로 잰다 (Puglin 처럼 비율이 다른 메시는 retarget 으로 맞추므로)"""
    out = {}
    anim_path = path_of(anim) or ''
    for entry in ANIM_SETS:
        if anim_path.startswith('%s%s/' % (ROOT, entry[2])) and load(ROOT + entry[4]):
            mesh_for_size = load(ROOT + entry[4])
            if mesh_for_size.get_editor_property('skeleton') == mesh.get_editor_property('skeleton'):
                out['measured_with'] = path_of(mesh_for_size)
                break
    else:
        mesh_for_size = mesh
    _, _, _, bounds = _reference_chain(mesh)
    chain, top_z, _, _ = _reference_chain(mesh_for_size)
    anim_z, anim_local = _measure_anim(anim, chain)
    out.update({'component_bounds': bounds, 'bone': chain[-1] if chain else None,
                'ref_height': round(top_z, 2), 'anim_height': round(anim_z, 2),
                'ratio': round(anim_z / top_z, 4) if abs(top_z) > 0.01 else None,
                'root_scale': _vec(anim_local[0].scale3d) if anim_local else None})
    return out


def check():
    report = {'generated': time.strftime('%Y-%m-%d %H:%M:%S'), 'fixed': [], 'problems': [], 'characters': {}, 'monsters': {}}
    problems = report['problems']

    for name in ('M_LP_Standard', 'M_LP_Masked'):
        mat = load('%s/Materials/%s' % (ROOT, name))
        if not mat:
            problems.append('마스터 머티리얼 없음: ' + name)
        elif ensure_usage(mat):
            report['fixed'].append(name + ': 스켈레탈 메시에 사용 켬')

    for obj_path in EAL.list_assets(ROOT + '/KayKit/Textures', recursive=True, include_folder=False):
        tex = unreal.load_asset(obj_path)
        if isinstance(tex, unreal.Texture2D) and palette_texture(tex):
            report['fixed'].append(path_of(tex) + ': 스트리밍 끔')

    with open(ART_JSON, 'r', encoding='utf-8-sig') as f:
        objects = json.load(f).get('Objects', {})
    groups = (('characters', objects.get('SurvivorStatSettings', {}).get('Characters', {})),
              ('monsters', objects.get('SurvivorMonsterSettings', {}).get('Monsters', {})))
    for group, entries in groups:
        for key, entry in entries.items():
            if key.startswith('$') or not isinstance(entry, dict):
                continue
            out = report[group][key] = {'mesh': entry.get('Mesh')}
            mesh = _asset(entry.get('Mesh'))
            if not mesh:
                problems.append('%s %s: 메시 없음 %s' % (group, key, entry.get('Mesh')))
                continue
            out['bounds'] = bounds_of(mesh)
            if isinstance(mesh, unreal.SkeletalMesh):
                out['physics_asset'] = path_of(_try(lambda: mesh.get_editor_property('physics_asset')))
                out['skeleton'] = path_of(_try(lambda: mesh.get_editor_property('skeleton')))
            out['slots'] = _mesh_slots(mesh)
            for slot in out['slots']:
                m = slot['material']
                if not m:
                    problems.append('%s %s: 슬롯 %s 머티리얼 없음' % (group, key, slot['slot']))
                elif m.get('class') == 'MaterialInstanceConstant' and not m.get('parent'):
                    problems.append('%s %s: %s 부모 없음' % (group, key, m['path']))
                elif m.get('used_with_skeletal_mesh') is False:
                    problems.append('%s %s: %s 스켈레탈 메시 사용 꺼짐' % (group, key, m.get('base_material')))
            anim = _asset(entry.get('IdleAnim'))
            if anim:
                try:
                    size = _anim_size_ratio(mesh, anim)
                except Exception as e:
                    size = {'error': str(e)}
                out['idle_size'] = size
                if not size or size.get('ratio') is None or not (0.5 <= size['ratio'] <= 2.0):
                    problems.append('%s %s: 대기 애니를 틀면 크기가 달라짐 %s' % (group, key, size))
            else:
                problems.append('%s %s: 대기 애니 없음 %s' % (group, key, entry.get('IdleAnim')))
            equips = [e.get('Mesh') for e in entry.get('Equipment', []) if isinstance(e, dict)] + \
                     ([entry.get('EquipMesh')] if entry.get('EquipMesh') else [])
            out['equipment'] = {}
            for equip_path in equips:
                equip = _asset(equip_path)
                out['equipment'][equip_path] = _mesh_slots(equip) if equip else None
                if not equip:
                    problems.append('%s %s: 장비 메시 없음 %s' % (group, key, equip_path))

    report['errors'] = ERRORS
    with open(CHECK_PATH, 'w', encoding='utf-8') as f:
        json.dump(report, f, ensure_ascii=False, indent=1)
    for line in report['fixed']:
        log('check 수정: ' + line)
    for line in problems:
        unreal.log_warning('[LowPolyImport] check 문제: ' + line)
    log('check 끝: 수정 %d, 문제 %d. 결과: %s' % (len(report['fixed']), len(problems), CHECK_PATH))


_ARGS = [a.lower() for a in sys.argv[1:]]
_BEFORE = (('animfix', animfix), ('retarget', retarget))
_AFTER = (('check', check),)
_SPECIAL = set(n for n, _ in _BEFORE + _AFTER)
for _name, _fn in _BEFORE:
    if _name in _ARGS:
        _fn()
if not _ARGS or [a for a in _ARGS if a not in _SPECIAL]:
    main()
for _name, _fn in _AFTER:
    if _name in _ARGS:
        _fn()
