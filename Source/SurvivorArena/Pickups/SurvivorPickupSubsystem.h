// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Pickups/SurvivorPickup.h"
#include "SurvivorPickupSubsystem.generated.h"

class APawn;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USoundBase;
class UTexture;

/**
 * 땅에 떨어진 아이템 (ASurvivorPickup) 을 만들고, 플레이어 쪽으로 끌어오고, 닿으면 효과를 준다. 규칙은 USurvivorPickupSettings.
 * 게임 월드마다 하나 (게임이 멈추면 같이 멈춘다).
 *
 * - DropMonsterLoot: 몬스터가 죽은 자리에 경험치 보석 + 확률로 자석/음식 (ASurvivorMonster::Die)
 * - 매 틱: 로컬 플레이어(쓰러지지 않은)와 수평 거리가 AttractRadius 안이면 빨려 오기 시작 (반대쪽으로 살짝 튀었다가 가속),
 *   CollectRadius 안이면 얻는다. 경험치 = USurvivorExperienceComponent::AddExp (경험치 획득 스탯 적용), 음식 = 체력 회복,
 *   자석 = AttractAllExperience (맵의 모든 경험치 보석이 빨려 온다)
 * - 경험치 보석이 MaxExpGems 개를 넘으면 새로 만들지 않고 가장 가까운 보석에 더한다 (양이 커지면 더 큰 단계 그림)
 * - 콘솔(테스트용): Survivor.Pickup.Drop <Exp|Magnet|Food> [경험치], Survivor.Pickup.Magnet
 */
UCLASS()
class SURVIVORARENA_API USurvivorPickupSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;

	/** 몬스터가 죽은 자리 (캡슐 가운데) 에 경험치 보석 (ExpAmount > 0 이면) + 확률로 자석 / 음식 */
	void DropMonsterLoot(const FVector& Location, int32 ExpAmount);

	/**
	 * Location 아래 땅에 경험치 보석. 보석이 MaxExpGems 개를 넘으면 근처(ExpGemMergeRadius) 보석에 더하고 그 보석을 돌려준다.
	 * 근처에 없으면 플레이어에게서 가장 먼 보석을 거둬 그 경험치까지 여기에 새 보석으로 (경험치는 사라지지 않는다)
	 */
	ASurvivorPickup* SpawnExperience(const FVector& Location, int32 Amount);

	/** Location 아래 땅에 자석 / 음식 */
	ASurvivorPickup* SpawnItem(ESurvivorPickupType Type, const FVector& Location);

	/** 맵의 모든 경험치 보석이 플레이어에게 빨려 온다 (자석) */
	void AttractAllExperience();

	int32 GetNumPickups() const { return Pickups.Num(); }

	/** 땅에 있는 아이템 전부 (미니맵) */
	const TArray<ASurvivorPickup*>& GetPickups() const { return Pickups; }

protected:
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
	ASurvivorPickup* SpawnPickup(ESurvivorPickupType Type, const FVector& Location, int32 ExpAmount);

	/** 종류/경험치 양에 맞는 그림을 끼우고 땅 위에 띄운다 */
	void ApplyVisual(ASurvivorPickup& Pickup);

	/** 빨려 오기 시작 (반대쪽으로 튀는 속도부터) */
	void StartAttract(ASurvivorPickup& Pickup) const;

	/** 효과를 주고 아이템을 없앤다 */
	void Collect(ASurvivorPickup& Pickup, APawn& Player);

	/** 텍스처를 그리는 머티리얼 (텍스처마다 하나씩 만들어 같이 쓴다) */
	UMaterialInterface* GetSpriteMaterial(const FSoftObjectPath& TexturePath);

	USoundBase* LoadSound(const FSoftObjectPath& SoundPath);

	void PlayPickupSound(const FSoftObjectPath& SoundPath, float Volume);

	UPROPERTY(Transient)
	TArray<ASurvivorPickup*> Pickups;

	/** 텍스처 경로 → 그 텍스처를 끼운 머티리얼 */
	UPROPERTY(Transient)
	TMap<FName, UMaterialInstanceDynamic*> SpriteMaterials;

	/** 불러 둔 사운드 (경로 → 사운드, GC 방지) */
	UPROPERTY(Transient)
	TMap<FName, USoundBase*> LoadedSounds;

	/** 마지막으로 경험치 보석 소리를 낸 월드 시간 */
	float LastExpSoundTime = -1000.f;
};
