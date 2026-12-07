// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurvivorProjectile.generated.h"

class ASurvivorMonster;
class UFXSystemAsset;
class UFXSystemComponent;
class USurvivorWeaponComponent;

/** ASurvivorProjectile::Launch 인자 */
struct FSurvivorProjectileLaunchParams
{
	USurvivorWeaponComponent* WeaponComponent = nullptr;
	FName WeaponId;
	int32 WeaponLevel = 1;
	/** 따라갈 대상 (없으면 직선) */
	ASurvivorMonster* Target = nullptr;
	FVector Direction = FVector::ForwardVector;
	float Speed = 2500.f;
	float MaxDistance = 2500.f;
	float HitRadius = 40.f;
	/** 도/초 */
	float HomingRate = 0.f;
	/** 꼬리 FX (나이아가라 또는 캐스케이드) */
	UFXSystemAsset* TrailEffect = nullptr;
	/** 꼬리 FX 크기 (무기 등급의 FX 배율) */
	float EffectScale = 1.f;
	/** 맞았을 때 피해 배율 (여러 번 때리는 스킬은 1/N) */
	float DamageScale = 1.f;
};

/**
 * 무기 투사체 (나이아가라 또는 캐스케이드 FX 를 붙여 날아간다).
 * 충돌 컴포넌트 없이 매 프레임 이동 구간을 검사한다: 지형/건물(Visibility 채널)에 닿으면 터지고, 몬스터 캡슐에 닿으면 맞힌다.
 * 맞으면 USurvivorWeaponComponent::HandleProjectileImpact 가 피해/범위 피해를 처리한다.
 */
UCLASS(NotBlueprintable)
class SURVIVORARENA_API ASurvivorProjectile : public AActor
{
	GENERATED_BODY()

public:
	ASurvivorProjectile();

	void Launch(const FSurvivorProjectileLaunchParams& Params);

	virtual void Tick(float DeltaSeconds) override;

private:
	void Impact(ASurvivorMonster* HitMonster, const FVector& Location);

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	USceneComponent* Root = nullptr;

	/** Launch 에서 TrailEffect 종류에 맞게 만든다 */
	UPROPERTY(Transient)
	UFXSystemComponent* Trail = nullptr;

	TWeakObjectPtr<USurvivorWeaponComponent> WeaponComponent;
	TWeakObjectPtr<ASurvivorMonster> Target;
	FName WeaponId;
	int32 WeaponLevel = 1;
	FVector Direction = FVector::ForwardVector;
	float Speed = 2500.f;
	float RemainingDistance = 2500.f;
	float HitRadius = 40.f;
	float HomingRate = 0.f;
	float DamageScale = 1.f;
	bool bLaunched = false;
	bool bFinished = false;
};
