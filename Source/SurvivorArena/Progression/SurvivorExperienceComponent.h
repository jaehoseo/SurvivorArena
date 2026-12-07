// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SurvivorExperienceComponent.generated.h"

class USurvivorExperienceComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSurvivorExperienceChangedSignature, USurvivorExperienceComponent*, ExperienceComponent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSurvivorLevelUpSignature, int32, NewLevel);

/**
 * 플레이어 레벨과 경험치. (ASurvivorCharacter 에 붙어 있음)
 * 필요 경험치 곡선은 USurvivorProgressionSettings (프로젝트 세팅 > 게임 > Survivor Progression).
 *
 * - AddExp(): 같은 액터의 경험치 획득 스탯(ExpGain, 1.0 = 100%)을 곱해서 넣는다. 소수점 아래는 모아 뒀다가 다음에 더한다.
 *   남는 경험치는 다음 레벨로 이월되고, 한 번에 여러 레벨이 오를 수 있다.
 * - OnLevelUp: 오른 레벨마다 한 번씩 호출 (레벨업 보상 선택을 레벨 수만큼 띄울 수 있게)
 * - OnExperienceChanged: 레벨/경험치가 바뀔 때마다 (HUD 갱신용)
 * - 콘솔(테스트용): Survivor.AddExp <양>, Survivor.SetLevel <레벨>
 */
UCLASS(ClassGroup = (Survivor), meta = (BlueprintSpawnableComponent))
class SURVIVORARENA_API USurvivorExperienceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USurvivorExperienceComponent();

	/** 경험치 획득 (경험치 획득 배율 적용). 실제로 들어간 양을 돌려준다 */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Experience")
	int64 AddExp(int64 Amount);

	/** 지금 경험치 획득 배율 (스탯 ExpGain, 스탯 컴포넌트가 없으면 1) */
	UFUNCTION(BlueprintPure, Category = "Survivor|Experience")
	float GetExpGainMultiplier() const;

	/** 레벨을 직접 지정하고 경험치를 0으로 (테스트/디버그용, OnLevelUp 은 호출하지 않음) */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Experience")
	void SetPlayerLevel(int32 NewLevel);

	UFUNCTION(BlueprintPure, Category = "Survivor|Experience")
	int32 GetPlayerLevel() const { return PlayerLevel; }

	/** 현재 레벨에서 모은 경험치 */
	UFUNCTION(BlueprintPure, Category = "Survivor|Experience")
	int64 GetExp() const { return Exp; }

	/** 다음 레벨까지 필요한 경험치 (최대 레벨이면 0) */
	UFUNCTION(BlueprintPure, Category = "Survivor|Experience")
	int64 GetExpToNextLevel() const;

	/** 현재 레벨 진행도 0~1 (최대 레벨이면 1) */
	UFUNCTION(BlueprintPure, Category = "Survivor|Experience")
	float GetLevelProgress() const;

	UFUNCTION(BlueprintPure, Category = "Survivor|Experience")
	bool IsMaxLevel() const;

	/** 레벨 0부터 모은 총 경험치 */
	UFUNCTION(BlueprintPure, Category = "Survivor|Experience")
	int64 GetTotalExp() const;

	UPROPERTY(BlueprintAssignable, Category = "Survivor|Experience")
	FSurvivorExperienceChangedSignature OnExperienceChanged;

	UPROPERTY(BlueprintAssignable, Category = "Survivor|Experience")
	FSurvivorLevelUpSignature OnLevelUp;

	/** 플레이어 0 의 폰에서 찾는다 (콘솔 명령용) */
	static USurvivorExperienceComponent* FindForLocalPlayer(const UObject* WorldContextObject);

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Experience")
	int32 PlayerLevel = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor|Experience")
	int64 Exp = 0;

	/** 배율을 곱하고 남은 소수점 아래 경험치 */
	double ExpRemainder = 0.0;

	/** 배율 적용 후 실제로 넣는다 */
	void AddExpInternal(int64 Amount);
};
