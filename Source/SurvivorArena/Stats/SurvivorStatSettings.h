// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/SoftObjectPtr.h"
#include "SurvivorStatSettings.generated.h"

class UAnimSequence;
class UMaterialInterface;
class USkeletalMesh;
class UStaticMesh;

/**
 * 코드에서 쓰는 스탯 이름. 새 스탯을 추가하려면:
 *   1) [프로젝트 세팅 > 게임 > Survivor Stats] 의 Stat Definitions 에 항목 추가 (이름/기본값/최소/최대)
 *   2) 캐릭터별 값은 Characters 의 Stats 에 같은 이름으로 넣는다 (없으면 기본값)
 *   3) 게임 코드에서 효과를 내려면 여기 이름을 하나 추가하고 USurvivorStatComponent::GetStat() 으로 읽는다
 */
namespace SurvivorStats
{
	/** 최대 체력 */
	inline FName MaxHealth()	{ static const FName Name(TEXT("MaxHealth")); return Name; }
	/** 방어력: 받는 피해에서 그대로 뺀다 (최소 피해는 MinimumDamage) */
	inline FName Defense()		{ static const FName Name(TEXT("Defense")); return Name; }
	/** 이동 속도 (cm/s) */
	inline FName MoveSpeed()	{ static const FName Name(TEXT("MoveSpeed")); return Name; }
	/** 경험치 획득 배율 (1.0 = 100%) */
	inline FName ExpGain()		{ static const FName Name(TEXT("ExpGain")); return Name; }
	/** 초당 체력 재생 */
	inline FName HealthRegen()	{ static const FName Name(TEXT("HealthRegen")); return Name; }
	/** 공격력: 무기 피해 = 공격력 × 무기 피해 배율(‰, SurvivorSkills.json 의 DamagePermil) */
	inline FName Attack()		{ static const FName Name(TEXT("Attack")); return Name; }
	/** 피해 증가 (0.1 = +10%, 모든 무기) */
	inline FName DamageBonus()	{ static const FName Name(TEXT("DamageBonus")); return Name; }
	/** 공격 속도 (0.1 = +10%): 공격 무기 쿨타임 ÷ (1 + 공격 속도) */
	inline FName AttackSpeed()	{ static const FName Name(TEXT("AttackSpeed")); return Name; }
	/** 치명타 확률 (0.05 = 5%) */
	inline FName CritChance()	{ static const FName Name(TEXT("CritChance")); return Name; }
	/** 치명타 추가 피해 (0.5 = 치명타 시 150%) */
	inline FName CritDamage()	{ static const FName Name(TEXT("CritDamage")); return Name; }
	/** 받는 피해 감소 (0.1 = 10%, 방어력보다 먼저 적용) */
	inline FName DamageReduction() { static const FName Name(TEXT("DamageReduction")); return Name; }
	/** 회피 확률 (0.1 = 10%): 피해를 아예 받지 않는다 */
	inline FName Dodge()		{ static const FName Name(TEXT("Dodge")); return Name; }
	/** 넉백 강도 (0.2 = +20%): 내 공격의 넉백 거리 × (1 + 넉백 강도) */
	inline FName KnockbackPower() { static const FName Name(TEXT("KnockbackPower")); return Name; }
	/** 넉백 저항 (0.3 = 30%): 받는 넉백 거리 × (1 - 넉백 저항), 1 이면 밀리지 않는다 */
	inline FName KnockbackResistance() { static const FName Name(TEXT("KnockbackResistance")); return Name; }
	/** 투사체·대상 수 (+1 = 공격 무기마다 투사체 하나 더 / 투사체가 아닌 무기는 공격 대상 하나 더). 소수는 버림 */
	inline FName ExtraCount()	{ static const FName Name(TEXT("ExtraCount")); return Name; }
	/** 쿨타임 감소 (0.1 = 10%): 공격 무기·버프·회복 스킬 쿨타임 × (1 - 쿨타임 감소). 공격 속도와 따로 곱한다 */
	inline FName CooldownReduction() { static const FName Name(TEXT("CooldownReduction")); return Name; }
	/** 범위 증가 (0.1 = +10%): 공격 무기의 범위 공격 반경·폭발 반경 × (1 + 범위 증가), 장판 크기도 같은 배율 */
	inline FName AreaSize()	{ static const FName Name(TEXT("AreaSize")); return Name; }

	/** 무기 계열별 피해 증가 스탯 이름: WeaponDamage.<계열> (예: WeaponDamage.Bow) */
	inline FName WeaponDamage(FName WeaponType)
	{
		static TMap<FName, FName> Cache; // 게임 스레드에서만 쓴다
		if (const FName* Found = Cache.Find(WeaponType))
		{
			return *Found;
		}
		const FName StatName(*FString::Printf(TEXT("WeaponDamage.%s"), *WeaponType.ToString()));
		Cache.Add(WeaponType, StatName);
		return StatName;
	}
}

/** 스탯 한 종류의 정의 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorStatDefinition
{
	GENERATED_BODY()

	/** 코드/캐릭터 데이터에서 쓰는 이름 (예: MaxHealth) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	FName Id;

	/** UI 표시 이름 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	FText DisplayName;

	/** 캐릭터 데이터에 값이 없을 때 쓰는 값 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	float DefaultValue = 0.f;

	/** 최종값(보너스 적용 후)의 최소값 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	float MinValue = 0.f;

	/** true 면 최종값을 MaxValue 이하로 제한 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	bool bHasMaxValue = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat", meta = (EditCondition = "bHasMaxValue"))
	float MaxValue = 0.f;

	/** UI 에 비율(%)로 표시하는 스탯 (0.1 -> 10%) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	bool bDisplayAsPercent = false;

	float Clamp(float Value) const
	{
		Value = FMath::Max(Value, MinValue);
		return bHasMaxValue ? FMath::Min(Value, MaxValue) : Value;
	}
};

/** 캐릭터 메시의 소켓/본에 붙이는 소품 (무기, 방패 등). 무기가 메시에 들어 있는 모델은 쓰지 않는다 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorCharacterEquip
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** 붙일 소켓 또는 본 이름 (예: KayKit 의 handslot_r / handslot_l) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip")
	FName Socket;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip", meta = (ClampMin = "0.01"))
	float Scale = 1.f;
};

/**
 * 플레이 가능한 캐릭터 한 명: 선택 화면 표시, 시작 스탯, 시작 무기, 모델.
 * 선택 화면(USurvivorCharacterSelectWidget)에 목록 순서대로 나온다. 고른 캐릭터는 USurvivorCharacterSelection 에 남는다
 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorCharacterDefinition
{
	GENERATED_BODY()

	/** 코드/설정에서 쓰는 이름 (예: Knight) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	FText DisplayName;

	/** 선택 화면에서 이름 아래 한 줄 (예: 근접 · 균형). 무기는 시작 무기 아이콘으로 따로 보여준다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	FText Subtitle;

	/** 선택 화면 설명 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character", meta = (MultiLine = "true"))
	FText Description;

	/** 선택 화면 그림 (Texture2D 또는 PaperSprite, 세로 260x400 비율). 아트 스타일 파일이 정한다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character", meta = (AllowedClasses = "Texture2D,PaperSprite"))
	FSoftObjectPath Portrait;

	/** 스탯 이름 → 시작 값. 없는 스탯은 Stat Definitions 의 기본값 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	TMap<FName, float> Stats;

	/** 시작할 때 들고 있는 무기 (SurvivorSkills.json 의 Id, 예: A_OneHandSword_1). 비어 있으면 게임 시작 때 시작 무기를 고른다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	TArray<FName> StartingWeapons;

	// --- 모델: 아트 스타일 파일(Content/Data/ArtSets/<스타일>.json)이 채운다. Mesh 가 비어 있으면 ASurvivorCharacter 설정값 ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** 칸 순서대로 덮어쓸 머티리얼. 비워둔 칸은 메시 기본 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TArray<TSoftObjectPtr<UMaterialInterface>> Materials;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model", meta = (ClampMin = "0.01"))
	float MeshScale = 1.f;

	/** 메시를 캡슐 바닥에서 올리는 높이 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	float ModelHeightOffset = 0.f;

	/** 메시 앞 방향 보정 (도). 메시는 +Y 를 앞으로 보고 -90° 돌려 붙는다 (UE 마네킹과 같음). 다른 쪽을 보는 메시만 (-Y 면 180, +X 면 90) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	float MeshYawOffset = 0.f;

	/** 메시에 붙이는 무기 등 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TArray<FSurvivorCharacterEquip> Equipment;

	/** 이동 애니메이션. 비우면 ASurvivorCharacter 설정값 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TSoftObjectPtr<UAnimSequence> IdleAnim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TSoftObjectPtr<UAnimSequence> WalkAnim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TSoftObjectPtr<UAnimSequence> RunAnim;

	/** 쓰러질 때 (마지막 프레임 유지). AnimSequence 여야 한다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TSoftObjectPtr<UAnimSequence> DeathAnim;

	/** 걷기/달리기 애니메이션 1배속 기준 이동 속도 (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	float WalkAnimSpeed = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	float RunAnimSpeed = 500.f;

	/** 시작 스탯 값: Stats 에 있으면 그 값, 없으면 정의 기본값 (정의의 최소/최대로 제한) */
	float GetStartingStat(FName StatId) const;
};

/**
 * 스탯 종류와 캐릭터별 시작 스탯. 에디터의 [프로젝트 세팅 > 게임 > Survivor Stats] 에서 바꿀 수 있다.
 * (기본값은 C++ 에 들어 있고, 프로젝트 세팅에서 바꾸면 DefaultGame.ini 에 저장된다)
 *
 * 최종 스탯 = (캐릭터 값 + 더하기 보너스 합) × (1 + 비율 보너스 합), 그 뒤 최소/최대로 제한.
 * 보너스는 레벨업 보상/아이템 등에서 USurvivorStatComponent::AddModifier 로 붙인다.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Survivor Stats"))
class SURVIVORARENA_API USurvivorStatSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USurvivorStatSettings();

	static const USurvivorStatSettings* Get() { return GetDefault<USurvivorStatSettings>(); }

	/** 스탯 종류 */
	UPROPERTY(Config, EditAnywhere, Category = "Stats", meta = (TitleProperty = "Id"))
	TArray<FSurvivorStatDefinition> StatDefinitions;

	/** 플레이 가능한 캐릭터 (선택 화면에 이 순서대로). C++ 기본값: 무기 계열마다 한 명씩 10명 */
	UPROPERTY(Config, EditAnywhere, Category = "Characters", meta = (TitleProperty = "Id"))
	TArray<FSurvivorCharacterDefinition> Characters;

	/** 캐릭터를 따로 고르지 않았을 때 쓰는 캐릭터 (타이틀을 거치지 않고 게임 맵을 바로 열 때) */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FName DefaultCharacterId = TEXT("Knight");

	/** 방어력을 빼고 남는 피해의 최소값 (방어력이 아무리 높아도 이만큼은 들어간다) */
	UPROPERTY(Config, EditAnywhere, Category = "Combat", meta = (ClampMin = "0.0"))
	float MinimumDamage = 1.f;

	/** 넉백 거리 상한 (cm, 플레이어/몬스터 공통, 0 = 제한 없음). 넉백 공식은 SurvivorKnockback.h */
	UPROPERTY(Config, EditAnywhere, Category = "Combat", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxKnockbackDistance = 800.f;

	const FSurvivorStatDefinition* FindStat(FName StatId) const;
	const FSurvivorCharacterDefinition* FindCharacter(FName CharacterId) const;

	/** 스탯 표시 이름 (정의가 없으면 이름 그대로) */
	FText GetStatDisplayName(FName StatId) const;

	/** 스탯 값 표시: 비율 스탯은 "12.5%", 나머지는 "26" / "0.25" (소수 둘째 자리까지) */
	FText FormatStatValue(FName StatId, float Value) const;
};
