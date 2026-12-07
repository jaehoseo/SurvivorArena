// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/StreamableManager.h"
#include "Stats/SurvivorStatComponent.h"
#include "Weapons/SurvivorSkillDatabase.h"
#include "SurvivorWeaponComponent.generated.h"

class ASurvivorMonster;
class UFXSystemComponent;
class USurvivorHealthComponent;
class USurvivorWeaponComponent;

/** 가지고 있는 무기 하나 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorOwnedWeapon
{
	GENERATED_BODY()

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Weapon")
	FName Id;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Weapon")
	int32 Level = 1;

	/** 다음 발동까지 남은 시간 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Weapon")
	float CooldownRemaining = 0.f;

	/** 버프 스킬: 버프가 남은 시간 (0 = 꺼짐) */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Weapon")
	float BuffRemaining = 0.f;

	/** 얻은 순서 (패시브 칸에 패시브와 버프/오라/회복 스킬을 얻은 순서대로 늘어놓는다) */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Weapon")
	int32 AcquireOrder = 0;

	/** 얻은 월드 시간 (피해 미터의 초당 피해: 얻은 지 얼마 안 된 무기는 가진 시간으로 나눈다) */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Weapon")
	float AcquireTime = 0.f;
};

/** 가지고 있는 패시브 하나 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorOwnedPassive
{
	GENERATED_BODY()

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Passive")
	FName Id;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Passive")
	int32 Level = 1;

	/** 얻은 순서 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Passive")
	int32 AcquireOrder = 0;
};

UENUM(BlueprintType)
enum class ESurvivorRewardType : uint8
{
	Weapon,
	Passive,
	/** 더 받을 보상이 없을 때 */
	Heal,
};

/**
 * HUD/일시정지/결과 화면의 칸 하나.
 * 무기 칸 = 공격 무기, 패시브 칸 = 패시브 + 버프/오라/회복 스킬 (얻은 순서). DataType 은 데이터 종류 (DescribeOwned 에 그대로 넘긴다)
 */
struct SURVIVORARENA_API FSurvivorSlotItem
{
	/** Weapon = 무기 데이터(FSurvivorWeaponDefinition), Passive = 패시브 데이터 */
	ESurvivorRewardType DataType = ESurvivorRewardType::Weapon;
	FName Id;
	int32 Level = 1;
	bool bMaxLevel = false;
	FText Name;
	FSoftObjectPath Icon;
	FName WeaponType;
	int32 AcquireOrder = 0;
};

/** 무기별 피해 한 줄 (피해 미터 = USurvivorWeaponComponent::GetRecentDamage, 결과 화면 = GetTotalDamageByWeapon) */
struct SURVIVORARENA_API FSurvivorDamageMeterEntry
{
	FName Id;
	FText Name;
	FSoftObjectPath Icon;
	FName WeaponType;
	int32 Level = 1;
	bool bMaxLevel = false;
	/** 준 피해 (몬스터 남은 체력을 넘는 부분은 빼고). GetRecentDamage = 최근 WindowSeconds 동안, GetTotalDamageByWeapon = 판 전체 */
	float Damage = 0.f;
	/**
	 * 초당 피해. GetRecentDamage = Damage ÷ (WindowSeconds 와 이 무기를 가진 시간 중 짧은 쪽),
	 * GetTotalDamageByWeapon = Damage ÷ 이 무기를 가진 시간 (둘 다 최소 1초)
	 */
	float DamagePerSecond = 0.f;
};

/**
 * 무기 하나가 준 피해. 판 전체 합(GetTotal) + 최근 피해: 1초짜리 칸을 고리로 돌려 쓴다 (칸마다 몇 번째 초인지 기억해서 지난 칸은 새로 쓴다).
 * 시간은 월드 게임 시간이라 일시정지/보상 선택 중에는 흐르지 않는다.
 */
struct SURVIVORARENA_API FSurvivorDamageHistory
{
	/** 기억하는 시간 (초). 피해 미터 창은 이보다 길 수 없다 */
	enum { NumSeconds = 120 };

	FSurvivorDamageHistory();

	void Add(int32 Second, float Amount);

	/** [EndSecond - WindowSeconds + 1, EndSecond] 초 동안의 합 */
	float Sum(int32 EndSecond, int32 WindowSeconds) const;

	/** 지금까지 준 피해 합 (결과 화면) */
	float GetTotal() const { return TotalDamage; }

private:
	float TotalDamage = 0.f;
	/** 칸의 피해 합 */
	float BucketDamage[NumSeconds];
	/** 칸이 몇 번째 초인지 (INDEX_NONE = 빈 칸) */
	int32 BucketSeconds[NumSeconds];
};

/** 레벨업 보상 선택지 하나 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorRewardChoice
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	ESurvivorRewardType Type = ESurvivorRewardType::Weapon;

	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FName Id;

	/** 고르면 될 레벨 (새로 얻기 = 1~3, 강화 = 지금 레벨 + 1~3) */
	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	int32 NewLevel = 1;
};

/** 수치 한 줄: 이름 / 값 (일시정지 화면의 무기/패시브 상세) */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorDetailLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FText Label;

	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FText Value;
};

/** 보상 카드 / 일시정지 상세에 보여줄 내용 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorRewardDisplay
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FText Name;

	/** 예: 무기 · 한손검 */
	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FText CategoryText;

	/** 예: NEW / Lv 2 → 3 */
	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FText LevelText;

	/** 등급 이름 (예: 전설). 없으면 비어 있음 */
	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FText GradeText;

	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FLinearColor GradeColor = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	bool bIsNew = false;

	/** 효과 설명 (한 줄씩, 보상 카드). 강화면 "피해 100 → 120" 처럼 지금 값 → 고른 뒤 값 */
	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	TArray<FText> EffectLines;

	/** 이름 / 값 목록 (일시정지 상세 화면, DescribeOwned) */
	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	TArray<FSurvivorDetailLine> DetailLines;

	/** 데이터 설명 (작게 표시) */
	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FText FlavorText;

	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FSoftObjectPath Icon;

	UPROPERTY(BlueprintReadOnly, Category = "Reward")
	FLinearColor AccentColor = FLinearColor::White;
};

/** 레벨/스탯을 반영한 무기 수치 (USurvivorWeaponComponent 내부 계산용) */
struct FSurvivorWeaponRuntimeStats
{
	float Cooldown = 1.f;
	float AcquireRange = 0.f;
	float AreaRadius = 0.f;
	/** 공격 대상/투사체 수 */
	int32 Count = 1;
	/** 피해/효과 배율 = 레벨 보너스 × 등급 배율 */
	float Power = 1.f;
	/** Power 중 등급 배율 (USurvivorWeaponSettings::Grades 의 PowerScale) */
	float GradePower = 1.f;
	float BuffDuration = 0.f;
};

/** 화면에 보여줄 무기 성능 (레벨 + 지금 플레이어 스탯 반영) */
struct FSurvivorWeaponNumbers
{
	FSurvivorWeaponRuntimeStats Runtime;
	/** 한 번 맞힐 때 피해 (치명타, ±10% 흔들림 제외) */
	float Damage = 0.f;
	/** 치명타일 때 피해 */
	float CritHitDamage = 0.f;
	/** 치명타 확률 (0~1) */
	float CritChance = 0.f;
	/** 대상 하나 기준 초당 평균 피해 (치명타 포함) */
	float DamagePerSecond = 0.f;
	/** 넉백 거리 (cm) */
	float Knockback = 0.f;
	/** 회복 무기: 한 번에 회복하는 체력 */
	float HealAmount = 0.f;
	/** 버프/오라: 스탯 보너스 */
	TArray<FSurvivorStatModifier> Modifiers;

	/** 장판(첫 번째): 틱 한 번 피해 (치명타 제외). 장판이 없으면 0 */
	float FieldTickDamage = 0.f;
	/** 장판 틱 간격 (초) */
	float FieldTickInterval = 0.f;
	/** 장판 지속 시간 (초) */
	float FieldDuration = 0.f;
	/** 장판 크기 배율 (설정 × 레벨 보너스의 범위 증가) */
	float FieldRangeScale = 1.f;
};

/** 시전 중인 공격 (시전 연출 시각표). 실제 공격은 피해 시각(FSurvivorWeaponDefinition::HitTimes)에 나간다 (USurvivorWeaponComponent 내부) */
struct FSurvivorPendingCast
{
	FName WeaponId;
	int32 Level = 1;
	/** 시전 시작부터 흐른 시간 (-1 = 0 초 연출 전) */
	float Elapsed = -1.f;
	/** 시각표 배율 (MaxCastDelay 로 줄였을 때 1 보다 작다) */
	float TimeScale = 1.f;
	/** 겨눈 방향 (시전 FX 좌표계) */
	float AimYaw = 0.f;
	/** 지금까지 준 피해 횟수 (HitTimes 중) */
	int32 HitsDone = 0;
	TWeakObjectPtr<ASurvivorMonster> Target;
	FVector TargetLocation = FVector::ZeroVector;
	/** 피해보다 먼저 나온 대상 FX(떨어지는 운석/얼음 등)의 자리. 범위 공격(적 위치)은 여기를 중심으로 때린다 */
	FVector ImpactLocation = FVector::ZeroVector;
	bool bHasImpactLocation = false;
	/** 공격에 맞은 적 (대상 FX 를 띄울 곳) */
	TArray<TWeakObjectPtr<ASurvivorMonster>> Victims;
};

/** LaunchAttack 옵션 (여러 번 때리는 스킬 / 대상 FX 자리) */
struct FSurvivorLaunchOptions
{
	/** 피해 배율 (Launch 가 N 개면 1/N) */
	float DamageScale = 1.f;
	/** 넉백 (여러 번 때리면 마지막에만) */
	bool bKnockback = true;
	/** 장판 설치 (여러 번 때리면 처음에만) */
	bool bPlaceFields = true;
	/** 범위 공격(적 위치)의 중심. 없으면 겨눈 적 위치 */
	bool bHasAreaCenter = false;
	FVector AreaCenter = FVector::ZeroVector;
};

/** 시간이 되면 끌 시전 FX (Duration 이 있는 FX) */
struct FSurvivorTimedEffect
{
	TWeakObjectPtr<UFXSystemComponent> Component;
	float Remaining = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSurvivorWeaponInventoryChangedSignature, USurvivorWeaponComponent*, WeaponComponent);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FSurvivorDamageDealtSignature, const FVector& /*WorldLocation*/, float /*Damage*/, bool /*bCritical*/);

/**
 * 플레이어의 무기/패시브. (ASurvivorCharacter 에 붙어 있음)
 * 데이터는 FSurvivorSkillDatabase (Content/Data/SurvivorSkills.json), 규칙은 USurvivorWeaponSettings (프로젝트 세팅 > 게임 > Survivor Weapons).
 *
 * - 무기는 쿨타임마다 자동으로 발동한다 (공격: 가까운 적 / 범위 / 투사체, 버프: 잠깐 스탯 보너스, 오라: 상시 보너스, 회복)
 *   플레이어가 서 있든 움직이든 상관없고, 시전 동작(애니메이션)은 없다.
 *   버프/오라/회복 스킬은 패시브 칸을 쓰고 화면에서도 패시브 줄에 나온다 (GetSlotItems). 데이터/동작은 무기와 같다
 * - 공격 무기는 시전 FX/사운드(발밑/주변, 대상 FX)를 시각표대로 재생하고, 실제 공격은 피해 시각에 나간다
 *   (Launch. 대상 FX 가 더 늦으면 그 시각, Launch 가 여럿이면 나눠서. MaxCastDelay 보다 길면 시각표를 줄인다)
 * - 투사체 무기의 대상 FX(수류탄 폭발 등)는 투사체가 맞은 곳에 피해와 함께 나온다
 * - 무기 등급(Grades)마다 피해/범위/FX 크기 배율 (기본은 모두 1)
 * - 장판(Fields)이 있는 무기는 발동할 때 장판(ASurvivorSkillField)을 깐다: 틱 피해 + 이동 속도 감소
 * - 공격 무기는 맞힌 적을 넉백시킨다: 무기 고유 넉백 × (1 + 넉백 강도 스탯), 방향은 플레이어/범위 중심/투사체 진행 방향
 * - 패시브는 가지고 있는 동안 스탯 보너스 (레벨 × 값 × PassiveEffectScale × 계열 묶음 배율). 패시브/버프/오라의 무기 스탯(공격력,
 *   피해 증가, 공격 속도, 치명타, 넉백 강도)은 같은 묶음(WeaponGroups, 예: 한손검/단검/곡도) 계열 무기에만 붙고
 *   (USurvivorStatComponent::GetWeaponStat), 나머지 스탯은 캐릭터 공용
 * - GenerateRewardChoices() 로 레벨업 선택지를 만들고 ApplyReward() 로 받는다 (UI 흐름은 ASurvivorPlayerController)
 * - 무기 FX/사운드는 비동기로 불러온다 (멈추지 않게): 보상 후보는 카드를 보여줄 때 미리(PreloadRewardAssets), 가진 무기는 얻을 때.
 *   다 불러오기 전에는 그 무기를 쏘지 않는다. 보상 카드 아이콘은 게임 시작 때 모두 (PreloadRewardIcons, 로딩 화면이 기다린다)
 * - 콘솔(테스트용): Survivor.Weapons (목록), Survivor.Weapon.Add <Id>, Survivor.Passive.Add <Id>, Survivor.Weapons.Reload
 */
UCLASS(ClassGroup = (Survivor), meta = (BlueprintSpawnableComponent))
class SURVIVORARENA_API USurvivorWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USurvivorWeaponComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	const TArray<FSurvivorOwnedWeapon>& GetWeapons() const { return Weapons; }
	const TArray<FSurvivorOwnedPassive>& GetPassives() const { return Passives; }

	/** 0 = 없음 */
	int32 GetWeaponLevel(FName WeaponId) const;
	int32 GetPassiveLevel(FName PassiveId) const;

	/**
	 * 화면에 보여줄 칸 목록. Row = Weapon: 공격 무기 (얻은 순서), Row = Passive: 패시브 + 버프/오라/회복 스킬 (얻은 순서)
	 */
	TArray<FSurvivorSlotItem> GetSlotItems(ESurvivorRewardType Row) const;

	/** 무기 칸 / 패시브 칸을 몇 개 쓰고 있는지 (버프/오라/회복 스킬은 패시브 칸) */
	int32 GetUsedWeaponSlots() const;
	int32 GetUsedPassiveSlots() const;

	/** 무기 데이터의 최대 레벨 (공격 = WeaponMaxLevel, 버프/오라/회복 = PassiveMaxLevel) */
	static int32 GetMaxLevel(const FSurvivorWeaponDefinition& Definition);

	bool HasAnyWeapon() const { return Weapons.Num() > 0; }

	/** 적을 공격하는 무기가 하나라도 있는지 (없으면 시작 무기를 고른다) */
	bool HasAttackWeapon() const;

	/** 무기로 죽인 몬스터 수 (결과 화면/HUD) */
	int32 GetKillCount() const { return KillCount; }

	/** 무기로 준 피해 합 (몬스터 남은 체력을 넘는 부분은 빼고) */
	float GetTotalDamageDealt() const { return TotalDamageDealt; }

	/**
	 * 피해 미터: 가진 공격 무기마다 최근 WindowSeconds 초(최대 FSurvivorDamageHistory::NumSeconds) 동안 준 피해와 초당 피해.
	 * 장판 틱 피해도 그 장판을 깐 무기 몫이다. 피해가 큰 순 (같으면 얻은 순서), 피해가 0 인 무기도 들어간다
	 */
	TArray<FSurvivorDamageMeterEntry> GetRecentDamage(float WindowSeconds) const;

	/**
	 * 결과 화면: 이번 판에 무기마다 준 피해 합. 가진 공격 무기는 모두(피해 0 포함), 버프/오라/회복 스킬은 (장판 등으로) 피해를 줬을 때만.
	 * 피해가 큰 순 (같으면 얻은 순서). 초당 피해 = 합 ÷ (EndTime - 얻은 시각, 최소 1초). EndTime < 0 이면 지금 월드 시간
	 */
	TArray<FSurvivorDamageMeterEntry> GetTotalDamageByWeapon(float EndTime = -1.f) const;

	/** 새로 얻거나 레벨 +1. 슬롯이 다 찼거나 최대 레벨이면 false */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Weapons")
	bool AddWeapon(FName WeaponId);

	UFUNCTION(BlueprintCallable, Category = "Survivor|Weapons")
	bool AddPassive(FName PassiveId);

	/**
	 * 레벨업 보상 선택지. 가진 것 강화(UpgradeChance)와 새 무기/패시브가 섞여 나온다 (무기/패시브 구분 없이).
	 * 새로 얻는 선택지는 등급 가중치(USurvivorWeaponSettings::Grades)로 등급을 먼저 뽑고 그 안에서 고른다.
	 * bStartingWeapon 이면 아직 없는 공격 무기 중에서만 고른다. 받을 게 없으면 빈 배열.
	 * 이번 판에서 제외한 것(Banish)은 새로 얻기 후보에서 빠진다. ExcludeIds 에 있는 Id 는 강화/새로 얻기 모두 빠진다 (다시 뽑기/제외 뒤 채우기).
	 */
	TArray<FSurvivorRewardChoice> GenerateRewardChoices(int32 Count, bool bStartingWeapon, const TSet<FName>* ExcludeIds = nullptr) const;

	/** 보상 받기 (강화는 NewLevel 까지 여러 레벨을 한 번에 올린다) */
	bool ApplyReward(const FSurvivorRewardChoice& Choice);

	/**
	 * 보상 후보 중 새 무기의 FX/사운드를 비동기로 미리 불러 둔다 (카드를 고르는 동안 불러서, 고른 뒤 멈추지 않게).
	 * 이전 후보 중 이번 후보에 없고 가지지도 않은 것은 놓는다 (빈 배열 = 모두 놓기, 창을 닫을 때)
	 */
	void PreloadRewardAssets(const TArray<FSurvivorRewardChoice>& Choices);

	/**
	 * 데이터의 모든 무기/패시브 아이콘(보상 카드/HUD)을 비동기로 불러 둔다 (한 번만, BeginPlay).
	 * 에디터(PIE)에서는 동기 로딩 하나가 진행 중인 비동기 로딩을 모두 끝까지 기다리므로, 카드를 그릴 때 아이콘 동기 로딩이 없어야 한다
	 */
	void PreloadRewardIcons();

	/** 아이콘이나 가진 무기/미리 부르는 후보의 FX 를 아직 불러오는 중인지 (로딩 화면이 기다린다) */
	bool IsLoadingAssets() const;

	// --- 다시 뽑기 / 제외 (한 판 동안. 처음 횟수 = USurvivorWeaponSettings::RerollCount / BanishCount) ---
	int32 GetRerollsLeft() const { return RerollsLeft; }
	int32 GetBanishesLeft() const { return BanishesLeft; }

	/** 다시 뽑기 한 번 쓰기. 남은 횟수가 없으면 false */
	bool ConsumeReroll();

	/** 제외할 수 있는 카드인지: 새로 얻는 무기/패시브만 (가진 것 강화, 회복은 안 됨). 남은 횟수는 보지 않는다 */
	bool IsBanishable(const FSurvivorRewardChoice& Choice) const;

	/** 가진 것 강화 카드인지 (아니면 새로 얻기/회복) */
	bool IsUpgradeChoice(const FSurvivorRewardChoice& Choice) const;

	/** 이 카드의 무기/패시브를 이번 판에서 뺀다 (제외 한 번 씀). 제외할 수 없는 카드이거나 남은 횟수가 없으면 false */
	bool Banish(const FSurvivorRewardChoice& Choice);

	bool IsBanished(FName Id) const { return BanishedIds.Contains(Id); }
	const TSet<FName>& GetBanishedIds() const { return BanishedIds; }

	/**
	 * 보물 상자: 가진 무기/패시브(버프/오라/회복 스킬 포함) 중 최대 레벨이 아닌 것을 무작위로 Count 번 강화하고, 받은 순서대로 설명을 돌려준다
	 * (받기 전에 DescribeChoice 로 만든 지금 → 다음 값). 이번 상자에서 아직 안 나온 것을 먼저 고르고, 다 나왔으면 같은 것을 또 올린다.
	 * 강화할 것이 하나도 없으면 새 무기/패시브 (칸이 남아 있으면), 그것도 없으면 회복.
	 */
	TArray<FSurvivorRewardDisplay> ApplyRandomUpgrades(int32 Count);

	/** 카드 표시용 설명. 강화는 지금 값 → 고른 뒤 값 (피해 100 → 120, 쿨타임 2.4초 → 2.2초, 공격력 10 → 14 ...) */
	FSurvivorRewardDisplay DescribeChoice(const FSurvivorRewardChoice& Choice) const;

	/** 가진 무기/패시브의 지금 수치 (일시정지 화면 상세, DetailLines). Type 은 Weapon 또는 Passive */
	FSurvivorRewardDisplay DescribeOwned(ESurvivorRewardType Type, FName Id) const;

	/**
	 * 무기 성능 계산 (레벨 + 지금 스탯). StatOverrides 에 있는 스탯은 그 값으로 바꿔 계산한다
	 * (패시브를 고르면 무기가 어떻게 바뀌는지 미리 보기).
	 */
	FSurvivorWeaponNumbers ComputeWeaponNumbers(const FSurvivorWeaponDefinition& Definition, int32 Level, const TMap<FName, float>* StatOverrides = nullptr) const;

	/** 받을 보상이 없을 때 쓰는 회복 선택지 */
	static FSurvivorRewardChoice MakeHealChoice();

	/** 선택지의 등급 (회복/없는 Id 는 None) */
	static FName GetRewardGrade(const FSurvivorRewardChoice& Choice);

	/**
	 * 투사체가 맞았을 때 (ASurvivorProjectile). ProjectileDirection = 날아가던 방향 (넉백 방향).
	 * 무기의 대상 FX(수류탄 폭발 등)도 여기서 피해와 함께 나온다. DamageScale = 여러 번 때리는 스킬의 1/N
	 */
	void HandleProjectileImpact(FName WeaponId, int32 WeaponLevel, ASurvivorMonster* HitMonster, const FVector& ImpactLocation, const FVector& ProjectileDirection,
		float DamageScale = 1.f);

	/** 무기 넉백 거리 (cm): 무기 고유 넉백 × (1 + 플레이어 넉백 강도). 몬스터 넉백 저항은 맞을 때 적용 */
	float GetWeaponKnockback(const FSurvivorWeaponDefinition& Definition) const;

	/**
	 * 장판 틱 피해 (ASurvivorSkillField). 넉백 없음.
	 * Permil = 틱 피해(‰, 설정 배율 포함), Power = 레벨 보너스. HitFx 가 있으면 맞은 자리에 보여준다
	 */
	void ApplyFieldDamage(const FSurvivorWeaponDefinition& Definition, float Power, float Permil, ASurvivorMonster* Monster, const FSoftObjectPath& HitFx);

	/** 무기/패시브가 늘거나 레벨이 오를 때 */
	UPROPERTY(BlueprintAssignable, Category = "Survivor|Weapons")
	FSurvivorWeaponInventoryChangedSignature OnInventoryChanged;

	/** 적에게 피해를 줄 때마다 (데미지 숫자 표시용) */
	FSurvivorDamageDealtSignature OnDamageDealt;

	/** 플레이어 0 의 폰에서 찾는다 (콘솔 명령용) */
	static USurvivorWeaponComponent* FindForLocalPlayer(const UObject* WorldContextObject);

	void LogInventory() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FSurvivorWeaponRuntimeStats ComputeWeaponStats(const FSurvivorWeaponDefinition& Definition, int32 Level, bool bIncludeOwnerStats,
		const TMap<FName, float>* StatOverrides = nullptr) const;

	/** 한 번 맞힐 때 피해 (치명타/흔들림 전) */
	float ComputeBaseDamage(const FSurvivorWeaponDefinition& Definition, float Power, const TMap<FName, float>* StatOverrides = nullptr) const;

	/** 공격력 × Permil(‰) + FlatDamage 에 레벨/피해 보너스를 곱한 피해 (치명타/흔들림 전) */
	float ComputeScaledDamage(const FSurvivorWeaponDefinition& Definition, float Permil, float FlatDamage, float Power,
		const TMap<FName, float>* StatOverrides = nullptr) const;

	/** 발동했으면 true (적이 없어서 못 쏘면 false) */
	bool FireWeapon(FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponDefinition& Definition);
	bool FireAttack(FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponDefinition& Definition, const FSurvivorWeaponRuntimeStats& RuntimeStats);

	/**
	 * 실제 공격 (피해 시각). PreferredTarget 이 아직 사거리 안에 살아 있으면 그 적부터.
	 * 장판이 있으면 깔고, 바로 맞히는 피해가 없는 무기(bDirectHit = false)는 장판만 깐다. 맞힌 적은 OutVictims 에.
	 * 공격(또는 장판)이 나갔으면 true
	 */
	bool LaunchAttack(FName WeaponId, int32 Level, const FSurvivorWeaponDefinition& Definition, ASurvivorMonster* PreferredTarget,
		const FVector& FallbackTargetLocation, TArray<ASurvivorMonster*>* OutVictims, const FSurvivorLaunchOptions& Options = FSurvivorLaunchOptions());

	/** 장판 설치. Target/TargetLocation = 겨눈 적 (자기 위치 장판은 방향에만 쓴다) */
	void PlaceFields(const FSurvivorWeaponDefinition& Definition, int32 Level, ASurvivorMonster* Target, const FVector& TargetLocation);

	/** 장판 크기 배율 = FieldRangeScale × 등급 범위 배율 × (1 + 레벨 보너스의 범위 증가) */
	float GetFieldRangeScale(const FSurvivorWeaponDefinition& Definition, int32 Level) const;

	/** 무기 등급의 FX 크기 배율 */
	static float GetFxScale(const FSurvivorWeaponDefinition& Definition);

	/** 시전 시작: 0 초 연출을 바로 재생하고 나머지는 TickComponent 에서 (Launch 시각에 LaunchAttack) */
	void StartCast(const FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponDefinition& Definition, ASurvivorMonster* Target);

	/** PendingCasts[CastIndex] 를 NewElapsed 초까지 진행. 다 끝났으면 true */
	bool AdvanceCast(int32 CastIndex, float NewElapsed);

	void TickTimedEffects(float DeltaTime);

	/** 시전 FX 하나 재생 (발밑 좌표계, 소켓, User_SpriteSize/Rotation, 파라미터). FxScale = 등급 FX 배율 */
	void SpawnCastFx(const FSurvivorCastFx& Fx, float AimYaw, float TimeScale, float FxScale);

	/** 대상 FX: 대상 발밑, 대상 방향 기준 (RotateTo 면 시전자 쪽으로) */
	void SpawnTargetFx(const FSurvivorTargetFx& Fx, ASurvivorMonster* Target, float FxScale);

	/** 대상 FX 를 Feet(발밑) 에, Yaw 방향 기준으로 */
	void SpawnTargetFxAt(const FSurvivorTargetFx& Fx, const FVector& Feet, float Yaw, float FxScale);

	/** 대상 FX 의 소리 */
	void PlayTargetFxSound(const FSurvivorTargetFx& Fx, const FVector& Location);

	void PlayCastSound(const FSoftObjectPath& SoundPath);

	/** 플레이어 발밑 */
	FVector GetOwnerFeetLocation() const;

	/** 시전 FX 좌표계: 발밑, 겨눈 방향 × 메시 회전(Yaw -90), 메시 스케일 */
	FTransform GetCastFrame(float AimYaw) const;

	/** Location 아래 지형 (WorldStatic). 없으면 FallbackZ */
	FVector ProjectToGround(const FVector& Location, float FallbackZ) const;
	bool FireHeal(const FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponRuntimeStats& RuntimeStats);
	void StartBuff(FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponDefinition& Definition, const FSurvivorWeaponRuntimeStats& RuntimeStats);
	void EndBuff(FSurvivorOwnedWeapon& Weapon);

	/** 오라 무기/패시브 보너스를 다시 붙인다 */
	void RefreshAuraModifiers(const FSurvivorOwnedWeapon& Weapon);
	void RefreshPassiveModifiers(const FSurvivorOwnedPassive& Passive);

	/**
	 * 데이터의 스탯 보정을 서바이버 스탯 보너스로 (같은 스탯끼리 합침).
	 * 무기 스탯(USurvivorWeaponSettings::WeaponTypeStats)은 계열 WeaponType 이 든 묶음 무기에만 붙는 보너스로 (Modifier.WeaponType = 묶음 이름)
	 */
	void MapStatMods(const TArray<FSurvivorSkillStatMod>& StatMods, float Multiplier, FName WeaponType, TArray<FSurvivorStatModifier>& OutModifiers) const;
	/** 버프/오라 효과 (× PassiveEffectScale, 무기 스탯은 그 무기 계열의 묶음에만) */
	void GetBuffModifiers(const FSurvivorWeaponDefinition& Definition, float Multiplier, TArray<FSurvivorStatModifier>& OutModifiers) const;
	/** 무기 능력치(WeaponTypeStats)를 올리는지: 공격 무기 = 예, 회복 = 아니오, 버프/오라 = 효과(기본 효과 포함)에 무기 스탯이 있으면 */
	bool GrantsWeaponStats(const FSurvivorWeaponDefinition& Definition) const;
	/** 패시브 효과 = 매핑된 스탯 × 레벨 × PassiveEffectScale × 계열 묶음 배율 (무기 스탯은 그 패시브 계열의 묶음에만) */
	void GetPassiveModifiers(const FSurvivorPassiveDefinition& Definition, int32 Level, TArray<FSurvivorStatModifier>& OutModifiers) const;

	/** Origin 에서 Range 안의 살아 있는 몬스터 (거리 = 수평으로 몬스터 충돌체 가장자리까지, 높이는 몸 가운데 기준. 가까운 순) */
	void GatherMonsters(const FVector& Origin, float Range, TArray<ASurvivorMonster*>& OutMonsters) const;

	float RollDamage(const FSurvivorWeaponDefinition& Definition, float Power, bool& bOutCritical) const;
	/** 치명타 (계열 WeaponType 의 치명타 스탯) + ±10% 흔들림 (최소 1) */
	float RollFromBaseDamage(float BaseDamage, FName WeaponType, bool& bOutCritical) const;
	/** KnockbackDirection: 몬스터가 밀려날 수평 방향 (살아남았을 때만 넉백, 0 이면 넉백 없음). 타격 FX 는 등급 FX 배율 */
	void DamageMonster(ASurvivorMonster* Monster, const FSurvivorWeaponDefinition& Definition, float Power, bool bPlayHitSound, const FVector& KnockbackDirection);
	void PlayHitSound(const FSurvivorWeaponDefinition& Definition, const FVector& Location);
	/** 피해 미터용 기록 (실제로 들어간 피해) */
	void RecordWeaponDamage(FName WeaponId, float AppliedDamage);
	void SpawnEffect(const FSoftObjectPath& EffectPath, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator, float Scale = 1.f) const;

	/** 무기 FX/사운드 비동기 로딩 요청 (이미 요청했으면 그 핸들). FX 가 없으면 null */
	TSharedPtr<FStreamableHandle> RequestWeaponAssets(const FSurvivorWeaponDefinition& Definition, bool bHighPriority);
	/** 무기 FX/사운드 핸들을 놓는다 (다른 데서 안 쓰면 GC 때 내려간다) */
	void ReleaseWeaponAssets(FName WeaponId);
	/** 무기 FX/사운드를 다 불러왔는지 (요청한 적 없거나 FX 가 없어도 true) */
	bool AreWeaponAssetsLoaded(FName WeaponId) const;
	/** 비동기 로딩이 끝나면: 프로젝트에 없는 에셋 경고 */
	void HandleWeaponAssetsLoaded(FName WeaponId);
	bool IsGameplayReady() const;
	float GetOwnerStat(FName StatId) const;
	/** StatOverrides 에 있으면 그 값, 없으면 지금 스탯 */
	float GetOwnerStat(FName StatId, const TMap<FName, float>* StatOverrides) const;
	/**
	 * 계열 WeaponType 무기가 쓰는 스탯 (캐릭터 전체 + 그 계열 묶음의 패시브 보너스, USurvivorStatComponent::GetWeaponStat).
	 * StatOverrides 에 있으면 그 값 (그 무기 계열 기준으로 미리 계산한 값이어야 한다)
	 */
	float GetWeaponStat(FName StatId, FName WeaponType, const TMap<FName, float>* StatOverrides = nullptr) const;

	/** 스탯 이름. 계열 보너스면 "원거리 무기 공격력" 처럼 계열 묶음을 앞에 */
	FText GetStatLabel(FName StatId, FName WeaponType) const;
	FText FormatModifier(const FSurvivorStatModifier& Modifier) const;
	/** 보너스 값만 ("+10%", "+4") */
	FText FormatModifierValue(const FSurvivorStatModifier& Modifier) const;
	/** 가진 것 중 최대 레벨이 아닌 것 → 한 레벨 올리는 선택지 (무기 먼저, 얻은 순서) */
	void GatherUpgradeChoices(TArray<FSurvivorRewardChoice>& OutChoices) const;

	void DescribeWeapon(const FSurvivorWeaponDefinition& Definition, int32 NewLevel, FSurvivorRewardDisplay& OutDisplay) const;
	void DescribePassive(const FSurvivorPassiveDefinition& Definition, int32 NewLevel, FSurvivorRewardDisplay& OutDisplay) const;
	void DescribeOwnedWeapon(const FSurvivorWeaponDefinition& Definition, const FSurvivorOwnedWeapon& Owned, FSurvivorRewardDisplay& OutDisplay) const;
	void DescribeOwnedPassive(const FSurvivorPassiveDefinition& Definition, const FSurvivorOwnedPassive& Owned, FSurvivorRewardDisplay& OutDisplay) const;

	/** 카드: 무기 레벨 Before → After 로 바뀌는 수치 */
	void AddWeaponChangeLines(const FSurvivorWeaponDefinition& Definition, const FSurvivorWeaponNumbers& Before, const FSurvivorWeaponNumbers& After,
		TArray<FText>& OutLines) const;

	/**
	 * 카드: Source(패시브/오라)의 보너스가 NewModifiers 로 바뀌면 달라지는 스탯 (지금 값 → 고른 뒤 값, 계열 보너스는 그 계열 무기 기준)
	 * + 그 스탯 때문에 달라지는 가진 공격 무기의 피해/쿨타임 (최대 MaxWeaponImpactLines 개, 계열 보너스는 같은 계열 무기만)
	 * + 계열 보너스인데 그 계열 공격 무기가 없으면 그 사실
	 */
	void AddStatPreviewLines(FName Source, const TArray<FSurvivorStatModifier>& NewModifiers, TArray<FText>& OutLines) const;

	FName GetModifierSource(FName ItemId) const;
	FSurvivorOwnedWeapon* FindOwnedWeapon(FName WeaponId);
	FSurvivorOwnedPassive* FindOwnedPassive(FName PassiveId);
	void AddStartingWeapons();
	void BroadcastChanged();

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Weapons")
	TArray<FSurvivorOwnedWeapon> Weapons;

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Weapons")
	TArray<FSurvivorOwnedPassive> Passives;

	UPROPERTY(Transient)
	USurvivorStatComponent* Stats = nullptr;

	UPROPERTY(Transient)
	USurvivorHealthComponent* Health = nullptr;

	/** 무기 FX/사운드/아이콘 비동기 로딩 */
	FStreamableManager AssetStreamable;

	/** 무기 Id → FX/사운드 로딩 핸들 (가진 무기 + 미리 부르는 보상 후보). 핸들이 살아 있는 동안 에셋이 메모리에 남는다 */
	TMap<FName, TSharedPtr<FStreamableHandle>> WeaponAssetHandles;

	/** 지금 보상 후보라서 미리 부르는 무기 (가진 무기 아님) */
	TSet<FName> PreloadedChoiceIds;

	/** 보상 카드 아이콘 전부 */
	TSharedPtr<FStreamableHandle> IconHandle;

	/** 무기별 마지막 타격음 시각 */
	TMap<FName, float> LastHitSoundTimes;

	/** 시전 중인 공격 */
	TArray<FSurvivorPendingCast> PendingCasts;

	/** 시간이 되면 끌 시전 FX */
	TArray<FSurvivorTimedEffect> TimedEffects;

	int32 KillCount = 0;
	float TotalDamageDealt = 0.f;

	/** 무기별 최근 피해 (피해 미터) */
	TMap<FName, FSurvivorDamageHistory> DamageHistories;

	/** 같은 프레임에 무기가 몰리지 않게 처음 쿨타임을 조금씩 어긋나게 */
	int32 AcquireCounter = 0;

	/** 무기/패시브를 얻은 순서 (칸 정렬) */
	int32 NextAcquireOrder = 0;

	/** 이번 판에서 제외한 무기/패시브 Id (새로 얻기 후보에 안 나온다) */
	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Weapons")
	TSet<FName> BanishedIds;

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Weapons")
	int32 RerollsLeft = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Weapons")
	int32 BanishesLeft = 0;
};
