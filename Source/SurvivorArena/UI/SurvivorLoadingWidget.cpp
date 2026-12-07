// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorLoadingWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "UI/SurvivorLoadingSettings.h"
#include "UI/SurvivorUIStyle.h"

#define LOCTEXT_NAMESPACE "SurvivorLoading"

namespace SurvivorLoadingWidgetPrivate
{
	void FillOverlaySlot(UOverlaySlot* OverlaySlot)
	{
		if (OverlaySlot)
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Fill);
			OverlaySlot->SetVerticalAlignment(VAlign_Fill);
		}
	}

	void SetTextShadow(UTextBlock* TextBlock)
	{
		TextBlock->SetShadowOffset(FVector2D(1.f, 2.f));
		TextBlock->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	}

	/** 점 애니메이션 간격 (초) */
	const float DotInterval = 0.4f;
}

USurvivorLoadingWidget::USurvivorLoadingWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	DefaultStatusText = LOCTEXT("DefaultStatus", "불러오는 중");
	BaseStatusText = DefaultStatusText;
}

TSharedRef<SWidget> USurvivorLoadingWidget::RebuildWidget()
{
	if (!bInitialized)
	{
		Initialize();
	}

	if (WidgetTree && !WidgetTree->RootWidget && !IsDesignTime())
	{
		BuildDefaultLayout();
	}

	return Super::RebuildWidget();
}

void USurvivorLoadingWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 레이아웃이 만들어지기 전에 받아둔 값 반영
	SetStageTitle(StageTitle);
	SetBackground(BackgroundTexture);
	RefreshStatusText();
	RefreshProgressWidgets();
}

void USurvivorLoadingWidget::ApplyScreenForMap(const FString& MapPackageName)
{
	const USurvivorLoadingSettings* Settings = USurvivorLoadingSettings::Get();
	const FSurvivorLoadingScreenInfo* Screen = Settings->FindScreenForMap(MapPackageName);

	SetStageTitle(Screen ? Screen->Title : FText::GetEmpty());

	// 배경 그림은 작아서 바로 불러온다 (로딩 화면이 뜨는 순간 보여야 하므로)
	TSoftObjectPtr<UTexture2D> BackgroundPtr = (Screen && !Screen->Background.IsNull()) ? Screen->Background : Settings->DefaultBackground;
	SetBackground(BackgroundPtr.IsNull() ? nullptr : BackgroundPtr.LoadSynchronous());
}

void USurvivorLoadingWidget::SetStageTitle(const FText& InTitle)
{
	StageTitle = InTitle;
	if (TitleText)
	{
		TitleText->SetText(StageTitle);
		TitleText->SetVisibility(StageTitle.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void USurvivorLoadingWidget::SetBackground(UTexture2D* InTexture)
{
	BackgroundTexture = InTexture;
	if (BackgroundImage)
	{
		if (BackgroundTexture)
		{
			// 원본 크기로 두고 ScaleBox 가 화면을 꽉 채우도록 늘린다 (비율 유지, 넘치는 부분은 잘림)
			BackgroundImage->SetBrushFromTexture(BackgroundTexture, true);
			BackgroundImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			BackgroundImage->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void USurvivorLoadingWidget::SetProgress(float InProgress, bool bSnap)
{
	TargetProgress = FMath::Max(TargetProgress, FMath::Clamp(InProgress, 0.f, 1.f));
	if (bSnap)
	{
		DisplayedProgress = TargetProgress;
		RefreshProgressWidgets();
	}
}

void USurvivorLoadingWidget::SetStatusText(const FText& InStatus)
{
	if (!InStatus.EqualTo(BaseStatusText))
	{
		BaseStatusText = InStatus;
		RefreshStatusText();
	}
}

void USurvivorLoadingWidget::FadeOutAndRemove(float Duration)
{
	TargetProgress = 1.f;
	if (Duration <= 0.f)
	{
		RemoveFromParent();
		return;
	}

	bFadingOut = true;
	FadeDuration = Duration;
	FadeElapsed = 0.f;
}

void USurvivorLoadingWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 진행 바: 목표값을 일정 속도로 따라간다 (사라지는 중에는 바로 채움)
	DisplayedProgress = bFadingOut ? TargetProgress : FMath::FInterpConstantTo(DisplayedProgress, TargetProgress, InDeltaTime, ProgressFollowSpeed);
	RefreshProgressWidgets();

	// "불러오는 중..." 점 애니메이션
	DotTimer += InDeltaTime;
	if (DotTimer >= SurvivorLoadingWidgetPrivate::DotInterval)
	{
		DotTimer = FMath::Fmod(DotTimer, SurvivorLoadingWidgetPrivate::DotInterval);
		DotCount = (DotCount + 1) % 4;
		RefreshStatusText();
	}

	if (bFadingOut)
	{
		FadeElapsed += InDeltaTime;
		const float Alpha = FMath::Clamp(FadeElapsed / FMath::Max(FadeDuration, KINDA_SMALL_NUMBER), 0.f, 1.f);
		SetRenderOpacity(1.f - Alpha);
		if (Alpha >= 1.f)
		{
			bFadingOut = false;
			RemoveFromParent();
		}
	}
}

void USurvivorLoadingWidget::RefreshStatusText()
{
	if (StatusText)
	{
		const FString Dots = FString::ChrN(DotCount, TEXT('.'));
		StatusText->SetText(FText::FromString(BaseStatusText.ToString() + Dots));
	}
}

void USurvivorLoadingWidget::RefreshProgressWidgets()
{
	if (ProgressBar)
	{
		ProgressBar->SetPercent(DisplayedProgress);
	}
	if (PercentText)
	{
		PercentText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::FloorToInt(DisplayedProgress * 100.f))));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// 레이아웃
//
// RootOverlay
//  ├ Backdrop         (바탕색, 그림이 없을 때도 화면을 가림)
//  ├ BackgroundScale  (ScaleToFill) └ BackgroundImage
//  ├ Dim              (그림 전체를 살짝 어둡게)
//  └ InfoBand         (아래쪽 반투명 띠)
//      └ [맵 이름]
//        [상태 문구...                       37%]
//        [■■■■■■■■■■■■■■■────────────────────────]
// ---------------------------------------------------------------------------------------------------------------------

void USurvivorLoadingWidget::BuildDefaultLayout()
{
	using namespace SurvivorLoadingWidgetPrivate;

	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("RootOverlay"));
	WidgetTree->RootWidget = RootOverlay;

	UImage* Backdrop = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Backdrop"));
	Backdrop->SetColorAndOpacity(SurvivorUI::ScreenBackground());
	FillOverlaySlot(RootOverlay->AddChildToOverlay(Backdrop));

	UScaleBox* BackgroundScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("BackgroundScale"));
	BackgroundScale->SetStretch(EStretch::ScaleToFill);
	FillOverlaySlot(RootOverlay->AddChildToOverlay(BackgroundScale));

	BackgroundImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("BackgroundImage"));
	BackgroundImage->SetVisibility(ESlateVisibility::Collapsed);
	BackgroundScale->AddChild(BackgroundImage);

	UImage* Dim = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Dim"));
	Dim->SetColorAndOpacity(BackgroundDimColor);
	FillOverlaySlot(RootOverlay->AddChildToOverlay(Dim));

	// --- 아래쪽 정보 띠 ---
	UBorder* InfoBand = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InfoBand"));
	InfoBand->SetBrushColor(InfoBandColor);
	InfoBand->SetPadding(InfoPadding);
	if (UOverlaySlot* InfoSlot = RootOverlay->AddChildToOverlay(InfoBand))
	{
		InfoSlot->SetHorizontalAlignment(HAlign_Fill);
		InfoSlot->SetVerticalAlignment(VAlign_Bottom);
	}

	UVerticalBox* InfoBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InfoBox"));
	InfoBand->AddChild(InfoBox);

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	{
		FSlateFontInfo TitleFont = TitleText->Font;
		TitleFont.Size = TitleFontSize;
		TitleFont.TypefaceFontName = TEXT("Bold");
		TitleText->SetFont(TitleFont);
	}
	TitleText->SetColorAndOpacity(FSlateColor(SurvivorUI::Text()));
	SetTextShadow(TitleText);
	if (UVerticalBoxSlot* TitleSlot = InfoBox->AddChildToVerticalBox(TitleText))
	{
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	UHorizontalBox* StatusRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StatusRow"));
	if (UVerticalBoxSlot* StatusRowSlot = InfoBox->AddChildToVerticalBox(StatusRow))
	{
		StatusRowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	StatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusText"));
	SurvivorUI::SetFontSize(StatusText, StatusFontSize);
	StatusText->SetColorAndOpacity(FSlateColor(SurvivorUI::SubText()));
	SetTextShadow(StatusText);
	if (UHorizontalBoxSlot* StatusSlot = StatusRow->AddChildToHorizontalBox(StatusText))
	{
		StatusSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		StatusSlot->SetVerticalAlignment(VAlign_Bottom);
	}

	PercentText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PercentText"));
	SurvivorUI::SetFontSize(PercentText, StatusFontSize);
	PercentText->SetColorAndOpacity(FSlateColor(SurvivorUI::Accent()));
	PercentText->SetJustification(ETextJustify::Right);
	SetTextShadow(PercentText);
	if (UHorizontalBoxSlot* PercentSlot = StatusRow->AddChildToHorizontalBox(PercentText))
	{
		PercentSlot->SetVerticalAlignment(VAlign_Bottom);
	}

	USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ProgressBarBox"));
	BarBox->SetHeightOverride(ProgressBarHeight);
	InfoBox->AddChildToVerticalBox(BarBox);

	ProgressBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ProgressBar"));
	ProgressBar->WidgetStyle
		.SetBackgroundImage(FSlateColorBrush(ProgressBackgroundColor))
		.SetFillImage(FSlateColorBrush(FLinearColor::White))
		.SetMarqueeImage(FSlateColorBrush(FLinearColor::White));
	ProgressBar->SetFillColorAndOpacity(ProgressFillColor);
	ProgressBar->SetPercent(0.f);
	BarBox->AddChild(ProgressBar);
}

#undef LOCTEXT_NAMESPACE
