# 서바이버 아레나 (Survivor Arena)

Unreal Engine 4.27 C++ 로 만든 3D 서바이버라이크 게임.
캐릭터를 고르고, 자동으로 나가는 무기로 몰려오는 몬스터와 보스를 상대하며, 레벨업 카드로 무기와 패시브를 키운다.

## 빌드와 실행
1. 준비물:
   - Unreal Engine 4.27 (Epic Games Launcher)
   - Visual Studio 2019 ("C++를 사용한 게임 개발" 워크로드)
2. `GenerateProjectFiles.bat` 를 실행한다.
   - Epic Games Launcher 의 UE 4.27 을 찾아 그 UnrealBuildTool 로 `SurvivorArena.sln` 을 만든다.
   - 다른 4.27 엔진(소스 빌드 등)이면 엔진 폴더를 준다: `GenerateProjectFiles.bat "D:\UE_4.27"`
   - uproject 오른쪽 클릭 메뉴는 PC 에 다른 버전(UE5 등)의 엔진 선택 도구가 등록돼 있으면 실패할 수 있다.
3. `SurvivorArena.sln` 을 열어 **Development Editor / Win64** 로 빌드한다.
4. Visual Studio 에서 SurvivorArena 를 시작 프로젝트로 두고 실행(F5 / Ctrl+F5)하면 에디터가 이 프로젝트로 열린다.
   - 처음 열 때는 셰이더 컴파일에 시간이 걸린다.
5. 플레이(PIE)하면 타이틀 화면이 나온다. 시작하면 지금 아트 스타일의 맵으로 간다.
6. 반출 직후에는 `Tools/Check/check_content.py` 로 빠진 에셋이 없는지 확인한다 (아래 "도구").

## Git 저장소와 Paragon 콘텐츠
- uasset/umap 과 그림·소리·FBX 원본은 Git LFS 로 저장한다 (`.gitattributes`). 받을 때는 Git LFS 를 설치하고 `git lfs install` 뒤에 clone 한다.
- 줄바꿈은 바꾸지 않고 그대로 저장한다 (`* -text`: C++/ini 는 CRLF, Python 은 LF).
- `Content/Paragon*` (Epic Games 무료 Paragon 팩, 약 14 GB)는 용량과 라이선스 때문에 저장소에 넣지 않는다 (`.gitignore`).
  새로 받은 사본에서는 Fab 에서 아래 팩을 이 프로젝트에 추가한다. 폴더가 `Content/Paragon<이름>` 으로 들어가야 한다.
  - 영웅: Feng Mao, Fey, Gideon, Greystone, Grux, Kallari, Lt. Belica, Morigesh, Rampage, Sevarog, Shinbi, Sparrow
  - Paragon: Minions
  - 환경: Agora / Monolith 환경 팩 (`Content/ParagonProps`. 같이 들어오는 `KiteDemo`, `SampleMap`, `Lighting` 은 쓰지 않는다)
- Paragon 이 없으면 사실적 스타일(모델·맵·초상화)과 두 스타일이 같이 쓰는 무기·몬스터 FX 가 빠진다. 로우폴리 스타일 모델·맵·아이콘·소리는 저장소만으로 된다.

## 폴더
| 폴더 | 내용 |
|---|---|
| `Source/SurvivorArena/` | 게임 모듈 (아래 "코드") |
| `Config/` | 프로젝트 설정. `DefaultGame.ini` 에 게임 수치 (몬스터, 캐릭터, 무기 공통값, 픽업, 배경음 등) |
| `Content/Data/` | `SurvivorSkills.json` (무기·패시브), `ArtSets/<스타일>.json` (아트 스타일별 덮어쓰기) |
| `Content/Art/Common/` | 두 스타일이 같이 쓰는 아이콘·효과음·배경음·머티리얼 |
| `Content/Art/LowPoly/` | 로우폴리 스타일 (KayKit / Quaternius) 과 맵 `ForestClearing` (숲속 공터) |
| `Content/Art/Realistic/` | 사실적 스타일 초상화·머티리얼과 맵 `RuinsArena` (잊힌 유적) |
| `Content/Paragon*/` 등 | Epic 무료 콘텐츠 중 게임이 쓰는 에셋 (사실적 스타일 캐릭터/몬스터/환경, 무기 FX) |
| `ArtSource/` | 에디터로 가져오기 전 원본 (FBX, PNG, WAV) |
| `Tools/` | 에디터 Python 스크립트와 그림/소리 생성 스크립트 |

## 코드 (`Source/SurvivorArena/`)
| 폴더 | 내용 |
|---|---|
| `Title/` | 타이틀 게임 모드·컨트롤러 (시작 / 캐릭터 선택 / 옵션) |
| `Game/` | 게임 모드, 플레이어 캐릭터·컨트롤러, 애니 인스턴스, 카메라를 가리는 장애물 투명 처리 |
| `Weapons/` | 무기 데이터(`SurvivorSkills.json`) 읽기, 무기 발동·투사체·장판, 무기 공통 설정 |
| `Monster/` | 몬스터, 스폰·난이도 곡선, 보스 범위 공격 예고, 보스 성소 |
| `Stats/` `Progression/` | 스탯·체력, 경험치·레벨업 |
| `Pickups/` | 경험치 보석·자석·음식, 보물 상자 |
| `Combat/` | 넉백 |
| `UI/` | HUD, 레벨업 카드, 보물 상자 보상, 일시정지 정보, 결과, 옵션, 캐릭터 선택, 미니맵, 로딩, 피해 숫자 |
| `Options/` `Audio/` | 사용자 옵션 저장, 배경음 |
| `Art/` | 아트 스타일 적용 (`Content/Data/ArtSets/<스타일>.json`) |

## 아트 스타일
- 옵션(타이틀)에서 **로우폴리**(기본) / **사실적** 을 고른다.
- 기본 데이터(C++ 기본값 + `DefaultGame.ini` + `SurvivorSkills.json`)에는 캐릭터·몬스터 모델이 없다.
- 스타일 파일 `Content/Data/ArtSets/<스타일>.json` 이 모델·애니·초상화·맵 등을 덮어쓴다.
- 형식 설명은 `Source/SurvivorArena/Art/SurvivorArtStyle.h` 와 각 json 의 `_Comment`.

## 도구 (`Tools/`)
에디터 스크립트는 Output Log 입력줄(Cmd)에 `py "<프로젝트 폴더>/Tools/<경로>"` 로 실행한다. 다시 실행해도 된다.
| 스크립트 | 하는 일 |
|---|---|
| `Check/check_content.py` | 반출본 점검: 설정/데이터가 가리키는 에셋이 있고 불러지는지, 빠진 참조 |
| `Common/import_common_art.py` | `ArtSource/Common` 의 아이콘·소리를 가져오고 공용 머티리얼을 만든다 (`materials` = 머티리얼만) |
| `ArtImport/import_lowpoly.py` | `ArtSource/LowPoly` 의 FBX 를 가져와 로우폴리 스타일을 꾸민다 (단계 이름을 주면 그 단계만) |
| `ArtImport/lowpoly_map.py` | 로우폴리 맵 `ForestClearing` 을 만든다 (`capture` = 미니맵/로딩 그림만) |
| `ArtImport/realistic_map.py` | 사실적 맵 `RuinsArena` 를 만든다 (`capture` = 미니맵/로딩 그림만) |
| `ArtImport/realistic_portraits.py` | 사실적 스타일 캐릭터 초상화를 찍는다 |

에디터 밖에서 실행하는 스크립트(일반 Python 3, Pillow / numpy / scipy):
| 스크립트 | 하는 일 |
|---|---|
| `Common/make_skill_icons.py`, `Common/make_pickup_icons.py` | game-icons.net 그림으로 아이콘 PNG 를 만든다 |
| `Common/make_sounds.py` | 효과음·배경음 WAV 를 합성한다 |
| `ArtImport/make_lowpoly_variants.py` | KayKit 색 바꾼 텍스처와 선택 화면 초상화 |

## 라이선스
에셋 출처와 라이선스는 `CREDITS.md`. 공개 저장소에 올리기 전에 꼭 읽는다.
