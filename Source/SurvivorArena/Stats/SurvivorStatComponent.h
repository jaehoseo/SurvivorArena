// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SurvivorStatComponent.generated.h"

class USurvivorStatComponent;

/** 보너스를 스탯에 적용하는 방식 */
UENUM(BlueprintType)
enum class ESurvivorStatModifierOp : uint8
{
	/** 기본값에 더한다 (예: 체력 +20) */
	Add,
	/** 비율로 늘린다. 0.1 = +10% (같은 스탯의 비율 보너스끼리는 더한 뒤 한 번에 곱한다) */
	Percent,
};

/** 스탯 보너스 하나 (레벨업 보상, 아이템, 버프 등) */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorStatModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
	FName StatId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
	ESurvivorStatModifierOp Op = ESurvivorStatModifierOp::Add;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
	float Value = 0.f;

	/** 어디서 온 보너스인지 (이 이름으로 한 번에 떼어낼 수 있다. 예: Item_Boots) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
	FName Source;

	/**
	 * None = 캐릭터 전체. 무기 계열 이름(예: Bow) 또는 계열 묶음 이름(예: RangedGroup, USurvivorWeaponSettings::WeaponGroups)이면
	 * 그 묶음 계열 무기에만 붙는 보너스 (패시브 칸의 무기 스탯): GetStat 에는 들어가지 않고 GetWeaponStat(스탯, 묶음 안 계열) 에만 더해진다
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
	FName WeaponType;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FSurvivorStatChangedSignature, USurvivorStatComponent*, StatComponent, FName, StatId, float, NewValue, float, OldValue);

/**
 * 캐릭터 스탯. (ASurvivorCharacter 에 붙어 있음)
 * - InitializeForCharacter(): 프로젝트 세팅 > 게임 > Survivor Stats 의 캐릭터 시작 값으로 초기화
 * - GetStat(): 최종값 = (기본값 + 더하기 보너스) × (1 + 비율 보너스), 스탯 정의의 최소/최대로 제한
 * - GetWeaponStat(스탯, 계열): 그 계열 무기가 쓰는 값 = 위 식에 그 계열(이 든 묶음)에만 붙은 보너스(Modifier.WeaponType)까지 더한 값
 * - 보너스: AddModifier / RemoveModifiersFromSource
 * - OnStatChanged: 최종값이 바뀔 때마다 (이동 속도 반영, 체력 갱신 등)
 * - 콘솔(테스트용): Survivor.Stats (전체 출력), Survivor.SetStat <이름> <기본값>
 */
UCLASS(ClassGroup = (Survivor), meta = (BlueprintSpawnableComponent))
class SURVIVORARENA_API USurvivorStatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USurvivorStatComponent();

	/** 캐릭터 시작 스탯으로 초기화 (보너스는 모두 지운다). None 이면 기본 캐릭터 */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Stats")
	void InitializeForCharacter(FName InCharacterId);

	/** 최종 스탯 값 (캐릭터 전체 보너스만). 정의에 없는 이름이면 0 */
	UFUNCTION(BlueprintPure, Category = "Survivor|Stats")
	float GetStat(FName StatId) const;

	/**
	 * 계열 WeaponType 무기가 쓰는 스탯 값: 캐릭터 전체 보너스 + 그 계열이 든 묶음(WeaponGroups)에 붙은 보너스 (같은 식, 같은 최소/최대).
	 * WeaponType 에 묶음 이름을 줘도 된다. None 이면 GetStat 과 같다
	 */
	UFUNCTION(BlueprintPure, Category = "Survivor|Stats")
	float GetWeaponStat(FName StatId, FName WeaponType) const;

	/** 계열(묶음)에만 붙은 보너스가 하나라도 있는 범위들 (붙은 순서, USurvivorWeaponSettings::GetWeaponStatScope 기준) */
	TArray<FName> GetWeaponTypesWithBonuses() const;

	/** 보너스 적용 전 값 */
	UFUNCTION(BlueprintPure, Category = "Survivor|Stats")
	float GetBaseStat(FName StatId) const;

	/** 기본값 바꾸기 (영구 성장 등) */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Stats")
	void SetBaseStat(FName StatId, float Value);

	UFUNCTION(BlueprintCallable, Category = "Survivor|Stats")
	void AddModifier(const FSurvivorStatModifier& Modifier);

	/** Source 가 같은 보너스를 모두 뗀다. 뗀 개수를 돌려준다 */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Stats")
	int32 RemoveModifiersFromSource(FName Source);

	/**
	 * Source 의 보너스를 NewModifiers 로 바꾼다 (각 보너스의 Source 는 Source 로 채운다).
	 * 떼고 붙이기를 한 번에 계산하므로 레벨업처럼 값만 바뀌는 경우 OnStatChanged 가 바뀐 만큼만 한 번 온다
	 * (최대 체력이 중간에 줄었다 늘며 체력이 회복되는 일이 없다).
	 */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Stats")
	void ReplaceModifiersFromSource(FName Source, const TArray<FSurvivorStatModifier>& NewModifiers);

	UFUNCTION(BlueprintPure, Category = "Survivor|Stats")
	FName GetCharacterId() const { return CharacterId; }

	/** 모든 스탯 (정의 순서대로) */
	UFUNCTION(BlueprintPure, Category = "Survivor|Stats")
	TArray<FName> GetStatIds() const;

	/**
	 * Source 의 보너스를 NewModifiers 로 바꿨다고 쳤을 때의 최종값 (실제로는 바꾸지 않는다).
	 * 레벨업 카드에서 "공격력 10 → 14" 처럼 고른 뒤의 값을 보여줄 때 쓴다.
	 */
	float PreviewStat(FName StatId, FName Source, const TArray<FSurvivorStatModifier>& NewModifiers) const;

	/** PreviewStat 의 계열 버전 (GetWeaponStat 기준. NewModifiers 중 다른 계열 보너스는 빠진다) */
	float PreviewWeaponStat(FName StatId, FName WeaponType, FName Source, const TArray<FSurvivorStatModifier>& NewModifiers) const;

	UPROPERTY(BlueprintAssignable, Category = "Survivor|Stats")
	FSurvivorStatChangedSignature OnStatChanged;

	/** 플레이어 0 의 폰에서 찾는다 (콘솔 명령용) */
	static USurvivorStatComponent* FindForLocalPlayer(const UObject* WorldContextObject);

	/** 모든 스탯을 한 줄씩 로그로 */
	void LogStats() const;

private:
	void EnsureInitialized();

	/** 최종값을 다시 계산하고, 바뀐 스탯마다 OnStatChanged */
	void RecalculateStats();
	float CalculateStat(FName StatId) const;

	/**
	 * ExcludeSource 의 보너스는 빼고 ExtraModifiers 를 더해서 계산.
	 * 캐릭터 전체 보너스(WeaponType None) + 범위(묶음)가 WeaponType 과 같은 보너스만 센다 (WeaponType 이 None 이면 전체 보너스만).
	 * WeaponType 은 범위(GetWeaponStatScope)로 바꾼 값이어야 한다
	 */
	float CalculateStatWith(FName StatId, FName WeaponType, FName ExcludeSource, const TArray<FSurvivorStatModifier>* ExtraModifiers) const;

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Stats")
	FName CharacterId;

	/** 캐릭터 시작 값 (+ SetBaseStat 으로 바꾼 값) */
	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Stats")
	TMap<FName, float> BaseStats;

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Stats")
	TArray<FSurvivorStatModifier> Modifiers;

	/** 계산된 최종값 */
	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Stats")
	TMap<FName, float> FinalStats;

	/** GetWeaponStat 캐시: 범위(묶음) → 스탯 → 값 (보너스가 바뀌면 비운다) */
	mutable TMap<FName, TMap<FName, float>> WeaponStatCache;

	bool bInitialized = false;
};
