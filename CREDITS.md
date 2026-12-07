# 크레딧 (Credits)

## 이 프로젝트에서 만든 것
- C++ 코드 (`Source/`), 게임 데이터 (`Config/`, `Content/Data/`), 도구 (`Tools/`).
- 효과음·배경음: `Tools/Common/make_sounds.py` 로 직접 합성 (`ArtSource/Common/Sounds/`).
- 경험치 보석 그림 (`T_Pickup_Gem_*`): `Tools/Common/make_pickup_icons.py` 로 직접 그림.
- 바닥/예고/가림 머티리얼, 두 맵 (`ForestClearing`, `RuinsArena`) 과 그 미니맵/로딩 그림, 캐릭터 선택 초상화: `Tools/` 스크립트로 만듦.

## 아이콘: game-icons.net (CC BY 3.0)
Icons made by Lorc, Delapouite, Skoll, Sbed, DarkZaitzev, Felbrigg, John Colburn and Willdabeast from [game-icons.net](https://game-icons.net),
licensed under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/).
Modified: recolored, outlined, placed on colored backgrounds with borders or given a glow.

- 쓰인 곳: 스킬/패시브 아이콘, 무기 계열 아이콘, 자석/음식 그림 (`Content/Art/Common/Icons/`).
- 아이콘별 원본 그림 이름과 작가: `ArtSource/Common/Icons/CREDITS.txt`, `ArtSource/Common/Icons/Pickups/CREDITS.txt`.

## 로우폴리 스타일 (`Content/Art/LowPoly/`, `ArtSource/LowPoly/`)
| 팩 | 만든 이 | 라이선스 |
|---|---|---|
| KayKit Adventurers, Skeletons, Character Animations, Forest Nature Pack, Dungeon Remastered | Kay Lousberg ([kaylousberg.com](https://kaylousberg.com)) | CC0 1.0 |
| Quaternius Universal Animation Library, Stylized Nature MegaKit, LowPoly Animated Monsters | Quaternius ([quaternius.com](https://quaternius.com)) | CC0 1.0 |
| Quaternius Fantasy Races, Bestiary | Quaternius | Quaternius Asset License (QAL) v1.0 |

- CC0 은 크레딧이 필요 없지만 고마움을 담아 적는다.
- QAL: 게임에 넣어 쓰는 것은 되지만, 에셋 자체를 에셋으로 다시 배포하거나 팔 수 없다.
  - 원본: `ArtSource/LowPoly/Quaternius_FantasyRaces`, `Quaternius_Bestiary`.
  - 가져온 것: `Content/Art/LowPoly/Quaternius/Characters` (엘프/오크), `Enemies` (임프/퍼글린)와 그 머티리얼/텍스처.
- 각 팩의 라이선스 원문: `ArtSource/LowPoly/<팩>/License*.txt`.

## 사실적 스타일: Epic Games 무료 콘텐츠
- Paragon 영웅/미니언 (`Content/Paragon<이름>/`), Paragon 환경 (`Content/ParagonProps/`), 그와 같이 들어온 `KiteDemo`, `SampleMap`, `Lighting` 일부.
- © Epic Games, Inc. Unreal Engine 으로 만드는 프로젝트 안에서 쓸 수 있다 (Unreal Engine EULA / 마켓플레이스·Fab 콘텐츠 라이선스).
- 원본 에셋(uasset) 형태로 공개 배포하면 안 된다. 반출본에는 게임이 쓰는 에셋만 들어 있다.

## 엔진
Unreal® Engine 4.27, © Epic Games, Inc.

## 공개 저장소에 올릴 때
Epic 콘텐츠 폴더와 QAL 팩(원본 + 가져온 에셋)은 올리지 않는다. `.gitignore` 아래쪽의 주석을 풀면 된다.
라이선스 해석이 필요하면 각 라이선스 원문을 확인한다.
