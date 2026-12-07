// Fill out your copyright notice in the Description page of Project Settings.

#include "TitleMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/SlateTypes.h"

#define LOCTEXT_NAMESPACE "TitleMenu"

namespace TitleMenuWidgetPrivate
{
	void SetFontSize(UTextBlock* TextBlock, int32 Size)
	{
		FSlateFontInfo FontInfo = TextBlock->Font;
		FontInfo.Size = Size;
		TextBlock->SetFont(FontInfo);
	}

	FButtonStyle MakeButtonStyle(const FLinearColor& Normal, const FLinearColor& Hovered, const FLinearColor& Pressed)
	{
		FButtonStyle Style;
		Style.SetNormal(FSlateColorBrush(Normal))
			.SetHovered(FSlateColorBrush(Hovered))
			.SetPressed(FSlateColorBrush(Pressed))
			.SetDisabled(FSlateColorBrush(Normal * FLinearColor(1.f, 1.f, 1.f, 0.4f)))
			.SetNormalPadding(FMargin(12.f, 6.f))
			.SetPressedPadding(FMargin(12.f, 7.f, 12.f, 5.f));
		return Style;
	}
}

UTitleMenuWidget::UTitleMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	TitleLabel = LOCTEXT("TitleLabel", "서바이버 아레나");
	StartLabel = LOCTEXT("StartLabel", "게임 시작");
	OptionsLabel = LOCTEXT("OptionsLabel", "옵션");
	QuitLabel = LOCTEXT("QuitLabel", "나가기");
}

TSharedPtr<SWidget> UTitleMenuWidget::GetInitialFocusWidget() const
{
	return StartButton ? StartButton->GetCachedWidget() : TSharedPtr<SWidget>();
}

TSharedRef<SWidget> UTitleMenuWidget::RebuildWidget()
{
	if (!bInitialized)
	{
		Initialize();
	}

	// 블루프린트 자식 클래스에서 디자인한 레이아웃이 없으면 (= 네이티브 클래스 그대로 사용) 코드로 구성
	if (WidgetTree && !WidgetTree->RootWidget && !IsDesignTime())
	{
		BuildDefaultLayout();
	}

	return Super::RebuildWidget();
}

void UTitleMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// NativeConstruct는 뷰포트에 다시 붙을 때마다 불리므로 중복 바인딩 방지
	if (StartButton)
	{
		StartButton->OnClicked.AddUniqueDynamic(this, &UTitleMenuWidget::HandleStartClicked);
	}
	if (OptionsButton)
	{
		OptionsButton->OnClicked.AddUniqueDynamic(this, &UTitleMenuWidget::HandleOptionsClicked);
	}
	if (QuitButton)
	{
		QuitButton->OnClicked.AddUniqueDynamic(this, &UTitleMenuWidget::HandleQuitClicked);
	}
}

void UTitleMenuWidget::HandleStartClicked()
{
	OnStartGameRequested.Broadcast();
}

void UTitleMenuWidget::HandleOptionsClicked()
{
	OnOptionsRequested.Broadcast();
}

void UTitleMenuWidget::HandleQuitClicked()
{
	OnQuitRequested.Broadcast();
}

void UTitleMenuWidget::BuildDefaultLayout()
{
	using namespace TitleMenuWidgetPrivate;

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	// 배경: 화면 전체
	UImage* Background = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Background"));
	Background->SetColorAndOpacity(BackgroundColor);
	if (UCanvasPanelSlot* BackgroundSlot = RootCanvas->AddChildToCanvas(Background))
	{
		BackgroundSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		BackgroundSlot->SetOffsets(FMargin(0.f));
	}

	// 제목: 화면 중앙보다 조금 위. 아래쪽 가운데를 기준점으로 배치
	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	TitleText->SetText(TitleLabel);
	SetFontSize(TitleText, TitleFontSize);
	TitleText->SetColorAndOpacity(FSlateColor(TitleColor));
	TitleText->SetShadowOffset(FVector2D(2.f, 3.f));
	TitleText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.75f));
	TitleText->SetJustification(ETextJustify::Center);
	if (UCanvasPanelSlot* TitleSlot = RootCanvas->AddChildToCanvas(TitleText))
	{
		TitleSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		TitleSlot->SetAlignment(FVector2D(0.5f, 1.f));
		TitleSlot->SetAutoSize(true);
		TitleSlot->SetPosition(FVector2D(0.f, -TitleBottomAboveCenter));
	}

	// 버튼: 제목 아래 세로 배치. 위쪽 가운데를 기준점으로 배치
	UVerticalBox* ButtonBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ButtonBox"));
	if (UCanvasPanelSlot* ButtonBoxSlot = RootCanvas->AddChildToCanvas(ButtonBox))
	{
		ButtonBoxSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		ButtonBoxSlot->SetAlignment(FVector2D(0.5f, 0.f));
		ButtonBoxSlot->SetAutoSize(true);
		ButtonBoxSlot->SetPosition(FVector2D(0.f, ButtonsTopBelowCenter));
	}

	StartButton = AddMenuButton(ButtonBox, TEXT("StartButton"), StartLabel, true);
	OptionsButton = AddMenuButton(ButtonBox, TEXT("OptionsButton"), OptionsLabel, true);
	QuitButton = AddMenuButton(ButtonBox, TEXT("QuitButton"), QuitLabel, false);
}

UButton* UTitleMenuWidget::AddMenuButton(UVerticalBox* ButtonBox, FName ButtonName, const FText& LabelText, bool bAddSpacingBelow)
{
	using namespace TitleMenuWidgetPrivate;

	// 버튼 크기를 고정하기 위해 SizeBox로 감싼다
	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SizeBox->SetWidthOverride(ButtonSize.X);
	SizeBox->SetHeightOverride(ButtonSize.Y);

	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
	Button->SetStyle(MakeButtonStyle(ButtonNormalColor, ButtonHoveredColor, ButtonPressedColor));
	SizeBox->AddChild(Button);

	UTextBlock* LabelBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	LabelBlock->SetText(LabelText);
	SetFontSize(LabelBlock, ButtonFontSize);
	LabelBlock->SetColorAndOpacity(FSlateColor(ButtonTextColor));
	LabelBlock->SetJustification(ETextJustify::Center);
	Button->AddChild(LabelBlock); // UButtonSlot 기본 정렬이 가운데

	if (UVerticalBoxSlot* BoxSlot = ButtonBox->AddChildToVerticalBox(SizeBox))
	{
		BoxSlot->SetHorizontalAlignment(HAlign_Center);
		BoxSlot->SetPadding(FMargin(0.f, 0.f, 0.f, bAddSpacingBelow ? ButtonSpacing : 0.f));
	}

	return Button;
}

#undef LOCTEXT_NAMESPACE
