// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TitleMenuWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FTitleMenuActionSignature);

/**
 * 타이틀 메뉴: 제목 + [게임 시작] [옵션] [나가기]
 *
 * - C++ 클래스 그대로 써도 레이아웃을 코드로 구성해서 바로 표시된다.
 * - 이 클래스를 부모로 위젯 블루프린트를 만들고 TitleText / StartButton / OptionsButton / QuitButton
 *   이름으로 위젯을 배치하면 코드 레이아웃 대신 블루프린트 디자인을 사용한다. (BindWidgetOptional)
 * - 버튼 동작은 직접 처리하지 않고 델리게이트로만 알린다. (처리: ATitlePlayerController)
 */
UCLASS()
class SURVIVORARENA_API UTitleMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UTitleMenuWidget(const FObjectInitializer& ObjectInitializer);

	/** 메뉴가 뜰 때 키보드/게임패드 포커스를 받을 위젯 ('게임 시작' 버튼) */
	TSharedPtr<SWidget> GetInitialFocusWidget() const;

	UPROPERTY(BlueprintAssignable, Category = "Title")
	FTitleMenuActionSignature OnStartGameRequested;

	UPROPERTY(BlueprintAssignable, Category = "Title")
	FTitleMenuActionSignature OnOptionsRequested;

	UPROPERTY(BlueprintAssignable, Category = "Title")
	FTitleMenuActionSignature OnQuitRequested;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

	// --- 위젯 (블루프린트에서 같은 이름으로 배치하면 자동 바인딩) ---
	UPROPERTY(BlueprintReadOnly, Category = "Title", meta = (BindWidgetOptional))
	UTextBlock* TitleText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Title", meta = (BindWidgetOptional))
	UButton* StartButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Title", meta = (BindWidgetOptional))
	UButton* OptionsButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Title", meta = (BindWidgetOptional))
	UButton* QuitButton = nullptr;

	// --- 텍스트 ---
	UPROPERTY(EditDefaultsOnly, Category = "Title|Text")
	FText TitleLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Title|Text")
	FText StartLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Title|Text")
	FText OptionsLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Title|Text")
	FText QuitLabel;

	// --- 배치 (화면 중앙 기준, 슬레이트 단위) ---
	/** 제목의 아래쪽 끝이 화면 중앙보다 얼마나 위에 오는지 */
	UPROPERTY(EditDefaultsOnly, Category = "Title|Layout")
	float TitleBottomAboveCenter = 60.f;

	/** 첫 번째 버튼의 위쪽 끝이 화면 중앙보다 얼마나 아래에 오는지 */
	UPROPERTY(EditDefaultsOnly, Category = "Title|Layout")
	float ButtonsTopBelowCenter = 20.f;

	UPROPERTY(EditDefaultsOnly, Category = "Title|Layout")
	FVector2D ButtonSize = FVector2D(320.f, 60.f);

	UPROPERTY(EditDefaultsOnly, Category = "Title|Layout")
	float ButtonSpacing = 16.f;

	// --- 스타일 ---
	UPROPERTY(EditDefaultsOnly, Category = "Title|Style")
	int32 TitleFontSize = 64;

	UPROPERTY(EditDefaultsOnly, Category = "Title|Style")
	int32 ButtonFontSize = 24;

	UPROPERTY(EditDefaultsOnly, Category = "Title|Style")
	FLinearColor BackgroundColor = FLinearColor(0.012f, 0.014f, 0.024f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Title|Style")
	FLinearColor TitleColor = FLinearColor(1.f, 0.78f, 0.38f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Title|Style")
	FLinearColor ButtonTextColor = FLinearColor(0.93f, 0.90f, 0.82f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Title|Style")
	FLinearColor ButtonNormalColor = FLinearColor(0.05f, 0.05f, 0.08f, 0.9f);

	UPROPERTY(EditDefaultsOnly, Category = "Title|Style")
	FLinearColor ButtonHoveredColor = FLinearColor(0.30f, 0.19f, 0.05f, 0.95f);

	UPROPERTY(EditDefaultsOnly, Category = "Title|Style")
	FLinearColor ButtonPressedColor = FLinearColor(0.18f, 0.11f, 0.03f, 1.f);

private:
	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleOptionsClicked();

	UFUNCTION()
	void HandleQuitClicked();

	/** 블루프린트 디자인이 없을 때 코드로 기본 레이아웃을 만든다. */
	void BuildDefaultLayout();

	UButton* AddMenuButton(UVerticalBox* ButtonBox, FName ButtonName, const FText& LabelText, bool bAddSpacingBelow);
};
