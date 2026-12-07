// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Stats/SurvivorStatComponent.h"
#include "SurvivorWeaponSettings.generated.h"

struct FSurvivorWeaponDefinition;
struct FSurvivorSkillStatMod;

/** 데이터의 스탯 보정 이름 하나를 서바이버 스탯으로 바꾸는 규칙 (다른 이름을 쓰는 데이터용): 스탯 값 = 데이터 값 × Scale */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorStatMapping
{
	GENERATED_BODY()

	/** 데이터의 스탯 보정 이름 (StatMods.Category) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mapping")
	FString Name;

	/** 서바이버 스탯 (프로젝트 세팅 > Survivor Stats 의 이름) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mapping")
	FName StatId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mapping")
	ESurvivorStatModifierOp Op = ESurvivorStatModifierOp::Add;

	/** 데이터 값에 곱하는 수 (‰ 단위 값이면 0.001) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mapping")
	float Scale = 1.f;
};

/** 무기 레벨이 하나 오를 때 붙는 보너스 (레벨마다 누적) */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorWeaponLevelBonus
{
	GENERATED_BODY()

	/** 피해 증가 (버프/오라/회복 무기는 효과 증가). 0.2 = +20% */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	float DamagePercent = 0.f;

	/** 쿨타임 감소. 0.1 = -10% */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	float CooldownReduction = 0.f;

	/** 범위 증가. 0.2 = +20% */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	float AreaPercent = 0.f;

	/** 공격 대상/투사체 수 증가 (버프 무기는 하나당 지속 시간 +20%) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	int32 ExtraCount = 0;
};

/** 무기 계열 표시 정보 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorWeaponTypeInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WeaponType")
	FName Type;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WeaponType")
	FText DisplayName;

	/** 보상 카드/슬롯 강조 색 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WeaponType")
	FLinearColor Color = FLinearColor::White;

	/** 이 계열 공격 무기의 기본 넉백 거리 (cm). 상태이상/돌진 배율을 곱한다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WeaponType", meta = (ClampMin = "0.0", Units = "cm"))
	float Knockback = 50.f;

	/**
	 * 계열 아이콘 (투명 배경에 흰 그림, UI 가 글자색으로 칠한다). /Game/Art/Common/Icons/Types (Tools/Common/make_skill_icons.py).
	 * 캐릭터 선택 타일에 쓴다
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WeaponType", meta = (AllowedClasses = "Texture2D,PaperSprite"))
	FSoftObjectPath Icon;
};

/**
 * 무기 계열 묶음: 패시브 칸 효과(패시브/버프/오라)의 무기 스탯이 묶음 안의 모든 계열 무기에 붙는다
 * (예: 단검 패시브의 공격력이 한손검/단검/곡도 무기에). 묶음에 없는 계열은 그 계열 무기에만
 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorWeaponGroupInfo
{
	GENERATED_BODY()

	/** 묶음 이름 (계열 이름과 겹치지 않게) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WeaponGroup")
	FName Group;

	/** 스탯 이름 앞에 붙는 표시 이름 (예: "한손 무기" → "한손 무기 공격력") */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WeaponGroup")
	FText DisplayName;

	/** 묶는 계열 (WeaponTypes 의 Type). 한 계열은 한 묶음에만 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WeaponGroup")
	TArray<FName> Types;

	/** 이 묶음 계열 패시브의 효과 배율 (PassiveEffectScale 에 곱한다. 버프/오라는 해당 없음). 계열 수가 적어 시너지가 적은 묶음 보정 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WeaponGroup", meta = (ClampMin = "0.0"))
	float PassiveEffectScale = 1.f;
};

/**
 * 공용 패시브 하나: 무기와 관계 없는 스탯 하나를 레벨마다 올린다 (× 레벨 × PassiveEffectScale).
 * bMergeCommonPassives 면 데이터의 "공용 스탯만 있는 패시브"들을 빼고 이것들로 대신한다 (스탯마다 하나)
 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorCommonPassive
{
	GENERATED_BODY()

	/** 패시브 Id (콘솔 Survivor.Passive.Add 에도 쓴다. 데이터 Id 와 겹치면 안 된다) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive")
	FText Name;

	/** 카드 설명 (bShowPassiveDescription 일 때) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive")
	FText Description;

	/** 아이콘 (UI/Skill 의 PaperSprite) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive", meta = (AllowedClasses = "PaperSprite"))
	FSoftObjectPath Icon;

	/** 등급 (Grades 의 Grade). 새 선택지는 등급을 먼저 뽑으므로 출현 빈도가 된다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive")
	FName Grade = TEXT("Uncommon");

	/** 레벨마다 붙는 보너스 (Source / WeaponType 은 쓰지 않는다: 항상 캐릭터 전체) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive")
	FSurvivorStatModifier PerLevel;
};

/** 등급 표시 정보, 레벨업 보상 등장 가중치, 등급별 무기 배율 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorGradeInfo
{
	GENERATED_BODY()

	/** 등급 이름 (Uncommon, Rare, Heroic, Legendary, Mythic) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade")
	FName Grade;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade")
	FLinearColor Color = FLinearColor::White;

	/** 레벨업 보상에서 '새로 얻기' 선택지가 이 등급으로 나올 가중치 (등급끼리의 비율. 합이 100 이면 그대로 %) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade", meta = (ClampMin = "0.0"))
	float Weight = 1.f;

	/** 이 등급 무기의 피해/효과 배율 (직접 피해, 장판 피해, 버프/회복 효과) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade", meta = (ClampMin = "0.0"))
	float PowerScale = 1.f;

	/** 이 등급 무기의 범위 배율 (범위 공격/폭발 반경, 장판 크기). 데이터 범위에 곱한 뒤 MinAreaRadius~MaxAreaRadius 로 자른다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade", meta = (ClampMin = "0.01"))
	float AreaScale = 1.f;

	/** 이 등급 무기의 FX 크기 배율 (시전/대상/투사체/타격 FX. 위치는 그대로, 크기만) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade", meta = (ClampMin = "0.01"))
	float FxScale = 1.f;
};

/**
 * 무기/패시브 규칙. 에디터의 [프로젝트 세팅 > 게임 > Survivor Weapons] 에서 바꿀 수 있다.
 *
 * - 데이터: Content/Data/SurvivorSkills.json (Weapons = 무기, Passives = 패시브)
 * - 보유 한도: 무기 MaxWeaponSlots 개, 패시브 MaxPassiveSlots 개. 레벨업 보상으로 새로 얻거나 레벨을 올린다.
 * - 공격 무기: 쿨타임/사거리/범위/대상 수/피해 배율은 데이터 값을 아래 배율로 환산한다.
 *   피해 = 공격력 × (DamagePermil ‰ / 1000) × 레벨 보너스 × (1 + 피해 증가 + 계열 피해 증가), 치명타 시 × (1 + 치명타 피해)
 * - 패시브/버프/오라: 데이터의 StatMods (서바이버 스탯 이름, StatMappings 로 다른 이름도 가능) 를 서바이버 스탯 보너스로, 효과 × PassiveEffectScale.
 *   그중 무기 스탯(WeaponTypeStats: 공격력/피해 증가/공격 속도/치명타/넉백 강도)은 같은 묶음(WeaponGroups) 계열 무기에만 붙고
 *   (bPassiveWeaponStatsMatchType), 나머지(체력/방어/회피/재생/이동 속도/넉백 저항 등)는 캐릭터 공용
 * - 등급: 새로 얻는 선택지는 먼저 등급을 Grades 의 Weight 비율로 뽑고, 그 등급 안에서 고르게 뽑는다.
 *   (지금 받을 수 있는 게 없는 등급은 빼고 비율을 다시 나눈다. 가진 것 강화는 등급과 상관없이 고르게)
 *   등급마다 피해(PowerScale)/범위(AreaScale)/FX 크기(FxScale) 배율을 줄 수 있다 (기본은 모두 1)
 * - 버프/오라/회복 스킬은 패시브로 취급한다: 패시브 칸(MaxPassiveSlots)을 쓰고 최대 레벨은 PassiveMaxLevel
 * - 넉백: 무기 고유 넉백 = 계열 기본값(WeaponTypes) × 상태이상/돌진 배율 (KnockbackOverrides 로 무기별 지정 가능),
 *   맞힐 때 × (1 + 플레이어 넉백 강도) × (1 - 몬스터 넉백 저항). 버프/오라/회복 무기는 넉백 없음.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Survivor Weapons"))
class SURVIVORARENA_API USurvivorWeaponSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USurvivorWeaponSettings();

	static const USurvivorWeaponSettings* Get() { return GetDefault<USurvivorWeaponSettings>(); }

	// --- 데이터 ---
	/** Content 폴더 기준 JSON 경로 */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	FString DataFile = TEXT("Data/SurvivorSkills.json");

	// --- 보유 ---
	UPROPERTY(Config, EditAnywhere, Category = "Slots", meta = (ClampMin = "1", ClampMax = "20"))
	int32 MaxWeaponSlots = 10;

	UPROPERTY(Config, EditAnywhere, Category = "Slots", meta = (ClampMin = "1", ClampMax = "20"))
	int32 MaxPassiveSlots = 10;

	UPROPERTY(Config, EditAnywhere, Category = "Slots", meta = (ClampMin = "1"))
	int32 WeaponMaxLevel = 8;

	UPROPERTY(Config, EditAnywhere, Category = "Slots", meta = (ClampMin = "1"))
	int32 PassiveMaxLevel = 5;

	// --- 레벨업 보상 ---
	/** 레벨업 때 보여줄 선택지 수 (최대 4) */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (ClampMin = "1", ClampMax = "4"))
	int32 ChoiceCount = 3;

	/** 선택지 한 칸이 '가진 것 강화'로 나올 확률 (나머지는 새 무기/패시브. 강화할 게 없거나 새로 얻을 게 없으면 다른 쪽) */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float UpgradeChance = 0.2f;

	/**
	 * 레벨업 카드(강화, 새로 얻기 모두)가 한 번에 2레벨 / 3레벨을 올릴 확률 (나머지는 1레벨, 새로 얻기면 처음부터 2/3레벨).
	 * 올린 레벨이 최대 레벨을 넘는 경우는 나오지 않고 1레벨 카드가 된다 (무기 최대 8: 7레벨 = +1 만, 6레벨 = +1/+2). 보물 상자는 1레벨씩
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DoubleUpgradeChance = 0.1f;

	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TripleUpgradeChance = 0.03f;

	/** 한 판에 쓸 수 있는 '다시 뽑기' 횟수: 보상 창(레벨업/시작 무기)의 카드를 모두 새로 뽑는다 (지금 카드와 다른 것 먼저). 0 = 버튼 없음 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (ClampMin = "0"))
	int32 RerollCount = 10;

	/**
	 * 한 판에 쓸 수 있는 '제외' 횟수: 새 무기/패시브 카드 하나를 이번 판에서 빼고(레벨업·시작 무기·보물 상자에 다시 안 나옴)
	 * 그 자리에만 새 카드를 뽑는다. 가진 것 강화/회복 카드는 제외할 수 없다. 0 = 버튼 없음
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (ClampMin = "0"))
	int32 BanishCount = 10;

	/**
	 * 패시브 칸 스킬(버프/오라/회복) 중 무기 능력치(WeaponTypeStats)를 하나도 올리지 않는 것은 새로 얻기 후보에서 뺀다:
	 * 방어 버프(방어력/회피/받는 피해 감소/재생/넉백 저항만), 이동기(이동 속도), 회복 스킬. 이미 가진 것의 강화는 그대로
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards")
	bool bExcludeNonWeaponPassiveSkills = true;

	/**
	 * 보이는 연출이 피격 FX 뿐인 공격 무기(시전 FX/대상 FX/투사체 꼬리/범위 FX/장판 없음, FSurvivorWeaponDefinition::HasOnlyHitFx)는
	 * 새로 얻기·시작 무기 후보에서 뺀다 (발동해도 플레이어 쪽에 아무것도 안 보여서). 이미 가진 것의 강화는 그대로
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards")
	bool bExcludeAttacksWithOnlyHitFx = true;

	/** 보상 후보(새로 얻기·시작 무기)에서 빼는 무기/패시브 Id. 기본값: 없음 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards")
	TArray<FName> ExcludedRewardIds;

	/** 비어 있지 않으면 버프 스킬(Kind = Buff)은 이 목록에 있는 것만 보상 후보(새로 얻기)에 나온다. 기본값: 비어 있음 (데이터 전부) */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards")
	TArray<FName> OfferedBuffIds;

	/** 비어 있지 않으면 공격 무기는 이 목록에 있는 것만 보상 후보(새로 얻기·시작 무기)에 나온다. 기본값: 비어 있음 (데이터 전부) */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards")
	TArray<FName> OfferedAttackIds;

	/** 비어 있지 않으면 계열 패시브(공용 패시브 제외)는 이 목록에 있는 것만 보상 후보(새로 얻기)에 나온다. 기본값: 비어 있음 (데이터 전부) */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards")
	TArray<FName> OfferedPassiveIds;

	/** 등급별 표시 이름/색과 '새로 얻기' 선택지 등장 가중치 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (TitleProperty = "Grade"))
	TArray<FSurvivorGradeInfo> Grades;

	/** Grades 에 없는 등급의 가중치 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (ClampMin = "0.0"))
	float UnknownGradeWeight = 10.f;

	/** 시작 무기가 없는 캐릭터는 게임 시작 때 공격 무기 중에서 하나를 고른다 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards")
	bool bOfferStartingWeaponChoice = true;

	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (ClampMin = "1", ClampMax = "4"))
	int32 StartingWeaponChoiceCount = 3;

	/** 더 받을 보상이 없을 때 나오는 회복 카드의 회복량 (최대 체력 비율) */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FallbackHealRatio = 0.3f;

	/** 무기 레벨 2, 3, ... 이 될 때 붙는 보너스 ([0] = 레벨 2). 모자라면 보너스 없이 레벨만 오른다 */
	UPROPERTY(Config, EditAnywhere, Category = "Rewards")
	TArray<FSurvivorWeaponLevelBonus> WeaponLevelBonuses;

	// --- 공격 무기 환산 ---
	/** 쿨타임 = 데이터 쿨타임 × CooldownScale (MinCooldown ~ MaxCooldown), 그 뒤 레벨 보너스와 공격 속도 적용 */
	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.01"))
	float CooldownScale = 0.3f;

	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.05", Units = "s"))
	float MinCooldown = 0.8f;

	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.05", Units = "s"))
	float MaxCooldown = 6.f;

	/** 발동 사거리(적을 찾는 거리) = 데이터 사거리 (MinAcquireRange ~ MaxAcquireRange) × AcquireRangeScale */
	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0", Units = "cm"))
	float MinAcquireRange = 900.f;

	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxAcquireRange = 1800.f;

	/** 발동 사거리 배율 (MinAcquireRange ~ MaxAcquireRange 로 자른 뒤 곱한다). 범위 공격 반경 / 장판 크기는 바뀌지 않는다 */
	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0"))
	float AcquireRangeScale = 1.5f;

	/** 가장 먼 발동 사거리 (MaxAcquireRange × AcquireRangeScale) */
	float GetMaxAcquireRange() const { return MaxAcquireRange * AcquireRangeScale; }

	/** 범위 공격 반경 = 데이터 범위 × AreaRangeScale (MinAreaRadius ~ MaxAreaRadius), 그 뒤 레벨 보너스 */
	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0"))
	float AreaRangeScale = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0", Units = "cm"))
	float MinAreaRadius = 150.f;

	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxAreaRadius = 600.f;

	/** 피해 배율(DamagePermil)이 0 인 공격 무기에 쓰는 배율 (‰) */
	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0"))
	float DefaultDamagePermil = 1200.f;

	/** 고정 추가 피해(DamageAdd)에 곱하는 수 */
	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0"))
	float FlatDamageScale = 0.1f;

	/** 한 번에 때리는 대상/투사체 수 상한 */
	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "1"))
	int32 MaxTargetsLimit = 15;

	/** 쿨타임이 끝났는데 근처에 적이 없으면 이 시간 뒤 다시 확인 */
	UPROPERTY(Config, EditAnywhere, Category = "Attack", meta = (ClampMin = "0.05", Units = "s"))
	float RetryDelay = 0.2f;

	// --- 투사체 ---
	/** 데이터에 투사체 속도가 없을 때 (cm/s) */
	UPROPERTY(Config, EditAnywhere, Category = "Projectile", meta = (ClampMin = "100.0"))
	float DefaultProjectileSpeed = 2500.f;

	UPROPERTY(Config, EditAnywhere, Category = "Projectile", meta = (ClampMin = "100.0"))
	float MinProjectileSpeed = 1200.f;

	/** 투사체 판정 반경 (적 캡슐 반경에 더함) */
	UPROPERTY(Config, EditAnywhere, Category = "Projectile", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileHitRadius = 40.f;

	/** 이 거리를 날아가도 못 맞히면 사라진다 */
	UPROPERTY(Config, EditAnywhere, Category = "Projectile", meta = (ClampMin = "100.0", Units = "cm"))
	float ProjectileMaxDistance = 2500.f;

	/** 목표를 따라 꺾는 속도 (도/초, 0 = 직선) */
	UPROPERTY(Config, EditAnywhere, Category = "Projectile", meta = (ClampMin = "0.0"))
	float ProjectileHomingRate = 540.f;

	/** 대상보다 투사체가 많을 때 퍼지는 각도 (도) */
	UPROPERTY(Config, EditAnywhere, Category = "Projectile", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float ProjectileSpreadAngle = 12.f;

	// --- 시전 연출 (데이터의 Cast 시각표) ---
	/**
	 * 공격 무기의 시전 FX/사운드(발밑/주변, 대상 FX)를 재생하고, 실제 공격은 Launch 시각에 나간다.
	 * 끄면 예전처럼 바로 공격한다 (시전 FX 없음)
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Cast")
	bool bPlayCastEffects = true;

	/** 시전 시작 → 공격(Launch)이 이보다 길면 연출 시각표 전체를 이 길이에 맞춰 줄인다 (0 = 바로 공격, 연출만 재생) */
	UPROPERTY(Config, EditAnywhere, Category = "Cast", meta = (ClampMin = "0.0", Units = "s"))
	float MaxCastDelay = 0.8f;

	UPROPERTY(Config, EditAnywhere, Category = "Cast", meta = (ClampMin = "0.0"))
	float CastSoundVolume = 0.7f;

	/** 대상 FX 를 한 번 공격에 이만큼까지 */
	UPROPERTY(Config, EditAnywhere, Category = "Cast", meta = (ClampMin = "1"))
	int32 MaxTargetEffects = 8;

	// --- 장판 ---
	/** 장판 틱 피해 = 공격력 × 데이터 틱 피해(‰) × FieldDamageScale × 레벨 보너스 × 피해 보너스 */
	UPROPERTY(Config, EditAnywhere, Category = "Field", meta = (ClampMin = "0.0"))
	float FieldDamageScale = 1.f;

	/** 장판 크기 = 데이터 범위 × FieldRangeScale × (1 + 레벨 보너스의 범위 증가) */
	UPROPERTY(Config, EditAnywhere, Category = "Field", meta = (ClampMin = "0.1"))
	float FieldRangeScale = 1.f;

	/** 장판 지속 시간 = 데이터 LifeTimeMs × FieldDurationScale */
	UPROPERTY(Config, EditAnywhere, Category = "Field", meta = (ClampMin = "0.1"))
	float FieldDurationScale = 1.f;

	/** 틱 하나에 맞히는 최대 적 수 (데이터 최대 대상 수와 작은 쪽) */
	UPROPERTY(Config, EditAnywhere, Category = "Field", meta = (ClampMin = "1"))
	int32 MaxFieldTargetsPerTick = 40;

	/** 틱 하나에 보여줄 타격 FX 수 */
	UPROPERTY(Config, EditAnywhere, Category = "Field", meta = (ClampMin = "0"))
	int32 MaxFieldHitEffectsPerTick = 6;

	/** 장판이 끝난 뒤 FX 가 사라지는 시간 */
	UPROPERTY(Config, EditAnywhere, Category = "Field", meta = (ClampMin = "0.0", Units = "s"))
	float FieldFadeOutTime = 1.5f;

	// --- 넉백 ---
	/** WeaponTypes 에 없는 계열의 기본 넉백 거리 (cm) */
	UPROPERTY(Config, EditAnywhere, Category = "Knockback", meta = (ClampMin = "0.0", Units = "cm"))
	float DefaultKnockback = 50.f;

	/**
	 * 무기가 적에게 거는 상태이상(CrowdControls 이름) → 넉백 배율. 여러 개면 가장 큰 값.
	 * 예: FallDown(넘어뜨리기)/Floating(띄우기) 2배, Stun 1.5배
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Knockback")
	TMap<FString, float> CrowdControlKnockbackScale;

	/** 돌진/도약 공격(데이터 Leap)의 넉백 배율. 상태이상 배율과 비교해 큰 쪽 */
	UPROPERTY(Config, EditAnywhere, Category = "Knockback", meta = (ClampMin = "0.0"))
	float LeapKnockbackScale = 1.5f;

	/** 무기 Id(예: A_OneHandSword_1) → 넉백 거리 (cm). 있으면 위 계산 대신 이 값 */
	UPROPERTY(Config, EditAnywhere, Category = "Knockback")
	TMap<FName, float> KnockbackOverrides;

	// --- 버프/오라/회복 무기 ---
	/** 버프/회복 쿨타임 = 데이터 쿨타임 × BuffCooldownScale (BuffMinCooldown ~ BuffMaxCooldown) */
	UPROPERTY(Config, EditAnywhere, Category = "Buff", meta = (ClampMin = "0.0"))
	float BuffCooldownScale = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Buff", meta = (ClampMin = "0.1", Units = "s"))
	float BuffMinCooldown = 8.f;

	UPROPERTY(Config, EditAnywhere, Category = "Buff", meta = (ClampMin = "0.1", Units = "s"))
	float BuffMaxCooldown = 20.f;

	/** 버프 지속 시간 (레벨 보너스 ExtraCount 하나당 +20%) */
	UPROPERTY(Config, EditAnywhere, Category = "Buff", meta = (ClampMin = "0.1", Units = "s"))
	float BuffDuration = 6.f;

	/** 버프 효과 = 매핑된 스탯 × BuffPotency × 레벨 보너스 */
	UPROPERTY(Config, EditAnywhere, Category = "Buff", meta = (ClampMin = "0.0"))
	float BuffPotency = 1.f;

	/** 오라(상시) 효과 = 매핑된 스탯 × AuraPotency × 레벨 보너스 */
	UPROPERTY(Config, EditAnywhere, Category = "Buff", meta = (ClampMin = "0.0"))
	float AuraPotency = 0.5f;

	/** 매핑되는 스탯이 없는 버프/오라 무기의 효과 */
	UPROPERTY(Config, EditAnywhere, Category = "Buff")
	FSurvivorStatModifier FallbackBuffModifier;

	/** 회복 무기: 최대 체력의 HealRatio + 레벨당 HealRatioPerLevel 회복 (레벨 보너스의 효과 증가도 곱함) */
	UPROPERTY(Config, EditAnywhere, Category = "Buff", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HealRatio = 0.08f;

	UPROPERTY(Config, EditAnywhere, Category = "Buff", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HealRatioPerLevel = 0.01f;

	// --- 패시브 ---
	/**
	 * (선택) 데이터의 스탯 보정 이름 -> 서바이버 스탯 매핑 (패시브: 값 × 레벨, 버프/오라: 위 배율).
	 * 기본은 비어 있다: 데이터가 서바이버 스탯 이름을 그대로 쓴다 ("AttackSpeed", 끝에 % 면 퍼센트 "MoveSpeed%")
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Passive", meta = (TitleProperty = "Name"))
	TArray<FSurvivorStatMapping> StatMappings;

	/**
	 * true 면 패시브 칸 효과(패시브 스탯, 버프/오라 효과) 중 WeaponTypeStats 에 있는 무기 스탯은 그 패시브와 같은 묶음(WeaponGroups)의
	 * 계열 무기에만 붙는다 (예: 활 패시브의 공격력은 활/총 무기에만, 묶음에 없는 계열은 그 계열만).
	 * 나머지 스탯(체력/방어/회피/재생/이동 속도/넉백 저항 등)은 캐릭터 공용
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Passive")
	bool bPassiveWeaponStatsMatchType = true;

	/** 계열 제한을 받는 무기 스탯 (C++ 기본값: Attack, DamageBonus, AttackSpeed, CritChance, CritDamage, KnockbackPower, ExtraCount) */
	UPROPERTY(Config, EditAnywhere, Category = "Passive", meta = (EditCondition = "bPassiveWeaponStatsMatchType"))
	TArray<FName> WeaponTypeStats;

	/** 패시브 칸 스탯 효과 배율: 패시브 스탯, 버프/오라 효과 (공용 스탯 포함, 회복 스킬의 회복량은 제외) */
	UPROPERTY(Config, EditAnywhere, Category = "Passive", meta = (ClampMin = "0.0"))
	float PassiveEffectScale = 1.3f;

	/**
	 * true 면 데이터(JSON) 패시브 중 무기 스탯(WeaponTypeStats)이 하나도 없이 공용 스탯(체력/방어/회피/재생/넉백 저항 등)만 있는 것은
	 * 빼고 CommonPassives 로 대신한다 (스탯마다 하나). 무기 스탯이 섞인 패시브는 그대로
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Passive")
	bool bMergeCommonPassives = true;

	/**
	 * 공용 패시브 (C++ 기본값, 레벨마다: 최대 체력 10 / 방어력 3 / 회피 3% / 체력 재생 0.2 / 넉백 저항 5% / 투사체·대상 수 1, 모두 고급).
	 * 공용 패시브는 무기와 상관없이 모든 무기/캐릭터에 붙는다
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Passive", meta = (TitleProperty = "Id", EditCondition = "bMergeCommonPassives"))
	TArray<FSurvivorCommonPassive> CommonPassives;

	/** 공용 패시브에도 PassiveEffectScale 을 곱한다 (기본 끔: CommonPassives 의 값 그대로) */
	UPROPERTY(Config, EditAnywhere, Category = "Passive", meta = (EditCondition = "bMergeCommonPassives"))
	bool bScaleCommonPassives = false;

	/** 공용 패시브의 계열 이름 (표시 이름/색은 WeaponTypes 에서. 이 계열의 무기 스탯 보너스는 모든 무기에 붙는다) */
	UPROPERTY(Config, EditAnywhere, Category = "Passive")
	FName CommonPassiveType = TEXT("Common");

	/**
	 * 무기 계열 묶음 (C++ 기본값: 한손 무기 = 한손검/단검/곡도, 양손 무기 = 양손검/양손 둔기 (패시브 ×1.2),
	 * 원거리 무기 = 활/총 (패시브 ×1.2), 마법 무기 = 지팡이/마법서/정령석). 패시브 칸 효과의 무기 스탯이 묶음 전체에 붙는다
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Passive", meta = (TitleProperty = "Group", EditCondition = "bPassiveWeaponStatsMatchType"))
	TArray<FSurvivorWeaponGroupInfo> WeaponGroups;

	// --- 표시/효과 ---
	UPROPERTY(Config, EditAnywhere, Category = "Display", meta = (TitleProperty = "Type"))
	TArray<FSurvivorWeaponTypeInfo> WeaponTypes;

	/** 보상 카드에 무기 설명을 작게 보여준다 */
	UPROPERTY(Config, EditAnywhere, Category = "Display")
	bool bShowWeaponDescription = true;

	/** 패시브 카드에 데이터 설명을 보여준다 (효과 수치를 따로 보여 주므로 기본은 끔) */
	UPROPERTY(Config, EditAnywhere, Category = "Display")
	bool bShowPassiveDescription = false;

	UPROPERTY(Config, EditAnywhere, Category = "Display", meta = (ClampMin = "0.0"))
	float HitSoundVolume = 0.6f;

	/** 같은 무기의 타격음 최소 간격 (초) */
	UPROPERTY(Config, EditAnywhere, Category = "Display", meta = (ClampMin = "0.0", Units = "s"))
	float MinHitSoundInterval = 0.1f;

	const FSurvivorWeaponTypeInfo* FindWeaponType(FName Type) const;

	/** 계열 제한을 받는 무기 스탯인지 (bPassiveWeaponStatsMatchType 이 꺼져 있으면 항상 false) */
	bool IsWeaponTypeStat(FName StatId) const;

	/**
	 * 계열 SourceWeaponType 의 패시브 칸 효과가 StatId 를 올릴 때 붙을 범위 = 그 계열의 묶음 이름 (묶음에 없으면 계열 이름).
	 * 공용 스탯이거나 공용 패시브면 None = 캐릭터 전체
	 */
	FName GetPassiveBonusWeaponType(FName StatId, FName SourceWeaponType) const;

	/** 이름이 Group 인 묶음 */
	const FSurvivorWeaponGroupInfo* FindWeaponGroup(FName Group) const;
	/** 계열 Type 이 들어 있는 묶음 (없으면 nullptr) */
	const FSurvivorWeaponGroupInfo* FindGroupOfWeaponType(FName Type) const;
	/**
	 * 계열 무기 스탯 보너스의 범위: 계열이면 그 묶음 이름 (묶음에 없으면 계열 그대로), 묶음 이름이면 그대로, None 은 None.
	 * USurvivorStatComponent 가 보너스의 범위(Modifier.WeaponType)와 무기 계열을 이것으로 맞춘다
	 */
	FName GetWeaponStatScope(FName TypeOrGroup) const;
	/** 범위 표시 이름: 묶음이면 DisplayName (예: "한손 무기"), 계열이면 계열 이름 */
	FText GetWeaponScopeName(FName Scope) const;
	/** 범위에 드는 계열 이름들 (예: "한손검·단검·곡도"), 계열이면 계열 이름 */
	FText GetWeaponScopeTypesText(FName Scope) const;
	/** 계열 Type 패시브의 효과 배율 = PassiveEffectScale × 묶음 PassiveEffectScale (공용 패시브는 묶음 배율 없음) */
	float GetPassiveEffectScale(FName Type) const;

	/** 스탯 보정들이 서바이버 스탯으로는 공용 스탯만 올리는지 (매핑되는 스탯이 하나 이상, 그중 WeaponTypeStats 는 없음) */
	bool HasOnlyCommonStats(const TArray<FSurvivorSkillStatMod>& StatMods) const;

	/**
	 * 데이터의 스탯 보정 이름 -> 서바이버 스탯. StatMappings 에 있으면 그 매핑, 없으면 서바이버 스탯 이름 그대로
	 * ("AttackSpeed" = 더하기, "MoveSpeed%" = 퍼센트, 배율 1). 모르는 이름이면 false
	 */
	bool ResolveStatMod(const FString& Category, FName& OutStatId, ESurvivorStatModifierOp& OutOp, float& OutScale) const;
	FText GetWeaponTypeName(FName Type) const;
	FLinearColor GetWeaponTypeColor(FName Type) const;

	const FSurvivorGradeInfo* FindGrade(FName Grade) const;
	float GetGradeWeight(FName Grade) const;
	/** 등급별 배율 (Grades 에 없으면 1) */
	float GetGradePowerScale(FName Grade) const;
	float GetGradeAreaScale(FName Grade) const;
	float GetGradeFxScale(FName Grade) const;
	/** 표시 이름 (없으면 빈 텍스트) */
	FText GetGradeName(FName Grade) const;
	FLinearColor GetGradeColor(FName Grade) const;

	/** 무기 고유 넉백 거리 (cm, 플레이어 넉백 강도/몬스터 저항 적용 전). 공격 무기가 아니면 0 */
	float GetWeaponKnockback(const FSurvivorWeaponDefinition& Definition) const;

	/** 레벨 2 ~ Level 의 보너스 합 */
	FSurvivorWeaponLevelBonus GetAccumulatedLevelBonus(int32 Level) const;

	/** 레벨 Level 이 될 때의 보너스 (없으면 0) */
	FSurvivorWeaponLevelBonus GetLevelBonus(int32 Level) const;
};
