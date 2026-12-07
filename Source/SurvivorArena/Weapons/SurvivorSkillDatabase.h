// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Stats/SurvivorStatComponent.h"
#include "UObject/SoftObjectPath.h"
#include "SurvivorSkillDatabase.generated.h"

/** 무기 종류 (데이터의 Kind) */
UENUM(BlueprintType)
enum class ESurvivorWeaponKind : uint8
{
	/** 적을 자동으로 공격 */
	Attack,
	/** 쿨타임마다 잠깐 자신에게 스탯 버프 */
	Buff,
	/** 가지고 있는 동안 계속 스탯 보너스 */
	Aura,
	/** 쿨타임마다 체력 회복 */
	Heal,
};

/** 공격 무기의 공격 방식 (데이터의 Shape) */
UENUM(BlueprintType)
enum class ESurvivorAttackShape : uint8
{
	/** 가까운 적 N 명을 직접 타격 */
	Single,
	/** 가장 가까운 적 위치에 범위 공격 */
	AreaAtTarget,
	/** 자신 주변 범위 공격 */
	AreaAtSelf,
	/** 투사체 발사 */
	Projectile,
};

/** 데이터의 스탯 보정 한 줄 (Category = 서바이버 스탯 이름, 끝에 % 가 있으면 퍼센트 보정. Value = 값) */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorSkillStatMod
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill")
	FString Category;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill")
	float Value = 0.f;
};

/** Niagara 유저 파라미터 하나 */
USTRUCT()
struct SURVIVORARENA_API FSurvivorFxParam
{
	GENERATED_BODY()

	/** 예: User_Color */
	UPROPERTY() FString Name;
	/** Float, Vector2D, Vector, Color */
	UPROPERTY() FString Type;
	/** Float = R, Vector2D = R G, Vector = R G B, Color = R G B A */
	UPROPERTY() FLinearColor Value = FLinearColor::Black;
};

/** 시전 FX 하나 (시전 연출 시각표의 한 줄) */
USTRUCT()
struct SURVIVORARENA_API FSurvivorCastFx
{
	GENERATED_BODY()

	UPROPERTY() FString Fx;
	/** 시전 시작부터 (초) */
	UPROPERTY() float Time = 0.f;
	/** TimedNiagaraEffect: 이 시간 뒤 끈다 (0 = 저절로 끝남, 반복 FX 는 재생하지 않음) */
	UPROPERTY() float Duration = 0.f;
	/** 메시 소켓. 비어 있으면 발밑 */
	UPROPERTY() FString Socket;
	/** 플레이어를 따라다님 (기본 true) */
	UPROPERTY() bool Attached = true;
	/** 붙어 있어도 플레이어가 돌 때 같이 돌지 않음 */
	UPROPERTY() bool AbsoluteRotation = false;
	UPROPERTY() bool AbsoluteScale = false;
	/** 발밑 메시 기준 (Y = 앞) */
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY() FVector Scale = FVector::OneVector;
	/** User_SpriteSize (× 메시 스케일) */
	UPROPERTY() FVector2D SpriteSize = FVector2D(1.f, 1.f);
	/** User_SpriteRotation */
	UPROPERTY() float SpriteRotation = 0.f;
	UPROPERTY() TArray<FSurvivorFxParam> Params;

	/** Fx 경로 (읽을 때 채움) */
	FSoftObjectPath FxPath;
};

/** 시전 사운드 하나 */
USTRUCT()
struct SURVIVORARENA_API FSurvivorCastSound
{
	GENERATED_BODY()

	UPROPERTY() FString Sound;
	UPROPERTY() float Time = 0.f;

	FSoftObjectPath SoundPath;
};

/** 대상에게 나오는 FX */
USTRUCT()
struct SURVIVORARENA_API FSurvivorTargetFx
{
	GENERATED_BODY()

	UPROPERTY() FString Fx;
	UPROPERTY() float Time = 0.f;
	UPROPERTY() FString Sound;
	/** 대상 발밑 기준 */
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY() FVector Scale = FVector::OneVector;
	/** true = 맞은 대상 모두 (PerTarget), false = 첫 대상만 */
	UPROPERTY() bool AllTargets = false;
	/** 시전자 쪽을 바라보게 돌린다 */
	UPROPERTY() bool RotateTo = false;
	UPROPERTY() TArray<FSurvivorFxParam> Params;

	FSoftObjectPath FxPath;
	FSoftObjectPath SoundPath;
};

/** 시전 연출 시각표. 시각은 첫 연출 = 0 초 */
USTRUCT()
struct SURVIVORARENA_API FSurvivorCastData
{
	GENERATED_BODY()

	/** 실제 공격(Launch 노티파이) 시각 */
	UPROPERTY() float LaunchTime = 0.f;
	/** Launch 노티파이가 여럿일 때 모든 시각 (여러 번 때리는 스킬. 하나면 비어 있음) */
	UPROPERTY() TArray<float> LaunchTimes;
	UPROPERTY() TArray<FSurvivorCastFx> Fx;
	UPROPERTY() TArray<FSurvivorCastSound> Sounds;
	UPROPERTY() TArray<FSurvivorTargetFx> TargetFx;

	bool HasEvents() const { return Fx.Num() > 0 || Sounds.Num() > 0 || TargetFx.Num() > 0; }

	/** 마지막 연출(또는 공격) 시각 */
	float GetEndTime() const;
};

/**
 * 장판. 설치된 자리에서 LifeTimeMs 동안 범위 안의 적에게 TickMs 마다 피해, 이동 속도 감소.
 * 범위: Sphere [반경] / Box [반폭(좌우), 반길이(앞뒤)] / Ring [안쪽 원 반경(포함), 바깥 고리 시작, 바깥 고리 끝]
 */
USTRUCT()
struct SURVIVORARENA_API FSurvivorSkillFieldData
{
	GENERATED_BODY()

	/** Sphere, Box, Ring */
	UPROPERTY() FString Shape;
	UPROPERTY() TArray<float> Range;
	UPROPERTY() int32 LifeTimeMs = 0;
	UPROPERTY() int32 TickMs = 1000;
	/** 틱 한 번 피해 (‰, 1000 = 공격력의 100%) */
	UPROPERTY() int32 TickDamagePermil = 0;
	/** 범위 안 적의 이동 속도 배율 (1 = 그대로) */
	UPROPERTY() float MoveSpeedScale = 1.f;
	/** true = 대상 위치, false = 자기 위치 */
	UPROPERTY() bool AtTarget = false;
	UPROPERTY() int32 MaxTargets = 0;
	/** 설치 위치를 (자기 → 대상 방향 + OffsetAngle) 쪽으로 이만큼 민다 (cm) */
	UPROPERTY() float OffsetDistance = 0.f;
	UPROPERTY() float OffsetAngle = 0.f;
	UPROPERTY() FString TickHitFx;
	UPROPERTY() FString TickHitSound;
	/** 장판 FX (보통 반복 FX, 끝날 때 끈다) */
	UPROPERTY() FString Fx;
	UPROPERTY() FString Sound;
	UPROPERTY() FVector FxLocation = FVector::ZeroVector;
	UPROPERTY() FRotator FxRotation = FRotator::ZeroRotator;
	UPROPERTY() FVector FxScale = FVector::OneVector;
	UPROPERTY() TArray<FSurvivorFxParam> FxParams;

	FSoftObjectPath TickHitFxPath;
	FSoftObjectPath TickHitSoundPath;
	FSoftObjectPath FxPath;
	FSoftObjectPath SoundPath;

	/** Range[Index] (없으면 0) */
	float GetRange(int32 Index) const { return Range.IsValidIndex(Index) ? Range[Index] : 0.f; }

	/** 가장 바깥 반경 (cm) */
	float GetOuterRadius() const;
};

/** SurvivorSkills.json 의 무기 한 줄 (JSON 키 이름 그대로). 단위는 파일의 _Comment */
USTRUCT()
struct FSurvivorWeaponJson
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() FString WeaponType;
	UPROPERTY() int32 SortOrder = 0;
	UPROPERTY() FString Kind;
	UPROPERTY() FString Grade;
	UPROPERTY() FString Name;
	UPROPERTY() FString Description;
	UPROPERTY() FString Icon;
	UPROPERTY() int32 CooldownMs = 0;
	UPROPERTY() int32 Range = 0;
	UPROPERTY() FString Shape;
	UPROPERTY() int32 AreaRange = 0;
	UPROPERTY() int32 MaxTargets = 1;
	UPROPERTY() int32 DamagePermil = 0;
	UPROPERTY() int32 DamageAdd = 0;
	UPROPERTY() FString DamageType;
	UPROPERTY() FString Element;
	UPROPERTY() FString HitFx;
	UPROPERTY() FString HitSound;
	UPROPERTY() FString ProjectileFx;
	UPROPERTY() int32 ProjectileSpeed = 0;
	UPROPERTY() bool MultiProjectile = false;
	UPROPERTY() FString AreaFx;
	UPROPERTY() TArray<FSurvivorSkillStatMod> StatMods;
	UPROPERTY() int32 BuffDurationMs = 0;
	UPROPERTY() TArray<FString> CrowdControls;
	UPROPERTY() bool Leap = false;
	/** false = 바로 맞히는 피해 없이 장판만 설치 */
	UPROPERTY() bool DirectHit = true;
	UPROPERTY() TArray<FSurvivorSkillFieldData> Fields;
	UPROPERTY() FSurvivorCastData Cast;
	/** FX 크기 배율 (0 = 등급 기본값 USurvivorWeaponSettings::Grades[].FxScale). 무기마다 따로 줄 때 */
	UPROPERTY() float FxScale = 0.f;
};

/** SurvivorSkills.json 의 패시브 한 줄 */
USTRUCT()
struct FSurvivorPassiveJson
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() FString Grade;
	UPROPERTY() FString WeaponType;
	UPROPERTY() int32 SortOrder = 0;
	UPROPERTY() FString Name;
	UPROPERTY() FString Description;
	UPROPERTY() FString Icon;
	UPROPERTY() TArray<FSurvivorSkillStatMod> StatMods;
};

/** SurvivorSkills.json 전체 */
USTRUCT()
struct FSurvivorSkillJsonFile
{
	GENERATED_BODY()

	UPROPERTY() TArray<FSurvivorWeaponJson> Weapons;
	UPROPERTY() TArray<FSurvivorPassiveJson> Passives;
};

/** 무기 한 종류. 수치는 데이터 단위, 게임용 환산은 USurvivorWeaponSettings */
struct SURVIVORARENA_API FSurvivorWeaponDefinition
{
	FName Id;
	/** 무기 계열 (OneHandSword, Bow, ...) */
	FName WeaponType;
	int32 SortOrder = 0;
	ESurvivorWeaponKind Kind = ESurvivorWeaponKind::Attack;
	/** 등급 (Uncommon, Rare, Heroic, Legendary, Mythic). 레벨업 보상 등장 확률, 등급별 피해/범위/FX 배율에 쓴다 */
	FName Grade;
	FText Name;
	/** 설명 */
	FText Description;
	FSoftObjectPath Icon;

	/** 쿨타임 (ms, 설정의 CooldownScale 을 곱한다) */
	float CooldownMs = 0.f;
	/** 사거리 (cm) */
	float Range = 0.f;
	ESurvivorAttackShape Shape = ESurvivorAttackShape::Single;
	/** 범위 공격 반경 (cm, 설정의 AreaRangeScale 을 곱한다) */
	float AreaRange = 0.f;
	/** 최대 대상 수 */
	int32 MaxTargets = 1;
	/** 피해 배율 (‰, 1000 = 공격력의 100%). 0 이면 설정의 기본값 */
	float DamagePermil = 0.f;
	/** 고정 추가 피해 */
	float DamageAdd = 0.f;
	FString DamageType;
	FString Element;

	FSoftObjectPath HitFx;
	FSoftObjectPath HitSound;
	FSoftObjectPath ProjectileFx;
	FSoftObjectPath AreaFx;
	/** 투사체 속도 (cm/s) */
	float ProjectileSpeed = 0.f;
	bool bMultiProjectile = false;

	/** 버프/오라 무기가 거는 스탯 보정 */
	TArray<FSurvivorSkillStatMod> StatMods;
	float BuffDurationMs = 0.f;

	/** 공격 무기가 적에게 거는 상태이상 이름 (Stun, FallDown, Floating ...). 넉백 배율에만 쓴다 */
	TArray<FString> CrowdControls;
	/** 돌진/도약 공격. 넉백 배율에만 쓴다 */
	bool bLeap = false;

	/** false = 바로 맞히는 피해 없이 장판만 설치 */
	bool bDirectHit = true;
	/** 발동할 때 까는 장판 */
	TArray<FSurvivorSkillFieldData> Fields;
	/** 시전 연출 (FX/소리 시각표). 비어 있으면 바로 공격 */
	FSurvivorCastData CastData;
	/** FX 크기 배율 (0 = 등급 기본값) */
	float FxScale = 0.f;

	/**
	 * 시전 시작부터 피해를 주는 시각 (초, 읽을 때 채움). 보통 Launch(공격 시각) 하나.
	 * - Launch 가 여럿이면 시각마다 피해를 나눠 준다
	 * - 투사체가 아닌데 대상 FX 가 Launch 보다 늦게 나오면 대상 FX 시각에 준다 (터지는 연출과 피해를 맞춤)
	 */
	TArray<float> HitTimes;

	/** 투사체 무기의 대상 FX 는 시각표 대신 투사체가 맞은 곳에 나온다 (수류탄 폭발 등: 착탄 = 연출 + 피해) */
	bool IsTargetFxAtImpact() const { return Shape == ESurvivorAttackShape::Projectile && bDirectHit; }

	/** 버프/오라/회복 스킬: 무기 칸이 아니라 패시브 칸을 쓰고, 최대 레벨도 패시브와 같다 (효과는 그대로 주기 발동/상시) */
	bool IsPassiveSkill() const { return Kind != ESurvivorWeaponKind::Attack; }

	/** 공격 무기인데 보이는 연출이 피격 FX 뿐인지 (시전 FX / 대상 FX / 투사체 꼬리 / 범위 FX / 장판이 모두 없음) */
	bool HasOnlyHitFx() const
	{
		return Kind == ESurvivorWeaponKind::Attack && CastData.Fx.Num() == 0 && CastData.TargetFx.Num() == 0
			&& !ProjectileFx.IsValid() && !AreaFx.IsValid() && Fields.Num() == 0;
	}

	/** 미리 불러올 FX/사운드 */
	void GetEffectAssetPaths(TArray<FSoftObjectPath>& OutPaths) const;
};

/** 패시브 한 종류 (데이터, 또는 설정의 공용 패시브 USurvivorWeaponSettings::CommonPassives) */
struct SURVIVORARENA_API FSurvivorPassiveDefinition
{
	FName Id;
	/** 등급 (Uncommon, Rare, Heroic, Legendary, Mythic) */
	FName Grade;
	FName WeaponType;
	int32 SortOrder = 0;
	FText Name;
	FText Description;
	FSoftObjectPath Icon;
	TArray<FSurvivorSkillStatMod> StatMods;
	/** 서바이버 스탯 보너스 직접 (레벨마다 이 값. 공용 패시브) */
	TArray<FSurvivorStatModifier> StatModifiers;
};

/**
 * 무기/패시브 데이터. Content/Data/SurvivorSkills.json 을 처음 쓸 때 읽는다.
 * bMergeCommonPassives 면 공용 스탯만 있는 데이터 패시브는 빼고 설정의 CommonPassives 를 더한다.
 * 파일 경로는 [프로젝트 세팅 > 게임 > Survivor Weapons] 의 Data File. 콘솔 Survivor.Weapons.Reload 로 다시 읽는다.
 */
class SURVIVORARENA_API FSurvivorSkillDatabase
{
public:
	static const FSurvivorSkillDatabase& Get();
	static void Reload();

	const TArray<FSurvivorWeaponDefinition>& GetWeapons() const { return Weapons; }
	const TArray<FSurvivorPassiveDefinition>& GetPassives() const { return Passives; }

	const FSurvivorWeaponDefinition* FindWeapon(FName Id) const;
	const FSurvivorPassiveDefinition* FindPassive(FName Id) const;

	bool IsLoaded() const { return bLoaded; }
	const FString& GetSourcePath() const { return SourcePath; }

private:
	void Load();

	TArray<FSurvivorWeaponDefinition> Weapons;
	TArray<FSurvivorPassiveDefinition> Passives;
	TMap<FName, int32> WeaponIndexById;
	TMap<FName, int32> PassiveIndexById;
	FString SourcePath;
	bool bLoaded = false;
};
