// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurvivorPickup.generated.h"

class UMaterialBillboardComponent;

UENUM(BlueprintType)
enum class ESurvivorPickupType : uint8
{
	/** 경험치 보석 */
	Experience,
	/** 맵의 모든 경험치 보석을 끌어온다 */
	Magnet,
	/** 체력 회복 */
	Food,
};

/**
 * 땅에 떨어진 아이템 하나 (경험치 보석 / 자석 / 음식). 그림은 늘 카메라를 향하는 판(UMaterialBillboardComponent)이고 충돌은 없다.
 * 만들기, 움직이기, 줍기는 모두 USurvivorPickupSubsystem 이 한다 (이 액터는 틱하지 않는다).
 */
UCLASS(NotPlaceable)
class SURVIVORARENA_API ASurvivorPickup : public AActor
{
	GENERATED_BODY()

public:
	ASurvivorPickup();

	ESurvivorPickupType GetPickupType() const { return PickupType; }

	/** 경험치 보석에 든 경험치 */
	int32 GetExpAmount() const { return ExpAmount; }

	/** 플레이어에게 빨려 가는 중인지 */
	bool IsAttracting() const { return bAttracting; }

private:
	friend class USurvivorPickupSubsystem;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	UMaterialBillboardComponent* Billboard = nullptr;

	ESurvivorPickupType PickupType = ESurvivorPickupType::Experience;
	int32 ExpAmount = 0;

	bool bAttracting = false;
	/** 빨려 가는 속도 (처음엔 음수 = 플레이어 반대쪽으로 튄다) */
	float AttractSpeed = 0.f;

	/** 땅 높이 (그림 크기가 바뀌면 다시 띄운다) */
	float GroundZ = 0.f;
	/** 가만히 있을 때 자리 (그림 가운데) */
	FVector RestLocation = FVector::ZeroVector;
	/** 떠다니는 시작 위상 (아이템마다 다르게) */
	float BobPhase = 0.f;
};
