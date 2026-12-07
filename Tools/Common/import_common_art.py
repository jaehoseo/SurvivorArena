# -*- coding: utf-8 -*-
"""두 아트 스타일이 같이 쓰는 그림/소리를 /Game/Art/Common 으로 가져온다 (UE 4.27 에디터 전용, 다시 실행해도 됨).

실행: Output Log 입력줄(Cmd)에  py "E:/SurvivorArena/Tools/Common/import_common_art.py"
      머티리얼만 다시 만들기:      py "E:/SurvivorArena/Tools/Common/import_common_art.py" materials
가져오는 것
  ArtSource/Common/Icons/Skills/*.png  -> /Game/Art/Common/Icons/Skills   (스킬/패시브 아이콘, UI 텍스처 설정)
  ArtSource/Common/Icons/Types/*.png   -> /Game/Art/Common/Icons/Types    (무기 계열 아이콘)
  ArtSource/Common/Icons/Pickups/*.png -> /Game/Art/Common/Icons/Pickups  (경험치 보석/자석/음식: 월드에 그리는 그림, 밉맵 있음)
  ArtSource/Common/Sounds/SFX/*.wav    -> /Game/Art/Common/Sounds/SFX     (효과음: 사운드 클래스 SC_SFX, 월드 소리는 SA_World 감쇠, 같은 소리 동시 6개)
  ArtSource/Common/Sounds/Music/*.wav  -> /Game/Art/Common/Sounds/Music   (배경음: SC_BGM, 반복)
  사운드 클래스 SC_SFX / SC_BGM (옵션의 효과음/배경음 크기), 감쇠 SA_World 는 없으면 만든다.
만드는 머티리얼 (/Game/Art/Common/Materials, 실행할 때마다 그래프를 다시 만든다)
  M_Indicator: 바닥 원 예고 (디퍼드 데칼, 이미시브). 파라미터 Color(HDR), Progress(0 = 테두리만 ~ 1 = 가득), OutlineOpacity, Angle(360 = 원)
  M_Occluder : 카메라를 가리는 장애물에 씌우는 반투명 (라이팅 받음). 파라미터 Albedo/Normal(텍스처), Tint, Opacity, Roughness
"""
import glob
import os
import sys

import unreal

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else ''
PROJECT_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, '..', '..')) if SCRIPT_DIR else \
    os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
SRC = os.path.join(PROJECT_DIR, 'ArtSource', 'Common')
ROOT = '/Game/Art/Common'
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log('[CommonArt] ' + msg)


def import_files(paths, dest):
    tasks = []
    for path in paths:
        task = unreal.AssetImportTask()
        task.set_editor_property('filename', path)
        task.set_editor_property('destination_path', dest)
        task.set_editor_property('automated', True)
        task.set_editor_property('replace_existing', True)
        task.set_editor_property('save', True)
        tasks.append(task)
    if tasks:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    return tasks


def ui_texture(texture):
    for prop, value in (('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI),
                        ('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                        ('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON),
                        ('never_stream', True), ('srgb', True)):
        try:
            texture.set_editor_property(prop, value)
        except Exception as e:
            unreal.log_warning('[CommonArt] %s: %s 설정 실패 (%s)' % (texture.get_name(), prop, e))
    EAL.save_loaded_asset(texture)


def import_textures(folder, label):
    icons = sorted(glob.glob(os.path.join(SRC, 'Icons', folder, '*.png')))
    dest = '%s/Icons/%s' % (ROOT, folder)
    import_files(icons, dest)
    count = 0
    for path in icons:
        name = os.path.splitext(os.path.basename(path))[0]
        texture = unreal.load_asset('%s/%s' % (dest, name))
        if texture:
            ui_texture(texture)
            count += 1
        else:
            unreal.log_warning('[CommonArt] 가져오기 실패: ' + path)
    log('%s %d / %d 개 -> %s' % (label, count, len(icons), dest))


def import_pickups():
    """줍는 아이템 그림: 월드에서 판에 그리므로 UI 설정 대신 밉맵을 둔다 (작게 보여도 지글거리지 않게)"""
    paths = sorted(glob.glob(os.path.join(SRC, 'Icons', 'Pickups', '*.png')))
    dest = ROOT + '/Icons/Pickups'
    import_files(paths, dest)
    count = 0
    for path in paths:
        texture = unreal.load_asset('%s/%s' % (dest, os.path.splitext(os.path.basename(path))[0]))
        if not texture:
            unreal.log_warning('[CommonArt] 가져오기 실패: ' + path)
            continue
        setp(texture, 'srgb', True)
        setp(texture, 'never_stream', True)
        EAL.save_loaded_asset(texture)
        count += 1
    log('줍기 그림 %d / %d 개 -> %s' % (count, len(paths), dest))


def setp(obj, prop, value):
    try:
        obj.set_editor_property(prop, value)
        return True
    except Exception as e:
        unreal.log_warning('[CommonArt] %s.%s 설정 실패 (%s)' % (obj.get_name() if hasattr(obj, 'get_name') else obj, prop, e))
        return False


def ensure_asset(name, folder, cls, factory):
    path = '%s/%s' % (folder, name)
    asset = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
    if not asset:
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory)
    if not asset:
        unreal.log_warning('[CommonArt] 만들지 못함: ' + path)
    return asset


def enum(owner, name):
    value = getattr(owner, name, None)
    if value is None:
        unreal.log_warning('[CommonArt] %s.%s 가 없음' % (owner.__name__, name))
    return value


def new_material(name):
    """있으면 그래프를 비우고, 없으면 만든다"""
    folder = ROOT + '/Materials'
    mat = ensure_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    if mat:
        MEL.delete_all_material_expressions(mat)
    return mat


def expr(mat, cls, x, y, param=None, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    if param:
        setp(e, 'parameter_name', param)
    for k, v in props.items():
        setp(e, k, v)
    return e


def finish_material(mat):
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    log('머티리얼 ' + mat.get_path_name())


# 원(또는 Angle 도 부채꼴) 예고: 옅은 바탕 + 가운데서 Progress 반경까지 채움 + 채움 끝 밝은 띠 + 바깥 테두리(OutlineOpacity)
INDICATOR_HLSL = """float2 p = UV * 2.0 - 1.0;
float r = length(p);
float aa = clamp(fwidth(r) * 1.5, 0.002, 0.05);
float inside = 1.0 - smoothstep(1.0 - aa, 1.0, r);
float ang = degrees(acos(clamp(-p.y / max(r, 0.0001), -1.0, 1.0)));
float sector = Angle >= 359.0 ? 1.0 : 1.0 - smoothstep(Angle * 0.5 - 1.0, Angle * 0.5, ang);
float ring = inside * smoothstep(0.90 - aa, 0.90, r);
float fill = inside * (1.0 - smoothstep(Progress - aa, Progress, r));
float front = inside * smoothstep(Progress - 0.05, Progress, r) * (1.0 - smoothstep(Progress, Progress + aa, r)) * step(0.001, Progress) * step(Progress, 0.999);
return saturate(0.10 * inside + 0.35 * fill + 0.6 * front + Outline * ring) * sector;"""


def make_indicator():
    mat = new_material('M_Indicator')
    if not mat:
        return
    # 디퍼드 데칼은 Blend Mode 가 Translucent 여야 컴파일된다 (아니면 기본 머티리얼로 그려진다)
    setp(mat, 'blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    setp(mat, 'material_domain', enum(unreal.MaterialDomain, 'MD_DEFERRED_DECAL'))
    setp(mat, 'decal_blend_mode', enum(unreal.DecalBlendMode, 'DBM_EMISSIVE'))
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    progress = expr(mat, unreal.MaterialExpressionScalarParameter, -900, 120, 'Progress', default_value=0.0)
    outline = expr(mat, unreal.MaterialExpressionScalarParameter, -900, 220, 'OutlineOpacity', default_value=1.0)
    angle = expr(mat, unreal.MaterialExpressionScalarParameter, -900, 320, 'Angle', default_value=360.0)
    color = expr(mat, unreal.MaterialExpressionVectorParameter, -500, -200, 'Color',
                 default_value=unreal.LinearColor(5.0, 0.075, 0.075, 1.0))
    custom = expr(mat, unreal.MaterialExpressionCustom, -500, 100, code=INDICATOR_HLSL, description='Indicator',
                  output_type=enum(unreal.CustomMaterialOutputType, 'CMOT_FLOAT1'))
    inputs = []
    for name in ('UV', 'Progress', 'Outline', 'Angle'):
        item = unreal.CustomInput()
        item.set_editor_property('input_name', name)
        inputs.append(item)
    setp(custom, 'inputs', inputs)
    for source, pin in ((uv, 'UV'), (progress, 'Progress'), (outline, 'Outline'), (angle, 'Angle')):
        if not MEL.connect_material_expressions(source, '', custom, pin):
            unreal.log_warning('[CommonArt] M_Indicator: %s 연결 실패' % pin)
    emissive = expr(mat, unreal.MaterialExpressionMultiply, -200, 0)
    MEL.connect_material_expressions(color, '', emissive, 'A')
    MEL.connect_material_expressions(custom, '', emissive, 'B')
    # 이미시브 데칼은 Opacity 를 곱해 더한다: Opacity 는 1 (기본값) 그대로 두고 밝기를 색에 넣는다
    MEL.connect_material_property(emissive, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)


def make_occluder():
    mat = new_material('M_Occluder')
    if not mat:
        return
    setp(mat, 'blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    setp(mat, 'translucency_lighting_mode', enum(unreal.TranslucencyLightingMode, 'TLM_SURFACE_PER_PIXEL_LIGHTING'))
    setp(mat, 'used_with_instanced_static_meshes', True)
    white = unreal.load_asset('/Engine/EngineResources/WhiteSquareTexture')
    flat = unreal.load_asset('/Engine/EngineMaterials/DefaultNormal')
    albedo = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -800, -200, 'Albedo', texture=white)
    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -800, 60, 'Tint', default_value=unreal.LinearColor(1, 1, 1, 1))
    base = expr(mat, unreal.MaterialExpressionMultiply, -450, -100)
    MEL.connect_material_expressions(albedo, 'RGB', base, 'A')
    MEL.connect_material_expressions(tint, '', base, 'B')
    MEL.connect_material_property(base, '', unreal.MaterialProperty.MP_BASE_COLOR)
    normal = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -800, 220, 'Normal', texture=flat,
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    MEL.connect_material_property(normal, 'RGB', unreal.MaterialProperty.MP_NORMAL)
    opacity = expr(mat, unreal.MaterialExpressionScalarParameter, -450, 300, 'Opacity', default_value=1.0)
    MEL.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
    rough = expr(mat, unreal.MaterialExpressionScalarParameter, -450, 400, 'Roughness', default_value=0.8)
    MEL.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    finish_material(mat)


# 월드 위치에서 나는 소리 (거리로 줄어든다). 나머지(줍기/보상/UI)는 2D
WORLD_SOUNDS = ('S_Hit_', 'S_Explosion_', 'S_Monster_', 'S_Dragon_', 'S_Ground_', 'S_Swing_', 'S_Throw', 'S_Bow_', 'S_Gun_', 'S_Magic_')


def import_sounds():
    folder = ROOT + '/Sounds'
    sfx_class = ensure_asset('SC_SFX', folder, unreal.SoundClass, unreal.SoundClassFactory())
    bgm_class = ensure_asset('SC_BGM', folder, unreal.SoundClass, unreal.SoundClassFactory())
    attenuation = ensure_asset('SA_World', folder, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    if attenuation:
        settings = attenuation.get_editor_property('attenuation')
        setp(settings, 'attenuate', True)
        setp(settings, 'spatialize', True)
        setp(settings, 'attenuation_shape', unreal.AttenuationShape.SPHERE)
        setp(settings, 'attenuation_shape_extents', unreal.Vector(1500.0, 0.0, 0.0))
        setp(settings, 'falloff_distance', 5000.0)
        setp(attenuation, 'attenuation', settings)
    for asset in (sfx_class, bgm_class, attenuation):
        if asset:
            EAL.save_loaded_asset(asset)

    for sub, sound_class, music in (('SFX', sfx_class, False), ('Music', bgm_class, True)):
        paths = sorted(glob.glob(os.path.join(SRC, 'Sounds', sub, '*.wav')))
        dest = '%s/Sounds/%s' % (ROOT, sub)
        import_files(paths, dest)
        count = 0
        for path in paths:
            name = os.path.splitext(os.path.basename(path))[0]
            wave = unreal.load_asset('%s/%s' % (dest, name))
            if not wave:
                unreal.log_warning('[CommonArt] 가져오기 실패: ' + path)
                continue
            if sound_class:
                setp(wave, 'sound_class_object', sound_class)
            if music:
                setp(wave, 'looping', True)
            else:
                if attenuation and name.startswith(WORLD_SOUNDS):
                    setp(wave, 'attenuation_settings', attenuation)
                # 같은 소리가 한꺼번에 많이 나면 오래된 것부터 끊는다 (몬스터 무리 타격)
                concurrency = unreal.SoundConcurrencySettings()
                setp(concurrency, 'max_count', 6)
                setp(concurrency, 'resolution_rule', unreal.MaxConcurrentResolutionRule.STOP_OLDEST)
                if setp(wave, 'override_concurrency', True):
                    setp(wave, 'concurrency_overrides', concurrency)
            EAL.save_loaded_asset(wave)
            count += 1
        log('%s %d / %d 개 -> %s' % ('배경음' if music else '효과음', count, len(paths), dest))


def main():
    only_materials = 'materials' in sys.argv[1:]
    if not only_materials:
        import_textures('Skills', '스킬 아이콘')
        import_textures('Types', '무기 계열 아이콘')
        import_pickups()
        import_sounds()
    make_indicator()
    make_occluder()


main()
