// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "SurvivorMonsterSettings.generated.h"

class UAnimSequence;
class UFXSystemAsset;
class UMaterialInterface;
class USkeletalMesh;
class USoundBase;
class UStaticMesh;

/**
 * 몬스터 원거리 공격 (투사체).
 * 대상이 Range 안에 보이면(시야 트레이스) Cooldown 마다 공격 동작 없이 바로 투사체를 쏜다 (서 있든 걷고 있든).
 * KeepDistance 까지만 다가가고 그 안에서는 제자리에서 쏜다.
 * 투사체는 직선으로 날아가며(HomingRate 0) 플레이어가 피할 수 있다. 지형/건물에 막힌다. 맞으면 Knockback 만큼 밀어낸다.
 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorMonsterRangedAttack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged")
	bool bEnabled = false;

	/** 투사체 피해 (플레이어 방어력/회피 적용 전) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.0"))
	float Damage = 8.f;

	/** 이 거리(cm, 수평) 안에서 쏜다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.0", Units = "cm"))
	float Range = 1200.f;

	/** 이 거리(cm)까지만 다가가고, 안쪽이면 멈춰서 쏜다 (Range 보다 작게) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.0", Units = "cm"))
	float KeepDistance = 900.f;

	/** 발사 간격 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.1", Units = "s"))
	float Cooldown = 3.f;

	/** 맞은 대상을 밀어내는 거리 (cm, 몬스터 넉백 강도 / 플레이어 넉백 저항 적용 전) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.0", Units = "cm"))
	float Knockback = 60.f;

	/** 한 번에 쏘는 투사체 수 (2 이상이면 대상 방향을 가운데로 부채꼴로 퍼진다) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "1", ClampMax = "36"))
	int32 ProjectileCount = 1;

	/** 부채꼴 전체 각도 (도). ProjectileCount 가 2 이상일 때만 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.0", ClampMax = "360.0"))
	float SpreadAngle = 60.f;

	/** 투사체가 나가는 메시 소켓/본 (없으면 몸 가운데 앞) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged")
	FName MuzzleSocket;

	/** 투사체 꼬리 FX. 나이아가라 또는 캐스케이드 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged")
	TSoftObjectPtr<UFXSystemAsset> ProjectileEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "100.0"))
	float ProjectileSpeed = 1500.f;

	/** 투사체 판정 반경 (플레이어 캡슐 반경에 더함) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileRadius = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "100.0", Units = "cm"))
	float ProjectileMaxDistance = 2000.f;

	/** 대상을 따라 꺾는 속도 (도/초, 0 = 직선이라 피할 수 있음) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.0"))
	float HomingRate = 0.f;

	/** 맞았을 때 FX (나이아가라 또는 캐스케이드) / 소리 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged")
	TSoftObjectPtr<UFXSystemAsset> HitEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged")
	TSoftObjectPtr<USoundBase> HitSound;

	/** 쏠 때 소리 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged")
	TSoftObjectPtr<USoundBase> FireSound;

	void GetAssetPaths(TArray<FSoftObjectPath>& OutPaths) const;
};

/**
 * 예고 장판 공격 (보스용). 대상 발밑(과 주변)에 원형 예고 표시를 깔고 WarningTime 뒤 그 범위에 피해 + 넉백.
 * 공격 동작 없이 Cooldown 마다 나간다. 예고 표시는 데칼 머티리얼(/Game/Art/Common/Materials/M_Indicator)을 쓴다.
 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorMonsterAreaAttack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	bool bEnabled = false;

	/** 범위 피해 (플레이어 방어력/회피 적용 전) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0.0"))
	float Damage = 20.f;

	/** 원 하나의 반경 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "10.0", Units = "cm"))
	float Radius = 350.f;

	/** 대상이 이 거리(cm, 수평) 안에 있을 때만 쓴다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0.0", Units = "cm"))
	float Range = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0.1", Units = "s"))
	float Cooldown = 7.f;

	/** 예고 표시가 뜬 뒤 피해가 들어가기까지 (초). 이 사이에 피하면 된다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0.1", Units = "s"))
	float WarningTime = 1.6f;

	/** 원 개수. 첫 원은 대상 발밑, 나머지는 대상 주변 Scatter 안 무작위 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "1", ClampMax = "16"))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0.0", Units = "cm"))
	float Scatter = 600.f;

	/** 맞은 대상을 원 중심에서 바깥으로 밀어내는 거리 (cm, 몬스터 넉백 강도 / 플레이어 넉백 저항 적용 전) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0.0", Units = "cm"))
	float Knockback = 250.f;

	/** 예고 데칼 머티리얼 (M_Indicator: Color / Progress / OutlineOpacity / Angle 파라미터, Tools/Common/import_common_art.py 가 만든다) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	TSoftObjectPtr<UMaterialInterface> IndicatorMaterial;

	/** 예고 색 (HDR, 이미시브. 기본 빨강 = 5, 0.075, 0.075) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	FLinearColor IndicatorColor = FLinearColor(5.f, 0.075f, 0.075f, 1.f);

	/** 터질 때 FX (원 중심, 나이아가라 또는 캐스케이드) / 크기 배율 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	TSoftObjectPtr<UFXSystemAsset> ImpactEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0.01"))
	float ImpactEffectScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	TSoftObjectPtr<USoundBase> ImpactSound;

	/** 예고를 깔 때 몬스터 위치에서 나는 소리 (포효 등) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	TSoftObjectPtr<USoundBase> WarningSound;

	void GetAssetPaths(TArray<FSoftObjectPath>& OutPaths) const;
};

/**
 * 몬스터 한 종류의 게임 값(스폰/체력/공격)과 모델/애니메이션.
 * 게임 값은 DefaultGame.ini, 모델/애니메이션/들고 있는 무기는 아트 스타일 파일(Content/Data/ArtSets/<스타일>.json)이 채운다.
 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorMonsterDefinition
{
	GENERATED_BODY()

	/** 코드/콘솔에서 쓰는 이름 (예: Survivor.Spawn.Wave 10 Grunt) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster")
	FName Id;

	/** 웨이브에서 이 몬스터가 뽑힐 가중치 (0 이면 자동 스폰 안 함. 보스는 0 으로 두고 BossWaves 에서 부른다) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0.0"))
	float SpawnWeight = 1.f;

	/** 게임 시작(로딩이 끝난 때)부터 이 시간(분)이 지나야 웨이브에 섞여 나온다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0.0"))
	float SpawnStartMinute = 0.f;

	/**
	 * 보스가 이만큼 등장한 뒤부터 웨이브에 섞여 나온다 (0 = 처음부터, 1 = 첫 보스가 나온 뒤, 2 = 두 번째 보스가 나온 뒤 ...).
	 * SpawnStartMinute 와 둘 다 만족해야 한다. 보스는 잡지 않아도 나타난 순간부터 센다 (BossWaves 순서)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	int32 SpawnAfterBossWaves = 0;

	// --- 모델 (아트 스타일 파일이 채운다) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** 슬롯 순서대로 덮어쓸 머티리얼. 비워둔 칸은 메시 기본 머티리얼 */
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

	/** 충돌 캡슐 반지름 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model", meta = (ClampMin = "1.0"))
	float CapsuleRadius = 30.f;

	/** 충돌 캡슐 절반 높이 (cm). 반경보다 작으면 반경까지 늘어난다 (엔진 캡슐은 반높이 ≥ 반경) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model", meta = (ClampMin = "1.0"))
	float CapsuleHalfHeight = 70.f;

	/**
	 * 보이는 몸 높이의 절반 (cm). 0 = 캡슐 반높이. 캡슐 반경을 몸보다 크게 잡아 캡슐이 몸보다 높아질 때 쓴다:
	 * 맞는 FX/피해 숫자/조준/범위 판정의 높이 기준 = 발 + 이 값 (ASurvivorMonster::GetBodyCenter)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model", meta = (ClampMin = "0.0"))
	float BodyHalfHeight = 0.f;

	/** 실제 캡슐 반높이 (반경보다 작으면 반경) */
	float GetCapsuleHalfHeight() const { return FMath::Max(CapsuleHalfHeight, CapsuleRadius); }

	// --- 애니메이션 ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> IdleAnim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> WalkAnim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> RunAnim;

	/** 걷기 애니메이션 1배속 기준 이동 속도 (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "1.0"))
	float WalkAnimSpeed = 180.f;

	/** 달리기 애니메이션 1배속 기준 이동 속도 (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "1.0"))
	float RunAnimSpeed = 675.f;

	// --- 이동 ---
	/** 플레이어를 쫓아가는 속도 (cm/s). 플레이어 기본 속도는 500 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float MoveSpeed = 250.f;

	// --- 전투 ---
	/** 체력 (무기 피해 기준: 플레이어 기본 공격력 10, 무기 피해 배율 100~300%) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "1.0"))
	float MaxHealth = 30.f;

	/** 죽였을 때 주는 경험치 (플레이어의 경험치 획득 배율 적용 전) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
	int32 ExpReward = 1;

	/** 죽을 때 애니메이션. 비우면 바로 사라진다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TSoftObjectPtr<UAnimSequence> DeathAnim;

	/** 플레이어에게 붙어 있을 때 주는 피해 (뱀서식 접촉 피해, 0 = 없음). 방어력/회피 적용 전 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float ContactDamage = 5.f;

	/** 접촉 피해 간격 (초). 몬스터마다 따로 센다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.05", Units = "s"))
	float ContactInterval = 1.f;

	/** 접촉 피해를 줄 때 플레이어를 밀어내는 거리 (cm, 0 = 없음). 넉백 강도 / 플레이어 넉백 저항 적용 전 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0", Units = "cm"))
	float ContactKnockback = 100.f;

	/** 넉백 강도: 이 몬스터 공격(접촉/원거리)의 넉백 × (1 + 값). 0.5 = +50% */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "-1.0"))
	float KnockbackPower = 0.f;

	/** 넉백 저항: 플레이어 무기에 맞아 밀리는 거리 × (1 - 값). 1 = 밀리지 않음 (보스 등) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float KnockbackResistance = 0.f;

	/** 원거리 공격 (bEnabled 이면 사용) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	FSurvivorMonsterRangedAttack RangedAttack;

	/** 예고 장판 공격 (bEnabled 이면 사용) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	FSurvivorMonsterAreaAttack AreaAttack;

	// --- 장비 ---
	/** 손에 드는 무기 메시 (예: 활) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TSoftObjectPtr<UStaticMesh> EquipMesh;

	/** 무기를 붙일 소켓/본 (예: item_hand_l) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	FName EquipSocket;

	/** 무기 메시 크기 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model", meta = (ClampMin = "0.01"))
	float EquipScale = 1.f;

	/** 무기 메시를 소켓에 붙일 때 돌리는 각도 (로우폴리 KayKit 무기는 Roll -90: 무기 메시와 뼈대의 축 변환 차이) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	FRotator EquipRotation = FRotator::ZeroRotator;

	/** 웨이브 스폰 대상인지 (시간 조건은 따로) */
	bool CanSpawn() const { return !Mesh.IsNull() && SpawnWeight > 0.f; }

	/** 미리 불러올 에셋 경로 */
	void GetAssetPaths(TArray<FSoftObjectPath>& OutPaths) const;
};

/**
 * 시간에 따른 난이도 한 지점. DifficultyCurve 의 지점들 사이는 직선으로 이어지고, 마지막 지점 뒤로는 마지막 값을 유지한다.
 * 배율은 그 순간 새로 나오는 일반 몬스터에 적용된다 (보스는 BossWaves 의 배율).
 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorDifficultyKey
{
	GENERATED_BODY()

	/** 게임 시작(로딩이 끝난 때)부터 분 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty", meta = (ClampMin = "0.0"))
	float Minute = 0.f;

	/** 웨이브 간격 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty", meta = (ClampMin = "0.1", Units = "s"))
	float SpawnInterval = 5.f;

	/** 웨이브마다 스폰할 수 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty", meta = (ClampMin = "0"))
	int32 MonstersPerWave = 10;

	/** 동시에 살아 있을 수 있는 최대 수 (0 = 제한 없음) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty", meta = (ClampMin = "0"))
	int32 MaxAliveMonsters = 600;

	/** 체력 배율 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty", meta = (ClampMin = "0.01"))
	float HealthScale = 1.f;

	/** 공격 피해 배율 (접촉/원거리/장판) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty", meta = (ClampMin = "0.0"))
	float DamageScale = 1.f;

	/** 이동 속도 배율 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty", meta = (ClampMin = "0.1"))
	float MoveSpeedScale = 1.f;

	/** 처치 경험치 배율 (강해진 만큼 레벨업도 따라가게). 곱한 값은 확률 반올림 (0.8 = 80% 확률로 1, 아니면 0) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty", meta = (ClampMin = "0.0"))
	float ExpScale = 1.f;
};

/** 정해진 시각에 나오는 보스 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorBossWave
{
	GENERATED_BODY()

	/** 출현 시각 (분, 로딩이 끝난 뒤부터. 일시정지 시간은 빠짐) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss", meta = (ClampMin = "0.0"))
	float Minute = 5.f;

	/** Monsters 목록의 Id (SpawnWeight 0 으로 두면 일반 웨이브에는 안 나온다) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	FName MonsterId;

	/** 화면에 보여줄 이름 (출현 알림, 보스 체력 바) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	FText DisplayName;

	/** 몬스터 정의 값에 곱하는 배율 (시간 난이도 배율은 쓰지 않는다) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss", meta = (ClampMin = "0.01"))
	float HealthScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss", meta = (ClampMin = "0.0"))
	float DamageScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss", meta = (ClampMin = "0.0"))
	float ExpScale = 1.f;

	/** 이 보스를 잡으면 스테이지 클리어 (결과 화면) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	bool bEndsStage = false;

	/** 나올 때 소리 (포효 등) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	TSoftObjectPtr<USoundBase> SpawnSound;
};

/**
 * 몬스터 스폰 설정. 에디터의 [프로젝트 세팅 > 게임 > Survivor Monsters] 에서 바꿀 수 있고,
 * Config/DefaultGame.ini 의 [/Script/SurvivorArena.SurvivorMonsterSettings] 섹션에 저장된다.
 *
 * - 플레이어가 땅에 내려선 뒤 SpawnInterval 초마다 MonstersPerWave 마리를 스폰한다.
 * - 한 마리씩 따로 플레이어 기준 MinSpawnDistance ~ MaxSpawnDistance 사이의 무작위 지점을 고른다.
 * - 고른 지점은 지면(Landscape)인지, 물 아래가 아닌지, 경사/높이 차/공간이 괜찮은지 검사하고, 안 되면 다른 지점을 다시 고른다.
 * - bUseDifficultyCurve 면 웨이브 간격/수/최대 수와 몬스터 체력/피해/속도/경험치가 DifficultyCurve 를 따라 시간이 갈수록 오른다.
 *   (끄면 아래 Wave 값 고정, 배율 1)
 * - BossWaves 의 시각마다 보스가 나온다: 기본은 SanctuaryLeadTime 초 전에 멀리(SanctuaryMinDistance~MaxDistance) 성소가 나타나고
 *   시각이 되면 성소 앞에서 (bUseBossSanctuary 를 끄면 BossSpawnMinDistance~MaxDistance). bEndsStage 보스를 잡으면 스테이지 클리어.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Survivor Monsters"))
class SURVIVORARENA_API USurvivorMonsterSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USurvivorMonsterSettings();

	static const USurvivorMonsterSettings* Get() { return GetDefault<USurvivorMonsterSettings>(); }

	// --- 웨이브 ---
	/** false 면 게임 시작 시 자동 스폰을 끈 상태로 시작 (콘솔 Survivor.Spawn.Toggle 로 켤 수 있음) */
	UPROPERTY(Config, EditAnywhere, Category = "Wave")
	bool bSpawnEnabled = true;

	/** 웨이브 간격 (초) */
	UPROPERTY(Config, EditAnywhere, Category = "Wave", meta = (ClampMin = "0.1", Units = "s"))
	float SpawnInterval = 5.f;

	/** 웨이브마다 스폰할 몬스터 수 */
	UPROPERTY(Config, EditAnywhere, Category = "Wave", meta = (ClampMin = "1"))
	int32 MonstersPerWave = 10;

	/** 플레이어가 땅에 내려선 뒤 첫 웨이브까지 기다리는 시간 (초) */
	UPROPERTY(Config, EditAnywhere, Category = "Wave", meta = (ClampMin = "0.0", Units = "s"))
	float FirstWaveDelay = 1.f;

	/** 동시에 살아 있을 수 있는 최대 몬스터 수 (0 = 제한 없음). 넘으면 그 웨이브는 남은 자리만큼만 스폰 */
	UPROPERTY(Config, EditAnywhere, Category = "Wave", meta = (ClampMin = "0"))
	int32 MaxAliveMonsters = 600;

	// --- 난이도 ---
	/** true 면 SpawnInterval / MonstersPerWave / MaxAliveMonsters 대신 DifficultyCurve 를 쓰고, 몬스터도 시간에 따라 강해진다 */
	UPROPERTY(Config, EditAnywhere, Category = "Difficulty")
	bool bUseDifficultyCurve = true;

	/** 분 단위 난이도 지점 (Minute 오름차순). 사이는 직선 보간 */
	UPROPERTY(Config, EditAnywhere, Category = "Difficulty", meta = (TitleProperty = "Minute"))
	TArray<FSurvivorDifficultyKey> DifficultyCurve;

	// --- 보스 ---
	UPROPERTY(Config, EditAnywhere, Category = "Boss", meta = (TitleProperty = "Minute"))
	TArray<FSurvivorBossWave> BossWaves;

	/** 성소를 쓰지 않을 때 (또는 성소 앞에 자리가 없을 때) 보스가 나오는 거리 (플레이어 기준, cm) */
	UPROPERTY(Config, EditAnywhere, Category = "Boss", meta = (ClampMin = "0.0", Units = "cm"))
	float BossSpawnMinDistance = 1500.f;

	UPROPERTY(Config, EditAnywhere, Category = "Boss", meta = (ClampMin = "0.0", Units = "cm"))
	float BossSpawnMaxDistance = 2500.f;

	// --- 보스 발밑 표시 ---
	/** 보스 발밑에 충돌 범위(캡슐 반경 × BossFootprintRadiusScale)를 빨간 원(데칼)으로 표시한다. 보스를 따라다니고 죽으면 사라진다 */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Footprint")
	bool bShowBossFootprint = true;

	/** 원 머티리얼 (파라미터: Color / Progress / OutlineOpacity / Angle). 기본 = 장판 예고와 같은 M_Indicator */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Footprint", meta = (EditCondition = "bShowBossFootprint"))
	TSoftObjectPtr<UMaterialInterface> BossFootprintMaterial;

	/** 색 (이미시브 데칼이라 어두울수록 옅다). 장판 예고(5, 0.075, 0.075)보다 어둡게 해서 구별한다 */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Footprint", meta = (EditCondition = "bShowBossFootprint"))
	FLinearColor BossFootprintColor = FLinearColor(1.5f, 0.03f, 0.03f, 1.f);

	/** 안쪽 채움 (0 = 테두리만, 1 = 가득) */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Footprint", meta = (EditCondition = "bShowBossFootprint", ClampMin = "0.0", ClampMax = "1.0"))
	float BossFootprintFill = 1.f;

	/** 원 반경 = 보스 캡슐 반경 × 이 값 */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Footprint", meta = (EditCondition = "bShowBossFootprint", ClampMin = "0.1"))
	float BossFootprintRadiusScale = 1.f;

	// --- 보스 성소 (ASurvivorBossSanctuary) ---
	/**
	 * true 면 보스가 성소에서 나온다: 보스 시각 SanctuaryLeadTime 초 전에 플레이어에게서 SanctuaryMinDistance~MaxDistance 떨어진 곳에
	 * 성소가 나타나 빛기둥으로 자리를 알리고, 시각이 되면 성소 앞에서 보스가 나온다 (HUD 화면 가장자리에 방향 표시).
	 * 맵에 성소를 배치해 두면 거리가 맞는 것을 먼저 쓴다. false 면 BossSpawnMinDistance~MaxDistance 의 무작위 지점
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary")
	bool bUseBossSanctuary = true;

	/** 성소가 나타나는 거리 (플레이어 기준, cm) */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.0", Units = "cm"))
	float SanctuaryMinDistance = 3000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.0", Units = "cm"))
	float SanctuaryMaxDistance = 4500.f;

	/** 보스 시각보다 이만큼 먼저 성소가 나타난다 (초) */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.0", Units = "s"))
	float SanctuaryLeadTime = 20.f;

	/** 보스가 나올 때 플레이어가 성소에서 이보다 멀리 가 있으면 성소를 플레이어 근처로 다시 세운다 (cm, 0 = 안 옮김) */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.0", Units = "cm"))
	float SanctuaryRelocateDistance = 9000.f;

	/** 성소 메시 (맵에 배치한 성소는 메시를 정하지 않았을 때만) */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary")
	TSoftObjectPtr<UStaticMesh> SanctuaryMesh;

	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.01"))
	float SanctuaryMeshScale = 1.f;

	/** 성소가 깨어나 있는 동안의 FX (빛기둥). 반복 FX 가 아니면 SanctuaryIdleFxInterval 마다 다시 켠다 */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary")
	TSoftObjectPtr<UFXSystemAsset> SanctuaryIdleFx;

	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.01"))
	float SanctuaryIdleFxScale = 1.f;

	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.1", Units = "s"))
	float SanctuaryIdleFxInterval = 3.f;

	/** 보스가 나올 때 보스 발밑 FX */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary")
	TSoftObjectPtr<UFXSystemAsset> SanctuarySummonFx;

	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.01"))
	float SanctuarySummonFxScale = 1.f;

	/** 성소 메시 가장자리와 보스 캡슐 사이 간격 (cm). 보스는 성소의 플레이어 쪽에 나온다 */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.0", Units = "cm"))
	float SanctuaryBossGap = 150.f;

	/** 보스를 잡은 뒤 스포너가 세운 성소가 사라지기까지 (초) */
	UPROPERTY(Config, EditAnywhere, Category = "Boss|Sanctuary", meta = (ClampMin = "0.0", Units = "s"))
	float SanctuaryLingerTime = 5.f;

	// --- 스폰 위치 ---
	/** 플레이어와의 최소 수평 거리 (cm). 500 = 5m */
	UPROPERTY(Config, EditAnywhere, Category = "Location", meta = (ClampMin = "0.0", Units = "cm"))
	float MinSpawnDistance = 500.f;

	/** 플레이어와의 최대 수평 거리 (cm). 7000 = 70m. 미니맵 범위도 이 값 기준 (USurvivorMinimapWidget) */
	UPROPERTY(Config, EditAnywhere, Category = "Location", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxSpawnDistance = 7000.f;

	/**
	 * true: 고리 모양 영역 안에서 넓이 기준으로 고르게 (먼 쪽일수록 땅이 넓어서 더 많이 나온다)
	 * false: 거리 기준으로 고르게 (가까운 곳과 먼 곳이 같은 비율)
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Location")
	bool bUniformByArea = true;

	/** 한 마리당 스폰 지점을 다시 고르는 최대 횟수. 모두 실패하면 그 마리는 이번 웨이브에서 건너뛴다 */
	UPROPERTY(Config, EditAnywhere, Category = "Location", meta = (ClampMin = "1", ClampMax = "64"))
	int32 MaxAttemptsPerMonster = 8;

	/** 플레이어 발 높이와 스폰 지점 높이 차이의 최대값 (cm). 절벽 위/아래, 높은 지붕 등을 거른다 */
	UPROPERTY(Config, EditAnywhere, Category = "Location", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxHeightDifference = 1500.f;

	/** true 면 지형(Landscape) 위에만 스폰한다 (건물 지붕, 바위 위 등 제외). 생성 맵은 바닥이 상자라 false */
	UPROPERTY(Config, EditAnywhere, Category = "Location")
	bool bRequireLandscapeGround = false;

	/** 바닥 법선의 최소 Z (0.71 ≈ 45도까지). 이보다 가파르면 스폰하지 않는다 */
	UPROPERTY(Config, EditAnywhere, Category = "Location", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinGroundNormalZ = 0.71f;

	/** 이 충돌 프로필을 쓰는 물체(물 표면) 아래에는 스폰하지 않는다 */
	UPROPERTY(Config, EditAnywhere, Category = "Location")
	TArray<FName> WaterCollisionProfiles;

	// --- 몬스터 ---
	/** 몬스터 캡슐 충돌 프로필 (DefaultEngine.ini 의 CollisionProfile). 스폰 지점 검사에도 같은 프로필을 쓴다 */
	UPROPERTY(Config, EditAnywhere, Category = "Monster")
	FName MonsterCollisionProfile = TEXT("SurvivorMonster");

	/** 플레이어와 이보다 멀어진 몬스터는 제거한다 (cm, 0 = 제거 안 함). MaxSpawnDistance 보다 커야 한다 */
	UPROPERTY(Config, EditAnywhere, Category = "Monster", meta = (ClampMin = "0.0", Units = "cm"))
	float DespawnDistance = 15000.f;

	/** 몬스터가 넉백으로 밀리는 시간 (초). 이동 안 하고, 공격 안 하고, 대기 자세로 밀린다 (경직) */
	UPROPERTY(Config, EditAnywhere, Category = "Monster", meta = (ClampMin = "0.05", Units = "s"))
	float KnockbackDuration = 0.2f;

	// --- 장애물: 낮은 천장 ---
	/**
	 * true 면 밑에 공간이 있는 물체(바닥에서 떠 있는 바위/구조물/평상 등) 아래로 들어가지 않는다.
	 * 이동 방향 앞을 위로 검사해서 물체 밑면이 LowCeilingHeight 안에 있으면 옆으로 돌아가고,
	 * 오래 못 지나가면 그 물체 가장자리를 타고 올라 위로 넘어간다 (몬스터의 bCanClimbWalls).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Obstacle")
	bool bAvoidLowCeilings = true;

	/**
	 * 몬스터 발 기준 이 높이(cm) 안에 물체 밑면이 있으면 '낮은 공간'으로 보고 들어가지 않는다.
	 * 기본 200 = 플레이어 캡슐 높이 → 플레이어가 못 들어가는 틈에만 적용된다. 더 높게 잡으면 문틀/처마 밑도 피하게 된다
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Obstacle", meta = (ClampMin = "50.0", Units = "cm"))
	float LowCeilingHeight = 200.f;

	/** 캡슐 앞쪽으로 더 내다보는 거리 (cm). 실제로는 여기에 검사 간격 동안 움직이는 거리가 더해진다 */
	UPROPERTY(Config, EditAnywhere, Category = "Obstacle", meta = (ClampMin = "0.0", Units = "cm"))
	float LowCeilingLookAhead = 40.f;

	/** 몬스터마다 앞을 검사하는 간격 (초). 방향이 크게 바뀌면 바로 다시 검사한다 */
	UPROPERTY(Config, EditAnywhere, Category = "Obstacle", meta = (ClampMin = "0.02", Units = "s"))
	float LowCeilingCheckInterval = 0.15f;

	/** true 면 대상(플레이어)이 낮은 공간 아래에 있을 때는 따라 들어간다 (그 밑에 숨으면 못 때리는 일 방지) */
	UPROPERTY(Config, EditAnywhere, Category = "Obstacle")
	bool bFollowTargetUnderLowCeilings = true;

	/** 스폰할 몬스터 목록. 웨이브마다 SpawnWeight 비율로 무작위 선택 */
	UPROPERTY(Config, EditAnywhere, Category = "Monster", meta = (TitleProperty = "Id"))
	TArray<FSurvivorMonsterDefinition> Monsters;

	const FSurvivorMonsterDefinition* FindMonster(FName Id) const;

	/** 경과 시간(초)의 난이도 (곡선을 안 쓰면 Wave 값 + 배율 1) */
	FSurvivorDifficultyKey EvaluateDifficulty(float ElapsedSeconds) const;
};
