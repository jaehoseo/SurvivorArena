// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Monster/SurvivorMonsterSettings.h"
#include "SurvivorMonster.generated.h"

class UAnimSequence;
class UDecalComponent;
class UFXSystemAsset;
class UMaterialInterface;
class USoundBase;
class UStaticMeshComponent;
class USurvivorHealthComponent;

/** 스폰할 때 몬스터 정의 값에 곱하는 배율 (시간 난이도 / 보스 웨이브) */
struct FSurvivorMonsterScale
{
	float Health = 1.f;
	/** 접촉/원거리/장판 피해 */
	float Damage = 1.f;
	float MoveSpeed = 1.f;
	float Exp = 1.f;
};

/**
 * 스폰되는 일반 몬스터.
 * - 모델/애니/크기/속도는 ASurvivorMonsterSpawner 가 FSurvivorMonsterDefinition 으로 넣어준다.
 * - AI 컨트롤러 없이 매 프레임 플레이어 쪽으로 이동 입력을 넣는다 (내비메시를 쓰지 않음).
 *   벽/바위/집 같은 장애물에 막히면 벽을 따라 옆으로 돌아가고 (bFollowWalls),
 *   ClimbAfterBlockedTime 초 넘게 못 빠져나가면 벽을 타고 올라가 넘어간다 (bCanClimbWalls).
 *   밑에 공간이 있는 물체(낮은 천장) 아래로는 들어가지 않고 옆으로 돌아가며, 오래 막히면 그 물체를 타고 넘어간다
 *   (USurvivorMonsterSettings 의 Obstacle 설정).
 * - 플레이어와 DespawnDistance 이상 멀어지면 스스로 사라진다 (스포너가 가까운 곳에 새로 스폰).
 * - 체력은 정의의 MaxHealth. 무기에 맞아 0 이 되면 죽는 애니메이션(DeathAnim)을 재생하고 사라지며, 그 자리에 ExpReward 만큼의 경험치 보석(+ 확률로 자석/음식)을 떨어뜨린다 (USurvivorPickupSubsystem).
 *   (공중에서 죽어도 그 자리에서 죽는 애니를 재생하고 사라진다: 애니 길이 + CorpseLingerTime, 최대 MaxDeathTime 초)
 * - 공격 (대상이 살아 있을 때만, 공격 동작 없음):
 *   접촉 피해 — 대상에게 붙어 있으면 ContactInterval 마다 ContactDamage + ContactKnockback 만큼 밀어냄 (뱀서식)
 *   원거리 — RangedAttack.bEnabled 면 KeepDistance 까지만 다가가고, Range 안에서 대상이 보이면 Cooldown 마다
 *            서 있든 걷고 있든 바로 ASurvivorMonsterProjectile 을 쏜다 (ProjectileCount 가 2 이상이면 부채꼴).
 *   장판 — AreaAttack.bEnabled 면 Range 안의 대상 발밑(+주변)에 ASurvivorAreaWarning 예고를 깔고 WarningTime 뒤 범위 피해.
 * - 넉백: 플레이어 무기에 맞으면 (1 - KnockbackResistance) 만큼 밀려나고, 밀리는 동안(KnockbackDuration)은 이동/공격하지 않는다.
 * - 캡슐 충돌 프로필 "SurvivorMonster": 플레이어(Pawn 프로필)와 같은 Pawn 오브젝트 타입이라
 *   플레이어를 막는 장애물은 몬스터도 막는다. 카메라만 무시 (몬스터 무리가 카메라를 당기지 않도록).
 */
UCLASS(Blueprintable)
class SURVIVORARENA_API ASurvivorMonster : public ACharacter
{
	GENERATED_BODY()

public:
	ASurvivorMonster();

	/** 스폰 직후 한 번 호출. 에셋은 스포너가 미리 불러둔다. Scale = 시간 난이도/보스 배율 */
	void ApplyDefinition(const FSurvivorMonsterDefinition& Definition, FName CollisionProfile, const FSurvivorMonsterScale& Scale = FSurvivorMonsterScale());

	/** 보스로 표시: 멀어져도 사라지지 않고, 죽는 애니메이션을 끝까지 보여준다. 발밑에 충돌 범위 원 (bShowBossFootprint) */
	void SetBoss(bool bInBoss);
	bool IsBoss() const { return bIsBoss; }

	/** 쫓아갈 대상. 비어 있으면 0번 플레이어의 폰을 쫓는다. */
	void SetChaseTarget(AActor* NewTarget);

	/** 대상과 이 거리(cm, 수평) 이상 멀어지면 제거. 0 이면 제거하지 않음 */
	void SetDespawnDistance(float Distance);

	FName GetMonsterId() const { return MonsterId; }

	/** 무기 피해. 실제로 줄어든 체력을 돌려준다. 체력이 0 이 되면 죽고 DamageCauser(플레이어)에게 경험치를 준다 */
	float ApplyWeaponDamage(float Damage, AActor* DamageCauser);

	bool IsAlive() const { return !bDead; }

	/**
	 * 보이는 몸의 가운데 (맞는 FX/피해 숫자/조준/범위 판정 기준). 보통은 캡슐 가운데 = 액터 위치,
	 * 캡슐이 몸보다 높으면(반경을 크게 잡은 보스) 발 + BodyHalfHeight
	 */
	FVector GetBodyCenter() const;
	/** 발에서 몸 가운데까지 높이 */
	float GetBodyHalfHeight() const;

	/**
	 * 넉백. Distance = 공격 넉백 × (1 + 공격자 넉백 강도). 여기서 이 몬스터의 넉백 저항을 적용한다.
	 * 벽을 오르던 중이면 벽에서 떨어진다. 죽었으면 무시.
	 */
	void ApplyKnockback(const FVector& Direction, float Distance);

	/**
	 * 이동 속도 감소 (장판). Duration 초 동안 이동 속도 × SpeedMultiplier.
	 * 이미 감속 중이면 더 강한 쪽을 유지하고 끝나는 시각만 늦춘다. 죽었으면 무시.
	 */
	void ApplySlow(float SpeedMultiplier, float Duration);

	bool IsKnockedBack() const { return bKnockedBack; }
	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }

	/** UGameplayStatics::ApplyDamage 등 엔진 피해도 ApplyWeaponDamage 로 */
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
		FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

protected:
	virtual void BeginPlay() override;

	/** 대상과 캡슐 테두리 사이가 이 거리(cm) 안이면 멈춘다 */
	UPROPERTY(EditDefaultsOnly, Category = "Chase")
	float StopDistance = 20.f;

	/** 이동 방향으로 도는 속도 (도/초) */
	UPROPERTY(EditDefaultsOnly, Category = "Chase")
	float TurnRate = 540.f;

	/** 장애물에 막히면 벽을 따라 옆으로 돌아간다 (내비메시가 없어서 쓰는 간단한 우회) */
	UPROPERTY(EditDefaultsOnly, Category = "Chase|Obstacle")
	bool bFollowWalls = true;

	/** 벽에 마지막으로 부딪힌 뒤 이 시간(초) 동안 벽을 따라 움직인다. 모서리를 지나면 이 시간 뒤 다시 대상 쪽으로 꺾는다 */
	UPROPERTY(EditDefaultsOnly, Category = "Chase|Obstacle", meta = (ClampMin = "0.0", Units = "s"))
	float WallFollowTime = 0.6f;

	/** 한쪽으로 이만큼(초) 돌아도 못 빠져나가면 반대쪽으로 돈다 */
	UPROPERTY(EditDefaultsOnly, Category = "Chase|Obstacle", meta = (ClampMin = "0.1", Units = "s"))
	float WallFollowFlipTime = 3.f;

	/** 이동 속도가 MaxWalkSpeed 의 이 비율보다 느릴 때만 "막혔다"고 보고 우회를 시작한다 (턱/경사에서 괜히 옆걸음하지 않게) */
	UPROPERTY(EditDefaultsOnly, Category = "Chase|Obstacle", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlockedSpeedRatio = 0.6f;

	/** 오래 막혀 있으면 벽을 타고 올라가 넘어간다 */
	UPROPERTY(EditDefaultsOnly, Category = "Chase|Climb")
	bool bCanClimbWalls = true;

	/** 벽에 막혀 돌아가기 시작한 뒤 이 시간(초)이 지나도 못 빠져나가면 오르기 시작 */
	UPROPERTY(EditDefaultsOnly, Category = "Chase|Climb", meta = (ClampMin = "0.0", Units = "s"))
	float ClimbAfterBlockedTime = 2.f;

	/** 오르는 속도 (cm/s) */
	UPROPERTY(EditDefaultsOnly, Category = "Chase|Climb", meta = (ClampMin = "1.0"))
	float ClimbSpeed = 300.f;

	/** 이 높이(cm)까지 올라도 꼭대기가 안 나오면 포기하고 내려온다 */
	UPROPERTY(EditDefaultsOnly, Category = "Chase|Climb", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxClimbHeight = 1500.f;

	/** 오르기가 끝나거나 포기한 뒤 다시 오를 수 있을 때까지 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "Chase|Climb", meta = (ClampMin = "0.0", Units = "s"))
	float ClimbCooldown = 2.f;

	/** 접촉 피해 판정: 두 캡슐 테두리 사이가 이 거리(cm) 안이면 붙어 있는 것 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat", meta = (ClampMin = "0.0", Units = "cm"))
	float ContactReach = 25.f;

	/** 원거리: 시야(장애물) 확인 간격 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat", meta = (ClampMin = "0.05", Units = "s"))
	float SightCheckInterval = 0.25f;

	/** 죽는 애니메이션이 끝난 뒤 사라지기까지 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "Death", meta = (ClampMin = "0.0", Units = "s"))
	float CorpseLingerTime = 0.4f;

	/** 죽는 애니메이션이 길어도 이 시간(초) 안에 사라진다 */
	UPROPERTY(EditDefaultsOnly, Category = "Death", meta = (ClampMin = "0.1", Units = "s"))
	float MaxDeathTime = 2.5f;

	/** 보스는 이 시간(초)까지 남는다 */
	UPROPERTY(EditDefaultsOnly, Category = "Death", meta = (ClampMin = "0.1", Units = "s"))
	float BossMaxDeathTime = 8.f;

private:
	AActor* ResolveChaseTarget();
	void ApplyAnimations();

	/** 대상 방향(수평 단위 벡터)을 받아 장애물을 고려한 이동 방향을 돌려준다 */
	FVector ComputeMoveDirection(const FVector& DirectionToTarget);

	/** 오르기를 시작해야 하면 true. bOutOverhang = 벽이 아니라 밑에 공간이 있는 물체(낮은 천장) 앞에서 막힌 경우 */
	bool ShouldStartClimb(bool& bOutOverhang) const;
	void StartClimb(bool bOverhang);
	void TickClimb();
	void FinishClimb(bool bReachedTop);
	void SetAnimSpeedOverride(float InSpeed);

	// --- 낮은 천장(밑에 공간이 있는 물체) 회피 (설정: USurvivorMonsterSettings 의 Obstacle) ---
	/** 원하는 이동 방향 앞이 낮은 공간이면 옆으로 돌아가는 방향을 돌려준다 (갈 곳이 없으면 0) */
	FVector AvoidLowCeilings(const FVector& DesiredDirection, const AActor* InTarget);
	FVector FindCeilingDetour(const FVector& BlockedDirection, float ProbeDistance);

	/** 앞을 내다보는 거리: 캡슐 반지름 + LowCeilingLookAhead + 검사 간격 동안 움직이는 거리 */
	float GetCeilingProbeDistance() const;

	/**
	 * Point 의 수평 위치에서 발 높이(FeetZ) + 계단 높이부터 FeetZ + LowCeilingHeight 까지 위로 선을 쏴서
	 * 아래를 향한 면(물체 밑면)에 막히면 true. 몬스터를 막는 것만 보고, 폰(플레이어/몬스터)과 지형은 무시.
	 * 시작점이 이미 물체 속(벽/바위 안)이면 천장이 아니라 벽이므로 false.
	 */
	bool HasLowCeilingAt(const FVector& Point, float FeetZ) const;

	/** 내 발 높이 기준으로 Point 위가 낮은 공간인지 */
	bool IsLowCeilingAt(const FVector& Point) const;

	/** 마지막으로 부딪힌 벽의 수평 법선과 시각 */
	FVector LastWallNormal = FVector::ZeroVector;
	float LastWallHitTime = -1000.f;

	/** 벽 따라가기 방향: 0 = 안 함, 1 / -1 = 벽 기준 왼쪽/오른쪽 */
	int32 WallFollowSide = 0;
	float WallFollowStartTime = 0.f;

	/** 이번에 막혀서 돌아가기 시작한 시각 (방향을 바꿔도 유지, 벽에서 벗어나면 초기화) */
	float BlockedStartTime = 0.f;

	/** 오르기를 포기한 뒤 다음 우회에 쓸 방향 (0 = 자동, 한 번 쓰면 0) */
	int32 ForcedNextFollowSide = 0;

	bool bClimbing = false;
	FVector ClimbWallNormal = FVector::ZeroVector;
	float ClimbStartZ = 0.f;
	float ClimbStartTime = 0.f;
	float NextClimbAllowedTime = 0.f;

	/** 밑에 공간이 있는 물체의 가장자리를 오르는 중 (처음에는 앞이 비어 있으므로 막혔던 거리만큼 멀리 본다) */
	bool bClimbingOverhang = false;

	// 낮은 천장 검사 결과 (LowCeilingCheckInterval 동안, 방향이 비슷하면 재사용)
	float NextCeilingCheckTime = 0.f;
	float LastCeilingQueryTime = -1000.f;
	FVector CeilingCheckDirection = FVector::ZeroVector;
	FVector CeilingDetourDirection = FVector::ZeroVector;

	/** 가려던 방향이 낮은 공간에 막혀 돌아가는 중. 막힌 방향과 막히기 시작한 시각 (오래 막히면 오르기) */
	bool bCeilingBlocked = false;
	FVector CeilingBlockedDirection = FVector::ZeroVector;
	float CeilingBlockStartTime = 0.f;

	/** 돌아가는 쪽: 0 = 아직 안 정함, 1 / -1 = 왼쪽/오른쪽 (한동안 유지해서 좌우로 흔들리지 않게) */
	int32 CeilingDetourSide = 0;
	float CeilingDetourStartTime = 0.f;

	void Die(AActor* Killer);

	/** 대상의 체력 컴포넌트 (대상이 바뀔 때만 다시 찾는다) */
	USurvivorHealthComponent* GetTargetHealth(AActor* InTarget);
	void TickContactDamage(AActor* InTarget, const FVector& ToTarget);

	/** 쿨타임이 되면 쏜다. KeepDistance 안이라 제자리에 서 있어야 하면 true (그 프레임엔 추적 이동을 하지 않는다) */
	bool TickRangedAttack(AActor* InTarget, const FVector& ToTarget, float DeltaSeconds);
	bool HasLineOfSight(AActor* InTarget);
	void FireProjectile(AActor* InTarget);

	/** 쿨타임이 되면 대상 발밑(+주변)에 예고 장판을 깐다 */
	void TickAreaAttack(AActor* InTarget, const FVector& ToTarget);
	void FaceDirection(const FVector& Direction, float DeltaSeconds);
	void ApplyEquipment(const FSurvivorMonsterDefinition& Definition);

	// --- 공격 ---
	float ContactDamage = 0.f;
	float ContactInterval = 1.f;
	float ContactKnockback = 0.f;
	float NextContactDamageTime = 0.f;

	FSurvivorMonsterRangedAttack RangedAttack;
	float NextRangedAttackTime = 0.f;
	bool bHasSight = false;
	float NextSightCheckTime = 0.f;

	FSurvivorMonsterAreaAttack AreaAttack;
	float NextAreaAttackTime = 0.f;

	UPROPERTY(Transient)
	UMaterialInterface* AreaIndicatorMaterial = nullptr;

	UPROPERTY(Transient)
	UFXSystemAsset* AreaImpactEffect = nullptr;

	UPROPERTY(Transient)
	USoundBase* AreaImpactSound = nullptr;

	UPROPERTY(Transient)
	USoundBase* AreaWarningSound = nullptr;

	bool bIsBoss = false;

	// --- 넉백 ---
	float KnockbackPower = 0.f;
	float KnockbackResistance = 0.f;
	bool bKnockedBack = false;
	float KnockbackEndTime = 0.f;

	// --- 감속 (장판) ---
	/** 정의의 이동 속도 (감속 전) */
	float BaseMoveSpeed = 250.f;
	float SlowMultiplier = 1.f;
	float SlowEndTime = 0.f;

	/** MaxWalkSpeed = BaseMoveSpeed × SlowMultiplier */
	void UpdateMoveSpeed();

	UPROPERTY(Transient)
	UFXSystemAsset* RangedProjectileEffect = nullptr;

	UPROPERTY(Transient)
	UFXSystemAsset* RangedHitEffect = nullptr;

	UPROPERTY(Transient)
	USoundBase* RangedHitSound = nullptr;

	UPROPERTY(Transient)
	USoundBase* RangedFireSound = nullptr;

	/** 손에 든 무기 (정의에 EquipMesh 가 있을 때만 만든다) */
	UPROPERTY(Transient)
	UStaticMeshComponent* EquipComponent = nullptr;

	/** 보스 발밑 충돌 범위 원 (SetBoss 에서 만들고 죽으면 없앤다) */
	UPROPERTY(Transient)
	UDecalComponent* FootprintDecal = nullptr;

	void ShowBossFootprint();
	void HideBossFootprint();

	TWeakObjectPtr<AActor> TargetHealthOwner;
	TWeakObjectPtr<USurvivorHealthComponent> TargetHealth;

	float Health = 30.f;
	float MaxHealth = 30.f;
	int32 ExpReward = 1;
	bool bDead = false;

	UPROPERTY(Transient)
	UAnimSequence* DeathAnim = nullptr;

	FName MonsterId;
	TWeakObjectPtr<AActor> ChaseTarget;
	float DespawnDistanceSquared = 0.f;

	UPROPERTY(Transient)
	UAnimSequence* IdleAnim = nullptr;

	UPROPERTY(Transient)
	UAnimSequence* WalkAnim = nullptr;

	UPROPERTY(Transient)
	UAnimSequence* RunAnim = nullptr;

	/** 메시 스케일을 반영한 애니메이션 기준 속도 */
	float WalkReferenceSpeed = 180.f;
	float RunReferenceSpeed = 675.f;

	/** 발에서 보이는 몸 가운데까지 높이 (0 = 캡슐 반높이) */
	float BodyHalfHeight = 0.f;
};
