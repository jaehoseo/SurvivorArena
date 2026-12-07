// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "SurvivorLoadingSettings.generated.h"

class UTexture2D;
class UWorld;

/** 맵 하나의 로딩 화면 (제목 + 배경 그림) */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorLoadingScreenInfo
{
	GENERATED_BODY()

	/** 이 맵을 불러올 때 사용 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loading")
	TSoftObjectPtr<UWorld> Map;

	/** 로딩 화면 왼쪽 아래에 크게 표시할 이름 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loading")
	FText Title;

	/** 배경 그림. 비우면 DefaultBackground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loading")
	TSoftObjectPtr<UTexture2D> Background;
};

/**
 * 로딩 화면 설정. 에디터의 [프로젝트 세팅 > 게임 > Survivor Loading] 에서 바꿀 수 있다.
 *
 * 타이틀에서 '게임 시작'을 누르면 로딩 화면을 띄운 뒤 맵을 열고, 맵이 열린 뒤에도
 * 주변 지형(월드 컴포지션 타일) 스트리밍이 끝나고 캐릭터가 땅에 내려설 때까지 로딩 화면을 유지한다.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Survivor Loading"))
class SURVIVORARENA_API USurvivorLoadingSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USurvivorLoadingSettings();

	static const USurvivorLoadingSettings* Get() { return GetDefault<USurvivorLoadingSettings>(); }

	/** 맵별 로딩 화면 */
	UPROPERTY(Config, EditAnywhere, Category = "Screen")
	TArray<FSurvivorLoadingScreenInfo> Screens;

	/** 목록에 없는 맵, 또는 배경을 비운 항목에 쓰는 배경 그림 */
	UPROPERTY(Config, EditAnywhere, Category = "Screen")
	TSoftObjectPtr<UTexture2D> DefaultBackground;

	/** true 면 맵을 연 뒤 요청된 레벨 스트리밍(월드 컴포지션 타일)이 모두 보일 때까지 기다린다 */
	UPROPERTY(Config, EditAnywhere, Category = "Timing")
	bool bWaitForLevelStreaming = true;

	/**
	 * true 면 게임 에셋을 다 불러올 때까지 기다린다: 몬스터(스포너가 미리 부르는 메시/애니메이션/공격 FX),
	 * 무기(보상 카드 아이콘, 가진 무기와 시작 무기 후보의 FX/사운드). 끄면 로딩 화면은 빨리 닫히지만
	 * 시작 무기를 고른 뒤 첫 스폰/첫 공격 때 남은 로딩을 기다리느라 멈춘다
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Timing")
	bool bWaitForGameAssets = true;

	/** 맵이 열린 뒤 로딩 화면을 최소한 이만큼은 보여준다 (초). 너무 빨리 깜빡이지 않게 */
	UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0.0", Units = "s"))
	float MinimumDisplayTime = 1.f;

	/** 준비가 끝난 상태가 이만큼 이어지면 로딩 화면을 닫는다 (초). 텍스처가 조금 더 올라올 시간 */
	UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0.0", Units = "s"))
	float SettleTime = 0.5f;

	/** 로딩 화면이 사라지는 시간 (초) */
	UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0.0", Units = "s"))
	float FadeOutTime = 0.6f;

	/** 이 시간이 지나면 준비가 덜 됐어도 로딩 화면을 닫는다 (초, 경고 로그) */
	UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "1.0", Units = "s"))
	float MaxWaitTime = 60.f;

	/** 타이틀에서 로딩 화면을 띄운 뒤 맵을 열기까지 기다리는 시간 (초). 맵을 여는 동안 화면이 멈추므로 로딩 화면이 먼저 그려지게 한다 */
	UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0.0", Units = "s"))
	float TitleTransitionDelay = 0.15f;

	/** 맵 패키지 이름 (/Game/Maps/...; PIE 접두사는 자동으로 뗌) 에 맞는 항목. 없으면 nullptr */
	const FSurvivorLoadingScreenInfo* FindScreenForMap(const FString& MapPackageName) const;
};
