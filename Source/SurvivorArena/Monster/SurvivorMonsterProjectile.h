// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurvivorMonsterProjectile.generated.h"

class UFXSystemAsset;
class UFXSystemComponent;
class USoundBase;

/** ASurvivorMonsterProjectile::Launch 인자 */
struct FSurvivorMonsterProjectileParams
{
	/** 맞힐 대상 (보통 플레이어). 다른 액터에는 맞지 않는다 */
	AActor* Target = nullptr;
	float Damage = 0.f;
	/** 맞으면 대상을 진행 방향으로 밀어내는 거리 (cm, 쏜 몬스터의 넉백 강도 적용 후. 대상의 넉백 저항은 대상 쪽에서) */
	float Knockback = 0.f;
	FVector Direction = FVector::ForwardVector;
	float Speed = 1500.f;
	float MaxDistance = 2000.f;
	/** 대상 캡슐 반경에 더하는 판정 반경 */
	float Radius = 25.f;
	/** 도/초 (0 = 직선) */
	float HomingRate = 0.f;
	/** 꼬리 / 맞았을 때 FX (나이아가라 또는 캐스케이드) */
	UFXSystemAsset* TrailEffect = nullptr;
	UFXSystemAsset* HitEffect = nullptr;
	USoundBase* HitSound = nullptr;
};

/**
 * 몬스터가 쏘는 투사체 (원거리 몬스터).
 * 충돌 컴포넌트 없이 매 프레임 이동 구간을 검사한다: 대상(플레이어) 캡슐에 닿으면 대상의 체력 컴포넌트에 피해 + 넉백,
 * 지형/건물(Visibility 채널을 막는 것)에 닿거나 MaxDistance 를 날아가면 사라진다. 다른 몬스터는 통과한다.
 */
UCLASS(NotBlueprintable)
class SURVIVORARENA_API ASurvivorMonsterProjectile : public AActor
{
	GENERATED_BODY()

public:
	ASurvivorMonsterProjectile();

	void Launch(const FSurvivorMonsterProjectileParams& Params);

	virtual void Tick(float DeltaSeconds) override;

private:
	void Impact(bool bHitTarget, const FVector& Location);

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	USceneComponent* Root = nullptr;

	/** Launch 에서 TrailEffect 종류에 맞게 만든다 */
	UPROPERTY(Transient)
	UFXSystemComponent* Trail = nullptr;

	UPROPERTY(Transient)
	UFXSystemAsset* HitEffect = nullptr;

	UPROPERTY(Transient)
	USoundBase* HitSound = nullptr;

	TWeakObjectPtr<AActor> Target;
	float Damage = 0.f;
	float Knockback = 0.f;
	FVector Direction = FVector::ForwardVector;
	float Speed = 1500.f;
	float RemainingDistance = 2000.f;
	float Radius = 25.f;
	float HomingRate = 0.f;
	bool bLaunched = false;
	bool bFinished = false;
};
