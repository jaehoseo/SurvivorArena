// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SurvivorHealthComponent.generated.h"

class USurvivorHealthComponent;
class USurvivorStatComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FSurvivorHealthChangedSignature, USurvivorHealthComponent*, HealthComponent, float, Health, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSurvivorDeathSignature, USurvivorHealthComponent*, HealthComponent, AActor*, Killer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FSurvivorDamageTakenSignature, USurvivorHealthComponent*, HealthComponent, float, Damage, bool, bDodged, AActor*, DamageInstigator);

/**
 * 현재 체력. 같은 액터의 USurvivorStatComponent 에서 최대 체력/방어력/초당 재생을 읽는다.
 * - ApplyDamage(): 회피 확률(Dodge)로 막지 못하면 받는 피해 = max(피해 × (1 - 받는 피해 감소) - 방어력, 최소 피해)
 *   (최소 피해: 프로젝트 세팅 > 게임 > Survivor Stats > Combat)
 * - 초당 체력 재생: 살아 있고 체력이 덜 찼을 때 매 프레임 (일시정지 중에는 멈춤)
 * - 최대 체력이 오르면 오른 만큼 현재 체력도 오르고, 내리면 최대치로 잘린다
 * - 피해를 받거나 회피할 때마다 OnDamageTaken (데미지 숫자 표시용), 체력이 0 이 되면 OnDeath
 *   (플레이어 사망 처리: ASurvivorCharacter 가 쓰러지고 ASurvivorPlayerController 가 결과 화면)
 * - 콘솔(테스트용): Survivor.Damage <피해>, Survivor.Heal [양] (양을 빼면 가득)
 */
UCLASS(ClassGroup = (Survivor), meta = (BlueprintSpawnableComponent))
class SURVIVORARENA_API USurvivorHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USurvivorHealthComponent();

	/** 방어력을 적용해 체력을 깎는다. 실제로 깎인 양을 돌려준다 */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Health")
	float ApplyDamage(float RawDamage, AActor* DamageInstigator = nullptr);

	/** 회복. 실제로 오른 양을 돌려준다 */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Health")
	float Heal(float Amount);

	/** 최대 체력으로 채우고 살린다 */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Health")
	void ResetToFull();

	UFUNCTION(BlueprintPure, Category = "Survivor|Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Survivor|Health")
	float GetMaxHealth() const;

	/** 0~1 */
	UFUNCTION(BlueprintPure, Category = "Survivor|Health")
	float GetHealthPercent() const;

	UFUNCTION(BlueprintPure, Category = "Survivor|Health")
	bool IsDead() const { return bDead; }

	/** 무적: 켜져 있으면 ApplyDamage 가 아무것도 하지 않는다 (스테이지 클리어 후 결과 화면까지 등) */
	void SetInvulnerable(bool bInInvulnerable) { bInvulnerable = bInInvulnerable; }
	bool IsInvulnerable() const { return bInvulnerable; }

	/** 방어력 공식: max(피해 - 방어력, 최소 피해). 피해가 0 이하이면 0 */
	UFUNCTION(BlueprintPure, Category = "Survivor|Health")
	static float CalculateDamageTaken(float RawDamage, float Defense);

	UPROPERTY(BlueprintAssignable, Category = "Survivor|Health")
	FSurvivorHealthChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Survivor|Health")
	FSurvivorDeathSignature OnDeath;

	/** 피해를 받았거나(Damage = 실제로 깎인 양) 회피했을 때 (bDodged, Damage = 0) */
	UPROPERTY(BlueprintAssignable, Category = "Survivor|Health")
	FSurvivorDamageTakenSignature OnDamageTaken;

	/** 플레이어 0 의 폰에서 찾는다 (콘솔 명령용) */
	static USurvivorHealthComponent* FindForLocalPlayer(const UObject* WorldContextObject);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleStatChanged(USurvivorStatComponent* StatComponent, FName StatId, float NewValue, float OldValue);

	float GetStat(FName StatId) const;
	void SetHealth(float NewHealth);

	UPROPERTY(Transient)
	USurvivorStatComponent* Stats = nullptr;

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Health")
	float Health = 0.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Health")
	bool bDead = false;

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Health")
	bool bInvulnerable = false;
};
