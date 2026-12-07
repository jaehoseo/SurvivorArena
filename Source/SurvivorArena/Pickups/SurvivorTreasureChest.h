// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/SoftObjectPath.h"
#include "SurvivorTreasureChest.generated.h"

class APawn;
class UFXSystemComponent;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;
class USurvivorHealthComponent;
struct FSurvivorChestEffect;

/**
 * 보스를 잡으면 그 자리에 나타나는 보물 상자 (설정: USurvivorPickupSettings 의 Chest).
 *
 * 1) 보스가 쓰러지고 ChestAppearDelay 뒤 땅에서 솟으며 커졌다가 제 크기로 (금빛 섬광 + 소리)
 * 2) 놓여 있는 동안: 제자리에서 돌며 위아래로 떠다니고, 빛기둥/반짝이/빛무리 이펙트 + 맥박처럼 밝아지는 금빛 조명
 * 3) 플레이어가 닿으면 (빨려 오지 않는다): 여는 섬광/소리, ChestOpenDelay 동안 플레이어 무적 → ASurvivorPlayerController::OpenTreasureChest
 *    (게임 정지 + 무작위 강화 + 보상 창)
 * 4) 보상 창의 [확인] 뒤 FinishOpen: 줄어들며 사라진다
 * 충돌은 없다 (몬스터/투사체/카메라 가림 검사에 걸리지 않는다).
 */
UCLASS(NotPlaceable)
class SURVIVORARENA_API ASurvivorTreasureChest : public AActor
{
	GENERATED_BODY()

public:
	ASurvivorTreasureChest();

	/** 보스가 쓰러진 자리 (캡슐 가운데) 아래 땅에 상자를 놓는다 */
	static ASurvivorTreasureChest* SpawnAt(UWorld* World, const FVector& Location);

	virtual void Tick(float DeltaSeconds) override;

	/** 보상 창을 닫았을 때 (컨트롤러가 부른다): 무적을 풀고 사라지기 시작한다 */
	void FinishOpen();

	/** 아직 열리지 않았는지 */
	bool IsClosed() const { return State == EChestState::Waiting || State == EChestState::Appearing || State == EChestState::Idle; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EChestState : uint8
	{
		/** 보스가 쓰러지는 동안 숨어 있다 */
		Waiting,
		Appearing,
		Idle,
		/** 닿았다: 여는 연출 중 */
		Opening,
		/** 보상 창이 떠 있다 */
		Rewarding,
		Vanishing,
	};

	void StartAppear();
	void StartOpen(APawn* Player);
	/** false: StartOpen 에서 켠 무적을 끈다 (판이 끝났으면 그대로) */
	void SetPlayerInvulnerable(bool bInvulnerable);
	/** 돌기/떠다니기/조명 맥박. HeightScale = 띄우는 높이 배율 (솟아오를 때), LightScale = 조명 밝기 배율 */
	void UpdateIdleMotion(float DeltaSeconds, float HeightScale, float LightScale);
	void SpawnEffects(const TArray<FSurvivorChestEffect>& Effects);
	void PlaySound(const FSoftObjectPath& SoundPath) const;

	/** 바닥 가운데 (돌고 떠다니는 것은 MeshPivot) */
	UPROPERTY(VisibleAnywhere, Category = "Chest")
	USceneComponent* Root = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Chest")
	USceneComponent* MeshPivot = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Chest")
	UStaticMeshComponent* Mesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Chest")
	UPointLightComponent* Light = nullptr;

	/** 놓여 있는 동안 도는 이펙트 (ChestIdleEffects 순서) */
	UPROPERTY(Transient)
	TArray<UFXSystemComponent*> IdleEffects;

	EChestState State = EChestState::Waiting;
	float StateTime = 0.f;
	/** 떠다니기/돌기/조명 맥박 시간 */
	float MotionTime = 0.f;
	float SpinYaw = 0.f;

	/** 여는 동안 무적으로 만든 플레이어 체력 (풀 때 쓴다) */
	TWeakObjectPtr<USurvivorHealthComponent> InvulnerableHealth;
};
