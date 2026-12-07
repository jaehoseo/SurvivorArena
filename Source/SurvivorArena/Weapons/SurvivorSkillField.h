// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Weapons/SurvivorSkillDatabase.h"
#include "SurvivorSkillField.generated.h"

class ASurvivorMonster;
class UAudioComponent;
class UFXSystemAsset;
class UFXSystemComponent;
class USurvivorWeaponComponent;

/**
 * FX 도우미: 나이아가라(UNiagaraSystem)와 캐스케이드(UParticleSystem, 예: Paragon 에셋) 둘 다 받는다.
 * 코드는 공통 부모 UFXSystemAsset / UFXSystemComponent 로 다루고, 띄울 때만 종류에 맞는 함수를 부른다.
 */
namespace SurvivorFxUtil
{
	/** 이미 메모리에 있는 FX (ResolveObject). 나이아가라/캐스케이드가 아니면 nullptr */
	SURVIVORARENA_API UFXSystemAsset* Resolve(const FSoftObjectPath& Path);

	/** FX 를 불러온다 (TryLoad) */
	SURVIVORARENA_API UFXSystemAsset* Load(const FSoftObjectPath& Path);

	/** 반복 FX 인지 (나이아가라 IsLooping / 캐스케이드 bAnyEmitterLoopsForever) */
	SURVIVORARENA_API bool IsLooping(UFXSystemAsset* System);

	/** 그 자리에 띄운다. bPooled = 끝나면 풀로 돌려보낸다 (AutoRelease) */
	SURVIVORARENA_API UFXSystemComponent* SpawnAtLocation(const UObject* WorldContext, UFXSystemAsset* System, const FVector& Location,
		const FRotator& Rotation = FRotator::ZeroRotator, const FVector& Scale = FVector(1.f), bool bAutoDestroy = true, bool bAutoActivate = true,
		bool bPooled = false);

	/** 컴포넌트(소켓)에 붙여 띄운다 */
	SURVIVORARENA_API UFXSystemComponent* SpawnAttached(UFXSystemAsset* System, USceneComponent* AttachTo, FName Socket, const FVector& Location,
		const FRotator& Rotation, const FVector& Scale, EAttachLocation::Type LocationType, bool bAutoDestroy, bool bAutoActivate = true,
		bool bPooled = false);

	/** 데이터의 FX 파라미터를 Niagara 유저 파라미터로 (나이아가라 FX 에만, 캐스케이드는 건너뛴다) */
	SURVIVORARENA_API void ApplyParams(UFXSystemComponent* Component, const TArray<FSurvivorFxParam>& Params);

	/**
	 * 소켓이 달린 뼈의 기준 자세 배율 (뿌리 뼈부터 곱한 값, 컴포넌트 배율은 뺌).
	 * KayKit 뼈대는 뿌리 뼈(Rig_Medium)에 x100 배율이 있어 소켓에 그냥 붙이면 장비/FX 가 100배로 커진다
	 * → 붙일 때 상대 위치/배율을 이 값으로 나눈다. 스켈레탈 메시가 아니거나 소켓이 없으면 (1,1,1)
	 */
	SURVIVORARENA_API FVector GetSocketBoneScale(const USceneComponent* Parent, FName Socket);
}

/** ASurvivorSkillField::Init 인자 */
struct FSurvivorSkillFieldParams
{
	USurvivorWeaponComponent* WeaponComponent = nullptr;
	FName WeaponId;
	/** 무기 레벨 보너스의 피해 배율 */
	float Power = 1.f;
	/** 크기 배율 (설정 × 레벨 보너스의 범위 증가) */
	float RangeScale = 1.f;
	/** 지속 시간 배율 */
	float DurationScale = 1.f;
};

/**
 * 장판. 놓인 자리에서 지속 시간 동안 범위 안의 적에게 틱마다 피해를 주고 이동 속도를 줄인다.
 * - 모양: Sphere(원), Box(사각형, 앞 = 액터 정면), Ring(고리). 판정에 몬스터 캡슐 반경만큼 여유를 준다
 * - 피해는 USurvivorWeaponComponent::ApplyFieldDamage (치명타/피해 보너스/처치 수 집계, 넉백 없음)
 * - 끝나면 FX 를 끄고 FieldFadeOutTime 뒤 사라진다
 */
UCLASS(NotBlueprintable)
class SURVIVORARENA_API ASurvivorSkillField : public AActor
{
	GENERATED_BODY()

public:
	ASurvivorSkillField();

	/** 스폰한 다음 바로 부른다 (위치/방향은 스폰할 때 준 값) */
	void Init(const FSurvivorSkillFieldData& InData, const FSurvivorSkillFieldParams& Params);

	virtual void Tick(float DeltaSeconds) override;

	/** Location(몬스터 중심)이 장판 안인지. Radius = 몬스터 캡슐 반경 (그만큼 여유) */
	bool IsInside(const FVector& Location, float Radius) const;

private:
	void ApplyDamageTick();
	void ApplySlowTick();
	void Expire();

	/** 장판 안의 살아 있는 몬스터 (가까운 순, 최대 MaxCount) */
	void GatherVictims(TArray<ASurvivorMonster*>& OutVictims, int32 MaxCount) const;

	/** Range[Index] (배율 적용, 없으면 0) */
	float GetScaledRange(int32 Index) const { return ScaledRange.IsValidIndex(Index) ? ScaledRange[Index] : 0.f; }

	UPROPERTY(VisibleAnywhere, Category = "Field")
	USceneComponent* Root = nullptr;

	UPROPERTY(Transient)
	UFXSystemComponent* FxComponent = nullptr;

	UPROPERTY(Transient)
	UAudioComponent* SoundComponent = nullptr;

	TWeakObjectPtr<USurvivorWeaponComponent> WeaponComponent;
	FName WeaponId;
	FSurvivorSkillFieldData Data;
	float Power = 1.f;
	TArray<float> ScaledRange;
	/** 높이 차이 허용 (cm) */
	float HeightTolerance = 300.f;
	float RemainingLife = 0.f;
	float TickInterval = 1.f;
	float DamageTimer = 0.f;
	float SlowTimer = 0.f;
	bool bExpired = false;
};
