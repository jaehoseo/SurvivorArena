// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurvivorBossSanctuary.generated.h"

class UFXSystemComponent;
class UNiagaraComponent;
class UParticleSystemComponent;
class UStaticMeshComponent;

/**
 * 보스 성소. 보스 시각보다 먼저 나타나 빛기둥 FX 로 자리를 알리고, 시각이 되면 그 앞에서 보스가 나온다 (ASurvivorMonsterSpawner).
 * - 스포너가 플레이어에게서 SanctuaryMinDistance~MaxDistance 떨어진 곳에 세운다 ([프로젝트 세팅 > 게임 > Survivor Monsters] 의 Boss|Sanctuary)
 * - 맵에 직접 배치해 둘 수도 있다: 플레이어에게서 거리가 맞는 배치된 성소가 있으면 새로 세우지 않고 그것을 쓴다 (보스를 잡아도 남는다)
 * - 메시를 정하지 않았으면 설정의 SanctuaryMesh (기본: KayKit 장식 기둥, 사실적 스타일은 Paragon 석상)
 */
UCLASS()
class SURVIVORARENA_API ASurvivorBossSanctuary : public AActor
{
	GENERATED_BODY()

public:
	ASurvivorBossSanctuary();

	virtual void Tick(float DeltaSeconds) override;

	/** 보스를 부르기 시작: 빛기둥 FX 를 켠다 */
	void BeginAwakening();

	/** 보스가 나왔다: 보스 발밑에 소환 FX 를 띄우고 빛기둥은 끈다 */
	void NotifyBossSummoned(const FVector& BossFeetLocation);

	/** 보스를 잡았다: FX 를 끄고, 스포너가 세운 성소면 SanctuaryLingerTime 뒤 사라진다 */
	void Dismiss();

	bool IsAwake() const { return bAwake; }

	/** 스포너가 세운 성소인지 (맵에 배치한 성소는 false) */
	bool IsSpawnedBySpawner() const { return bSpawnedBySpawner; }
	void MarkSpawnedBySpawner() { bSpawnedBySpawner = true; }

	/** 메시가 차지하는 수평 반경 (cm). 보스는 이 바깥에 세운다 */
	float GetFootprintRadius() const;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Sanctuary")
	USceneComponent* Root = nullptr;

	/** 비워 두면 설정의 SanctuaryMesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sanctuary")
	UStaticMeshComponent* MeshComponent = nullptr;

	/** 깨어나 있는 동안의 FX (빛기둥). 설정의 FX 가 나이아가라일 때 */
	UPROPERTY(VisibleAnywhere, Category = "Sanctuary")
	UNiagaraComponent* IdleEffect = nullptr;

	/** 설정의 FX 가 캐스케이드일 때 (처음 깨어날 때 만든다) */
	UPROPERTY(Transient)
	UParticleSystemComponent* CascadeIdleEffect = nullptr;

	/** 지금 쓰는 쪽 (IdleEffect 또는 CascadeIdleEffect) */
	UPROPERTY(Transient)
	UFXSystemComponent* ActiveIdleEffect = nullptr;

private:
	void ApplySettingsMesh();
	void RestartIdleEffect();
	void StopIdleEffect();

	bool bAwake = false;
	bool bSpawnedBySpawner = false;
	/** 반복이 아닌 빛기둥 FX 를 다시 켤 시각 */
	float NextIdleEffectTime = 0.f;
};
