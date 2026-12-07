# 로우폴리 원본 에셋 (2026-11-25 내려받음)

itch.io 무료판(KayKit Dungeon 은 GitHub)을 받은 것. 원본 zip 은 여기 두지 않는다 (각 팩 페이지에서 다시 받을 수 있다).
여기에는 UE4 로 가져올 때 쓸 파일만 풀었다: FBX + 텍스처 + 라이선스 + 미리보기.
- 뺀 것: OBJ/MTL, glTF(.gltf/.bin), .blend, .url. FBX 가 따로 있을 때의 `fbx(unity)` 중복도 뺐다.
- Quaternius 팩은 Unreal 용 FBX 가 없어 `FBX (Unity)` 와 `GLB (Godot-Unreal)` 을 둘 다 두었다.
- **UE 4.27 은 스켈레탈 glTF 를 바로 못 가져온다 → FBX 를 쓴다.** GLB 는 UE5 나 Blender 변환용.

이 폴더는 `Content/` 밖이라 에디터가 읽지 않는다. 가져온 결과(.uasset)는 `Content/Art/LowPoly/<팩>/` 에 둔다 (README.md "아트 스타일").

## 라이선스
- CC0: KayKit 5종 (KayKit_Dungeon 포함), Quaternius Universal Animation Library / Stylized Nature MegaKit / LowPoly Animated Monsters.
  - LowPoly Animated Monsters 는 zip 에 라이선스 파일이 없다. itch 페이지 표기가 CC0.
- QAL v1.0 (Quaternius Asset License): Fantasy Races, Bestiary.
  - 상업 게임에 써도 되고 크레딧도 필요 없다.
  - 에셋 자체를 에셋으로 다시 배포하거나 팔면 안 된다. 이 원본 폴더를 공개 저장소에 올리지 말 것.
- 원문: 각 팩 폴더의 `License*.txt`.

## 팩별 내용
| 폴더 | 내용 | 뼈대 / 애니 |
|---|---|---|
| Quaternius_FantasyRaces | Elf_Male, Elf_Female, Orc_Male, Orc_Female. 텍스처: BaseColor 3색(`Variations/`), Normal(**`Textures/Unreal Normal Maps/` 사용**), Roughness, 눈, 머리 | 65본, UE 마네킹식 이름(root, pelvis, spine_01…) = UAL 과 같음. 애니 없음 → UAL 사용 |
| Quaternius_UniversalAnimationLibrary | 애니 43개. `_RM` = 루트 모션 포함판, 기본은 루트 모션 없는 쪽 | Idle_Loop, Walk_Loop, Jog_Fwd_Loop, Sprint_Loop, Roll, Death01, Hit_Chest, Hit_Head, Sword_Idle, Sword_Attack, Punch_Jab, Punch_Cross, Spell_Simple_Enter/Idle_Loop/Shoot/Exit, Pistol_Idle_Loop/Shoot/Reload/Aim_*, Jump_Start/Loop/Land, Crouch_*, Interact, PickUp_Table, Dance_Loop 등 |
| Quaternius_Bestiary | Imp, Puglin (무료판은 7종 중 2종). 텍스처: BaseColor 3색, Emissive, ORM, Normal(`Unreal Normals/` 사용) | 55본 = UAL 에서 새끼손가락만 빠짐 (뼈 이름 같음) → UAL 리타깃 가능. 애니 없음 |
| Quaternius_AnimatedMonsters | Bat, Dragon, Skeleton, Slime (머티리얼 색, 텍스처 없음) | 각자 뼈대 + 애니 포함: Attack/Attack2/Hit/Death/Flying (Bat·Dragon), Idle/Running/Attack/Death/Spawn (Skeleton), Idle/Walk/Attack/Death (Slime) |
| Quaternius_StylizedNatureMegaKit | 무료판 68/116개: CommonTree×5, Pine×5, TwistedTree×5, DeadTree×5, 덤불, 풀 4종, 꽃, 고사리, 버섯, 클로버, 바위, 자갈, 돌길 조각. 텍스처 20장(나무껍질+노멀, 잎, 풀, 꽃, 바위) | 스태틱 메시 |
| KayKit_Adventurers | Barbarian, Knight, Mage, Ranger, Rogue, Rogue_Hooded + 무기/방패 31개(sword 1H/2H, axe 1H/2H, dagger, bow, crossbow, staff, wand, spellbook, shield…). 캐릭터마다 텍스처 1장 | Rig_Medium. 애니 General(Idle/Hit/Death/Spawn…) + MovementBasic(Walk/Run/Jump) |
| KayKit_CharacterAnimations | Rig_Medium: General 15, MovementBasic 11, MovementAdvanced 13(Dodge, Strafe…), CombatMelee 22(1H/2H/Dualwield 공격, Block), CombatRanged 20(Bow/1H/2H 사격, 주문 시전), Simulation 14, Special 15(Skeletons_* 포함), Tools 29. Rig_Large 세트 + 마네킹 | Adventurers·Skeletons 와 같은 Rig_Medium |
| KayKit_Skeletons | Skeleton_Minion, Skeleton_Warrior, Skeleton_Mage, Skeleton_Rogue + 무기/방패 13개. 텍스처 1장 | Rig_Medium. 애니는 CharacterAnimations 사용 (Skeletons_Awaken/Death/Taunt 등 전용 애니 있음) |
| KayKit_Forest | 나무 Tree_1~4·Bare, 덤불 Bush_1~4, 풀 Grass_1~2(양면/단면), 바위 Rock_1~3 — 105개. 텍스처 아틀라스 1장 | 스태틱 메시 |
| KayKit_Dungeon | (2026-12-07, github.com/KayKit-Game-Assets/KayKit-Dungeon-Remastered-1.0 에서 고른 8개) chest, chest_gold(보물 상자), pillar, pillar_decorated(보스 성소), column, rubble_large, torch_lit, floor_tile_extralarge_grates. 텍스처 아틀라스 1장 (슬롯 이름 texture → MI_dungeon) | 스태틱 메시. `import_lowpoly.py dungeon` |

## 쓰임 계획 (초안)
- 플레이어 10명:
  - KayKit Adventurers 6명이 같은 Rig_Medium 이라 애니 한 벌을 같이 쓴다. 무기를 손 소켓에 붙여 무기 계열을 구분한다.
  - 부족한 인원은 Quaternius Elf/Orc 4명 (+ UAL 애니).
- 몬스터: KayKit Skeletons 4종, Quaternius Animated Monsters(Bat/Slime/Skeleton/Dragon=보스), Bestiary Imp/Puglin(UAL 애니).
- 맵: Stylized Nature MegaKit + KayKit Forest.
