// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivorLoadingWidget.generated.h"

class UImage;
class UProgressBar;
class UTextBlock;
class UTexture2D;

/**
 * 전체 화면 로딩 화면.
 * - 배경 그림(화면을 꽉 채우고 넘치는 부분은 잘림) + 아래쪽에 맵 이름, 상태 문구, 진행 바
 * - 타이틀(맵 열기 직전)과 인게임(지형 스트리밍/착지 대기) 양쪽에서 같은 모양으로 띄워서 이어져 보이게 한다.
 * - 진행 바는 줄어들지 않고 목표값을 부드럽게 따라간다.
 */
UCLASS()
class SURVIVORARENA_API USurvivorLoadingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorLoadingWidget(const FObjectInitializer& ObjectInitializer);

	/** 프로젝트 세팅 > 게임 > Survivor Loading 에서 이 맵의 제목/배경을 가져와 적용 */
	void ApplyScreenForMap(const FString& MapPackageName);

	void SetStageTitle(const FText& InTitle);
	void SetBackground(UTexture2D* InTexture);

	/**
	 * 0~1. 이전 값보다 작으면 무시 (진행 바가 뒤로 가지 않게)
	 * @param bSnap true 면 따라가는 애니메이션 없이 바로 그 값으로 표시 (타이틀 화면에서 이어 받을 때)
	 */
	void SetProgress(float InProgress, bool bSnap = false);

	/** 상태 문구 (뒤에 점 애니메이션이 붙는다) */
	void SetStatusText(const FText& InStatus);

	/** 진행 바를 100% 로 채우고 Duration 초 동안 사라진 뒤 화면에서 빠진다 */
	void FadeOutAndRemove(float Duration);

	bool IsFadingOut() const { return bFadingOut; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// --- 텍스트 ---
	UPROPERTY(EditDefaultsOnly, Category = "Loading|Text")
	FText DefaultStatusText;

	// --- 배치 ---
	/** 아래쪽 글자 영역의 바깥 여백 */
	UPROPERTY(EditDefaultsOnly, Category = "Loading|Layout")
	FMargin InfoPadding = FMargin(80.f, 36.f, 80.f, 56.f);

	UPROPERTY(EditDefaultsOnly, Category = "Loading|Layout")
	float ProgressBarHeight = 6.f;

	// --- 스타일 ---
	UPROPERTY(EditDefaultsOnly, Category = "Loading|Style")
	int32 TitleFontSize = 44;

	UPROPERTY(EditDefaultsOnly, Category = "Loading|Style")
	int32 StatusFontSize = 18;

	/** 배경 그림 전체를 살짝 어둡게 */
	UPROPERTY(EditDefaultsOnly, Category = "Loading|Style")
	FLinearColor BackgroundDimColor = FLinearColor(0.f, 0.f, 0.f, 0.2f);

	/** 아래쪽 글자 영역 뒤 반투명 띠 */
	UPROPERTY(EditDefaultsOnly, Category = "Loading|Style")
	FLinearColor InfoBandColor = FLinearColor(0.f, 0.f, 0.f, 0.55f);

	UPROPERTY(EditDefaultsOnly, Category = "Loading|Style")
	FLinearColor ProgressFillColor = FLinearColor(1.f, 0.78f, 0.38f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Loading|Style")
	FLinearColor ProgressBackgroundColor = FLinearColor(1.f, 1.f, 1.f, 0.15f);

	/** 진행 바가 목표값을 따라가는 속도 (초당 비율) */
	UPROPERTY(EditDefaultsOnly, Category = "Loading|Style")
	float ProgressFollowSpeed = 1.5f;

private:
	void BuildDefaultLayout();
	void RefreshStatusText();
	void RefreshProgressWidgets();

	UPROPERTY(Transient)
	UImage* BackgroundImage = nullptr;

	UPROPERTY(Transient)
	UTextBlock* TitleText = nullptr;

	UPROPERTY(Transient)
	UTextBlock* StatusText = nullptr;

	UPROPERTY(Transient)
	UTextBlock* PercentText = nullptr;

	UPROPERTY(Transient)
	UProgressBar* ProgressBar = nullptr;

	/** 배경 그림 참조 유지 */
	UPROPERTY(Transient)
	UTexture2D* BackgroundTexture = nullptr;

	FText StageTitle;
	FText BaseStatusText;

	float TargetProgress = 0.f;
	float DisplayedProgress = 0.f;

	float DotTimer = 0.f;
	int32 DotCount = 0;

	bool bFadingOut = false;
	float FadeDuration = 0.f;
	float FadeElapsed = 0.f;
};
