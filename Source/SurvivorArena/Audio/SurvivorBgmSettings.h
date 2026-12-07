// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "SurvivorBgmSettings.generated.h"

class USoundBase;
class UWorld;

/** 지금 어떤 상황의 BGM이 나오고 있는지 */
UENUM(BlueprintType)
enum class ESurvivorBgmType : uint8
{
	None,
	Stage		UMETA(DisplayName = "Stage (Normal)"),
	StageBoss	UMETA(DisplayName = "Stage Boss"),
	FinalBoss	UMETA(DisplayName = "Final Boss"),
};

/** 곡 하나와 재생 방식 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorBgmTrack
{
	GENERATED_BODY()

	/** 재생할 음악 (SoundCue 또는 SoundWave). 비워두면 이 상황에서는 음악을 바꾸지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	TSoftObjectPtr<USoundBase> Sound;

	/** 볼륨 배율 (사운드 에셋 자체 볼륨에 곱해진다) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float Volume = 1.f;

	/** 이 곡이 시작될 때 페이드 인 시간(초) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM", meta = (ClampMin = "0.0", UIMax = "10.0"))
	float FadeInTime = 2.f;

	/** 이 곡이 다른 곡으로 바뀌거나 멈출 때 페이드 아웃 시간(초) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM", meta = (ClampMin = "0.0", UIMax = "10.0"))
	float FadeOutTime = 2.f;

	bool IsSet() const { return !Sound.IsNull(); }
};

/** 스테이지 하나의 BGM 묶음 (일반 + 보스전) */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorStageBgm
{
	GENERATED_BODY()

	/** 스테이지 이름. 코드/블루프린트/콘솔에서 이 이름으로 스테이지를 지정한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	FName StageId;

	/** 이 맵으로 게임이 시작되면 이 스테이지의 일반 BGM을 자동 재생한다 (비워도 됨) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	TSoftObjectPtr<UWorld> Map;

	/** 스테이지 일반 BGM */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	FSurvivorBgmTrack Normal;

	/** 스테이지 보스전 BGM */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	FSurvivorBgmTrack Boss;
};

/**
 * BGM 설정. 에디터의 [프로젝트 세팅 > 게임 > Survivor BGM] 에서 에셋을 골라 바꿀 수 있고,
 * 값은 Config/DefaultGame.ini 의 [/Script/SurvivorArena.SurvivorBgmSettings] 섹션에 저장된다.
 * 재생은 USurvivorBgmSubsystem 이 담당한다.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Survivor BGM"))
class SURVIVORARENA_API USurvivorBgmSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USurvivorBgmSettings();

	/** 스테이지별 일반 BGM / 보스전 BGM */
	UPROPERTY(Config, EditAnywhere, Category = "Stages", meta = (TitleProperty = "StageId"))
	TArray<FSurvivorStageBgm> Stages;

	/** 최종 보스전 BGM */
	UPROPERTY(Config, EditAnywhere, Category = "Final Boss")
	FSurvivorBgmTrack FinalBoss;

	/** 모든 BGM에 곱해지는 전체 볼륨 */
	UPROPERTY(Config, EditAnywhere, Category = "General", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float MasterVolume = 1.f;

	/** 게임 일시정지 중(레벨업 선택 등)에도 BGM을 계속 재생 */
	UPROPERTY(Config, EditAnywhere, Category = "General")
	bool bPlayWhilePaused = true;

	static const USurvivorBgmSettings* Get() { return GetDefault<USurvivorBgmSettings>(); }

	const FSurvivorStageBgm* FindStage(FName StageId) const;

	/** MapPackageName 예: /Game/Art/LowPoly/Maps/ForestClearing */
	const FSurvivorStageBgm* FindStageForMap(const FString& MapPackageName) const;
};
