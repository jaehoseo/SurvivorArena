// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SurvivorProgressionSettings.generated.h"

/**
 * 레벨/경험치 곡선. 에디터의 [프로젝트 세팅 > 게임 > Survivor Progression] 에서 바꿀 수 있고,
 * Config/DefaultGame.ini 의 [/Script/SurvivorArena.SurvivorProgressionSettings] 섹션에 저장된다.
 *
 * - 레벨 0에서 시작, MaxLevel 에 도달하면 더 오르지 않는다.
 * - LevelsPerBand 개 레벨(0~6, 7~13, ...)이 같은 필요 경험치를 쓴다.
 * - 구간별 필요 경험치는 피보나치: FirstBandExp, SecondBandExp, 이후 앞 두 구간의 합 (10, 10, 20, 30, 50, 80, ...)
 * - 값이 매우 커지므로 int64 로 계산한다. (int64 범위를 넘으면 최대값으로 고정하고 경고)
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Survivor Progression"))
class SURVIVORARENA_API USurvivorProgressionSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USurvivorProgressionSettings();

	static const USurvivorProgressionSettings* Get() { return GetDefault<USurvivorProgressionSettings>(); }

	/** 최대 레벨 (시작 레벨은 0) */
	UPROPERTY(Config, EditAnywhere, Category = "Level", meta = (ClampMin = "1", ClampMax = "10000"))
	int32 MaxLevel = 400;

	/** 같은 필요 경험치를 쓰는 레벨 수 */
	UPROPERTY(Config, EditAnywhere, Category = "Level", meta = (ClampMin = "1"))
	int32 LevelsPerBand = 7;

	/** 첫 구간(레벨 0~6)의 레벨업 필요 경험치 */
	UPROPERTY(Config, EditAnywhere, Category = "Experience", meta = (ClampMin = "1"))
	int64 FirstBandExp = 10;

	/** 두 번째 구간(레벨 7~13)의 레벨업 필요 경험치. 세 번째 구간부터는 앞 두 구간의 합 */
	UPROPERTY(Config, EditAnywhere, Category = "Experience", meta = (ClampMin = "1"))
	int64 SecondBandExp = 10;

	/** Level -> Level + 1 에 필요한 경험치. 최대 레벨이면 0 */
	int64 GetExpToNextLevel(int32 Level) const;

	/** 레벨 0 에서 Level 이 되기까지 필요한 누적 경험치 */
	int64 GetTotalExpToReachLevel(int32 Level) const;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	void BuildTablesIfNeeded() const;

	/** [Level] = Level -> Level + 1 필요 경험치 (0 ~ MaxLevel-1) */
	mutable TArray<int64> ExpToNextTable;

	/** [Level] = 레벨 0 에서 Level 까지 누적 경험치 (0 ~ MaxLevel) */
	mutable TArray<int64> TotalExpTable;
};
