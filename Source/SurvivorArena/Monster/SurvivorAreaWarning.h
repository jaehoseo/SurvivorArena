// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurvivorAreaWarning.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UFXSystemAsset;
class UMaterialInterface;
class USceneComponent;
class USoundBase;

/** ASurvivorAreaWarning::Begin 인자 */
struct FSurvivorAreaWarningParams
{
	/** 맞힐 대상 (보통 플레이어). 다른 액터에는 피해를 주지 않는다 */
	AActor* Target = nullptr;
	/** 피해를 준 쪽 (몬스터) */
	AActor* DamageInstigator = nullptr;
	float Damage = 0.f;
	float Radius = 300.f;
	float WarningTime = 1.5f;
	/** 넉백 거리 (공격자 넉백 강도 적용 후. 대상의 넉백 저항은 대상 쪽에서) */
	float Knockback = 0.f;
	UMaterialInterface* IndicatorMaterial = nullptr;
	FLinearColor IndicatorColor = FLinearColor(5.f, 0.075f, 0.075f, 1.f);
	/** 나이아가라 또는 캐스케이드 */
	UFXSystemAsset* ImpactEffect = nullptr;
	float ImpactEffectScale = 1.f;
	USoundBase* ImpactSound = nullptr;
};

/**
 * 예고 장판 (보스 범위 공격).
 * 바닥에 원형 예고 데칼(M_Indicator: 가운데부터 차오름)을 깔고, WarningTime 뒤 범위 안의 대상에게 피해 + 바깥쪽 넉백,
 * 터지는 FX/소리를 낸 뒤 잠깐 사라지며 없어진다. 일시정지 중에는 멈춘다 (액터 Tick).
 */
UCLASS(NotBlueprintable)
class SURVIVORARENA_API ASurvivorAreaWarning : public AActor
{
	GENERATED_BODY()

public:
	ASurvivorAreaWarning();

	/** Location 아래 바닥을 찾아 예고를 시작한다 */
	void Begin(const FVector& Location, const FSurvivorAreaWarningParams& Params);

	virtual void Tick(float DeltaSeconds) override;

	/** 예고가 사라지는 시간 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "Warning", meta = (ClampMin = "0.0", Units = "s"))
	float FadeOutTime = 0.25f;

	/** 데칼이 위아래로 덮는 두께 (cm). 경사/턱이 있어도 보이게 */
	UPROPERTY(EditDefaultsOnly, Category = "Warning", meta = (ClampMin = "10.0", Units = "cm"))
	float DecalDepth = 400.f;

	/** 대상과 원 중심의 높이 차가 이보다 크면 맞지 않는다 (cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Warning", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxHitHeight = 300.f;

private:
	void Explode();
	void SetIndicatorParams(float Progress, float Opacity);

	UPROPERTY(VisibleAnywhere, Category = "Warning")
	USceneComponent* Root = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Warning")
	UDecalComponent* Decal = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* IndicatorMaterialInstance = nullptr;

	UPROPERTY(Transient)
	UFXSystemAsset* ImpactEffect = nullptr;

	UPROPERTY(Transient)
	USoundBase* ImpactSound = nullptr;

	TWeakObjectPtr<AActor> Target;
	TWeakObjectPtr<AActor> DamageInstigator;
	float Damage = 0.f;
	float Radius = 300.f;
	float WarningTime = 1.5f;
	float Knockback = 0.f;
	float ImpactEffectScale = 1.f;
	FLinearColor IndicatorColor = FLinearColor(5.f, 0.075f, 0.075f, 1.f);
	float Elapsed = 0.f;
	bool bStarted = false;
	bool bExploded = false;
};
