# -*- coding: utf-8 -*-
"""반출본 점검 (UE 4.27 에디터 전용, 아무것도 고치거나 지우지 않는다).

실행: Output Log 입력줄(Cmd)에  py "<프로젝트 폴더>/Tools/Check/check_content.py"
결과: Saved/Check/check_content.txt

하는 일
  1. 설정/데이터/소스(Config, Content/Data, Source)의 "/Game/..." 경로마다 에셋이 있는지, 실제로 불러지는지 본다.
     불러지지 않으면 출력 로그에서 그 에셋의 LogLinker 오류를 찾는다 (다른 엔진 빌드에서 저장된 에셋 등).
  2. /Game 에셋이 참조하는데 프로젝트에 없는 /Game 패키지를 폴더별로 센다.
     Paragon 팩에는 원래 개발 경로(/Game/Characters/..., /Game/Effects/... 등)를 가리키는 끊긴 참조가 원래 조금 있다.
  3. /Game 에셋이 쓰는 C++ 모듈(/Script/...)과 플러그인 콘텐츠 중 지금 없는 것을 찾는다.
"""
import collections
import os
import re
import time

import unreal

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else ''
PROJECT_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, '..', '..')) if SCRIPT_DIR else \
    os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
OUT_DIR = os.path.join(PROJECT_DIR, 'Saved', 'Check')
TEXT_DIRS = ('Config', os.path.join('Content', 'Data'), 'Source')
TEXT_EXTS = ('.h', '.cpp', '.ini', '.json')
GAME_PATH_RE = re.compile(r'/Game/[A-Za-z0-9_\-./]+')
# 옛 모듈 이름 -> 지금 이름 (DefaultEngine.ini [CoreRedirects])
SCRIPT_REDIRECTS = {'/Script/MyProject': '/Script/SurvivorArena'}


def log(msg):
    unreal.log('[Check] ' + msg)


def to_package(path):
    p = path.rstrip('.').rstrip('/').split(':')[0]
    head, _, last = p.rpartition('/')
    if '.' in last:
        p = head + '/' + last.split('.')[0]
    return p


def text_paths():
    found = collections.defaultdict(set)  # 패키지 -> 파일
    for base in TEXT_DIRS:
        for dirpath, dirnames, filenames in os.walk(os.path.join(PROJECT_DIR, base)):
            for name in filenames:
                if not name.lower().endswith(TEXT_EXTS):
                    continue
                path = os.path.join(dirpath, name)
                try:
                    with open(path, 'r', encoding='utf-8-sig', errors='ignore') as f:
                        text = f.read()
                except Exception:
                    continue
                rel = os.path.relpath(path, PROJECT_DIR).replace('\\', '/')
                for m in GAME_PATH_RE.findall(text):
                    found[to_package(m)].add(rel)
    return found


def dependency_options():
    options = unreal.AssetRegistryDependencyOptions()
    for prop, value in (('include_soft_package_references', True), ('include_hard_package_references', True),
                        ('include_searchable_names', False), ('include_soft_management_references', False),
                        ('include_hard_management_references', False)):
        try:
            options.set_editor_property(prop, value)
        except Exception:
            pass
    return options


def module_exists(script_package):
    name = SCRIPT_REDIRECTS.get(script_package, script_package)
    answered = False
    for finder in (lambda: unreal.find_object(None, name), lambda: unreal.load_package(name)):
        try:
            if finder() is not None:
                return True
            answered = True
        except Exception:
            pass
    return False if answered else None  # None = 알 수 없음


def main():
    started = time.time()
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(True)
    packages = set(str(a.get_editor_property('package_name')) for a in registry.get_assets_by_path('/Game', recursive=True))
    folders = set()
    for p in packages:
        parts = p.split('/')
        for i in range(3, len(parts)):
            folders.add('/'.join(parts[:i]))
    log('/Game 패키지 %d 개' % len(packages))

    # 1. 텍스트가 가리키는 에셋
    refs = text_paths()
    missing_text, load_failed, loaded = {}, {}, 0
    targets = sorted(p for p in refs if p in packages)
    with unreal.ScopedSlowTask(len(targets), '반출본 점검: 에셋 불러 보기') as task:
        task.make_dialog(True)
        for package in targets:
            if task.should_cancel():
                break
            task.enter_progress_frame(1, package)
            try:
                ok = unreal.EditorAssetLibrary.load_asset(package) is not None
            except Exception:
                ok = False
            if ok:
                loaded += 1
            else:
                load_failed[package] = sorted(refs[package])
    for package, files in refs.items():
        if package not in packages and package not in folders:
            missing_text[package] = sorted(files)

    # 2, 3. 에셋 참조
    options = dependency_options()
    missing = collections.defaultdict(set)
    scripts = collections.defaultdict(set)
    plugin_content = collections.defaultdict(set)
    with unreal.ScopedSlowTask(len(packages), '반출본 점검: 참조 확인') as task:
        task.make_dialog(True)
        for package in sorted(packages):
            if task.should_cancel():
                break
            task.enter_progress_frame(1)
            try:
                deps = [str(d) for d in (registry.get_dependencies(package, options) or [])]
            except Exception:
                deps = []
            for dep in deps:
                if dep.startswith('/Game/'):
                    if dep not in packages:
                        missing[dep].add(package)
                elif dep.startswith('/Script/'):
                    scripts[dep].add(package)
                elif not dep.startswith('/Engine/'):
                    plugin_content[dep].add(package)
    missing_by_folder = collections.Counter('/'.join(d.split('/')[:4]) for d in missing)
    bad_scripts = {s: len(u) for s, u in scripts.items() if module_exists(s) is False}

    lines = ['반출본 점검 %s (%.0f 초)' % (time.strftime('%Y-%m-%d %H:%M:%S'), time.time() - started), '',
             '[1] 설정/데이터/소스가 가리키는 에셋: %d 개 중 불러짐 %d, 못 불러옴 %d, 없음 %d' % (
                 len(refs), loaded, len(load_failed), len(missing_text))]
    for package, files in sorted(load_failed.items()):
        lines.append('  못 불러옴  %s  (%s)' % (package, ', '.join(files[:3])))
    for package, files in sorted(missing_text.items()):
        lines.append('  없음      %s  (%s)' % (package, ', '.join(files[:3])))
    lines += ['', '[2] 참조하는데 없는 /Game 패키지: %d 개 (폴더별)' % len(missing)]
    for folder, n in missing_by_folder.most_common():
        lines.append('  %-60s %d' % (folder, n))
    lines += ['', '[3] 없는 C++ 모듈 참조: %d' % len(bad_scripts)]
    for s, n in sorted(bad_scripts.items()):
        lines.append('  %-40s 에셋 %d 개' % (s, n))
    lines.append('    플러그인 콘텐츠 참조: %d' % len(plugin_content))
    for dep, users in sorted(plugin_content.items())[:50]:
        lines.append('  %-60s 예: %s' % (dep, sorted(users)[0]))
    if not os.path.isdir(OUT_DIR):
        os.makedirs(OUT_DIR)
    out = os.path.join(OUT_DIR, 'check_content.txt')
    with open(out, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    log('끝: 못 불러옴 %d, 없음 %d, 없는 참조 %d, 없는 모듈 %d. 결과: %s' % (
        len(load_failed), len(missing_text), len(missing), len(bad_scripts), out))


main()
