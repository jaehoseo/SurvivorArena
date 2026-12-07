// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorChestRewardWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Pickups/SurvivorPickupSettings.h"
#include "Sound/SoundBase.h"
#include "UI/SurvivorUIStyle.h"

#define LOCTEXT_NAMESPACE "SurvivorChestReward"

USurvivorChestRewardWidget::USurvivorChestRewardWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsFocusable = true;
	SetVisibility(ESlateVisibility::Visible); // 뒤쪽으로 마우스 입력이 새지 않게

	ConfirmLabel = LOCTEXT("Confirm", "확인");
	HintLabel = LOCTEXT("Hint", "Enter / Space: 확인  ·  Esc: 가진 무기/능력치 보기");
}

TSharedRef<SWidget> USurvivorChestRewardWidget::RebuildWidget()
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

UTextBlock* USurvivorChestRewardWidget::MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
{
	UTextBlock* TextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	TextBlock->SetText(Text);
	FSlateFontInfo FontInfo = TextBlock->Font;
	FontInfo.Size = FontSize;
	if (bBold)
	{
		FontInfo.TypefaceFontName = TEXT("Bold");
	}
	TextBlock->SetFont(FontInfo);
	TextBlock->SetColorAndOpacity(FSlateColor(Color));
	TextBlock->SetShadowOffset(FVector2D(1.f, 1.f));
	TextBlock->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	return TextBlock;
}

void USurvivorChestRewardWidget::BuildDefaultLayout()
{
	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("RootOverlay"));
	WidgetTree->RootWidget = RootOverlay;

	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.6f));
	if (UOverlaySlot* DimSlot = RootOverlay->AddChildToOverlay(Dim))
	{
		DimSlot->SetHorizontalAlignment(HAlign_Fill);
		DimSlot->SetVerticalAlignment(VAlign_Fill);
	}

	USizeBox* PanelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelBox"));
	PanelBox->SetWidthOverride(PanelWidth);
	if (UOverlaySlot* PanelSlot = RootOverlay->AddChildToOverlay(PanelBox))
	{
		PanelSlot->SetHorizontalAlignment(HAlign_Center);
		PanelSlot->SetVerticalAlignment(VAlign_Center);
	}

	// 금빛 테두리 + 어두운 판
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
	Frame->SetBrushColor(FLinearColor(TitleColor.R * 0.55f, TitleColor.G * 0.55f, TitleColor.B * 0.55f, 0.95f));
	Frame->SetPadding(FMargin(2.f));
	PanelBox->AddChild(Frame);

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(SurvivorUI::PanelBackground());
	Panel->SetPadding(FMargin(36.f, 28.f));
	Frame->AddChild(Panel);

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Content"));
	Panel->AddChild(Content);

	TitleText = MakeText(FText::GetEmpty(), 42, TitleColor, true);
	TitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* TitleSlot = Content->AddChildToVerticalBox(TitleText))
	{
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
	}

	SubtitleText = MakeText(FText::GetEmpty(), 18, SurvivorUI::SubText());
	SubtitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* SubtitleSlot = Content->AddChildToVerticalBox(SubtitleText))
	{
		SubtitleSlot->SetHorizontalAlignment(HAlign_Center);
		SubtitleSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 20.f));
	}

	RowList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RowList"));
	Content->AddChildToVerticalBox(RowList);

	// [확인] (다 나오면 보인다)
	ConfirmButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ConfirmButton"));
	ConfirmButton->SetStyle(SurvivorUI::SelectedButtonStyle());
	ConfirmButton->IsFocusable = false; // 키 입력은 창이 받는다
	ConfirmButton->OnClicked.AddDynamic(this, &USurvivorChestRewardWidget::HandleConfirmClicked);
	if (UVerticalBoxSlot* ButtonSlot = Content->AddChildToVerticalBox(ConfirmButton))
	{
		ButtonSlot->SetHorizontalAlignment(HAlign_Center);
		ButtonSlot->SetPadding(FMargin(0.f, 22.f, 0.f, 0.f));
	}

	USizeBox* ButtonBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ButtonBox->SetWidthOverride(240.f);
	ButtonBox->SetHeightOverride(54.f);
	ConfirmButton->AddChild(ButtonBox);

	UTextBlock* ButtonText = MakeText(ConfirmLabel, 22, SurvivorUI::Text(), true);
	ButtonText->SetJustification(ETextJustify::Center);
	ButtonBox->AddChild(ButtonText);
	if (USizeBoxSlot* ButtonTextSlot = Cast<USizeBoxSlot>(ButtonText->Slot))
	{
		ButtonTextSlot->SetHorizontalAlignment(HAlign_Center);
		ButtonTextSlot->SetVerticalAlignment(VAlign_Center);
	}

	HintText = MakeText(HintLabel, 13, SurvivorUI::SubText());
	HintText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* HintSlot = Content->AddChildToVerticalBox(HintText))
	{
		HintSlot->SetHorizontalAlignment(HAlign_Center);
		HintSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	}
}

UWidget* USurvivorChestRewardWidget::BuildRow(const FSurvivorRewardDisplay& Display)
{
	const FLinearColor Accent = Display.AccentColor;

	// 줄 바탕 (계열 색을 아주 어둡게)
	UBorder* RowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	RowBorder->SetBrushColor(FLinearColor(Accent.R * 0.12f, Accent.G * 0.12f, Accent.B * 0.12f, 0.9f));
	RowBorder->SetPadding(FMargin(12.f, 10.f));
	RowBorder->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	RowBorder->AddChild(Row);

	// [아이콘] 테두리는 등급 색 (없으면 계열 색)
	USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconBox->SetWidthOverride(IconSize);
	IconBox->SetHeightOverride(IconSize);
	if (UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(IconBox))
	{
		IconSlot->SetVerticalAlignment(VAlign_Center);
	}

	UBorder* IconFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	const FLinearColor FrameColor = Display.GradeText.IsEmpty() ? Accent * 0.5f : Display.GradeColor * 0.8f;
	IconFrame->SetBrushColor(FLinearColor(FrameColor.R, FrameColor.G, FrameColor.B, 1.f));
	IconFrame->SetPadding(FMargin(2.f));
	IconBox->AddChild(IconFrame);

	if (UObject* IconObject = Display.Icon.IsValid() ? Display.Icon.TryLoad() : nullptr)
	{
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetBrushResourceObject(IconObject);
		IconFrame->AddChild(Icon);
	}
	else
	{
		// 아이콘이 없으면 이름 첫 글자 (회복 등)
		UTextBlock* Placeholder = MakeText(FText::FromString(Display.Name.ToString().Left(1)), 28, Accent, true);
		IconFrame->SetHorizontalAlignment(HAlign_Center);
		IconFrame->SetVerticalAlignment(VAlign_Center);
		IconFrame->AddChild(Placeholder);
	}

	UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* InfoSlot = Row->AddChildToHorizontalBox(Info))
	{
		InfoSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		InfoSlot->SetVerticalAlignment(VAlign_Center);
		InfoSlot->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
	}

	// 이름 ............ NEW / Lv 2 → 3   등급
	UHorizontalBox* TopLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Info->AddChildToVerticalBox(TopLine);

	UTextBlock* NameText = MakeText(Display.Name, 21, SurvivorUI::Text(), true);
	NameText->SetClipping(EWidgetClipping::ClipToBounds);
	if (UHorizontalBoxSlot* NameSlot = TopLine->AddChildToHorizontalBox(NameText))
	{
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	if (!Display.LevelText.IsEmpty())
	{
		UTextBlock* LevelText = MakeText(Display.LevelText, 19, Display.bIsNew ? NewColor : SurvivorUI::Accent(), true);
		if (UHorizontalBoxSlot* LevelSlot = TopLine->AddChildToHorizontalBox(LevelText))
		{
			LevelSlot->SetVerticalAlignment(VAlign_Center);
			LevelSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
		}
	}
	if (!Display.GradeText.IsEmpty())
	{
		UTextBlock* GradeText = MakeText(Display.GradeText, 15, Display.GradeColor, true);
		if (UHorizontalBoxSlot* GradeSlot = TopLine->AddChildToHorizontalBox(GradeText))
		{
			GradeSlot->SetVerticalAlignment(VAlign_Center);
			GradeSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		}
	}

	// 계열
	if (!Display.CategoryText.IsEmpty())
	{
		UTextBlock* CategoryText = MakeText(Display.CategoryText, 14, Accent);
		if (UVerticalBoxSlot* CategorySlot = Info->AddChildToVerticalBox(CategoryText))
		{
			CategorySlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
		}
	}

	// 바뀐 수치 (앞의 몇 줄)
	const int32 NumLines = FMath::Min(Display.EffectLines.Num(), FMath::Max(MaxEffectLines, 0));
	for (int32 LineIndex = 0; LineIndex < NumLines; ++LineIndex)
	{
		UTextBlock* EffectText = MakeText(Display.EffectLines[LineIndex], 15, SurvivorUI::Text());
		EffectText->SetAutoWrapText(true);
		if (UVerticalBoxSlot* EffectSlot = Info->AddChildToVerticalBox(EffectText))
		{
			EffectSlot->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
		}
	}

	return RowBorder;
}

bool USurvivorChestRewardWidget::ShowRewards(const FText& InTitle, const FText& InSubtitle, const TArray<FSurvivorRewardDisplay>& Rewards)
{
	TakeWidget(); // 레이아웃부터
	if (!RowList)
	{
		return false;
	}

	if (TitleText)
	{
		TitleText->SetText(InTitle);
	}
	if (SubtitleText)
	{
		SubtitleText->SetText(InSubtitle);
	}

	RowList->ClearChildren();
	Rows.Reset();
	RowAges.Reset();
	for (const FSurvivorRewardDisplay& Display : Rewards)
	{
		UWidget* Row = BuildRow(Display);
		if (UVerticalBoxSlot* RowSlot = RowList->AddChildToVerticalBox(Row))
		{
			RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		}
		// 자리는 차지하되 보이지 않게 (나올 때 창 크기가 바뀌지 않는다)
		Row->SetRenderOpacity(0.f);
		Rows.Add(Row);
		RowAges.Add(-1.f);
	}

	NumRevealed = 0;
	RevealTimer = FirstRevealDelay;
	bRevealFinished = false;
	bConfirmed = false;
	ShownTime = FPlatformTime::Seconds();
	if (ConfirmButton)
	{
		ConfirmButton->SetVisibility(ESlateVisibility::Hidden);
	}
	if (Rows.Num() == 0)
	{
		FinishReveal();
	}
	return true;
}

void USurvivorChestRewardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 다음 줄
	if (!bRevealFinished && NumRevealed < Rows.Num())
	{
		RevealTimer -= InDeltaTime;
		if (RevealTimer <= 0.f)
		{
			RowAges[NumRevealed] = 0.f;
			++NumRevealed;
			RevealTimer = RevealInterval;
			PlayUISound(USurvivorPickupSettings::Get()->ChestRewardRevealSound);
		}
	}

	// 나온 줄: 크게 → 제 크기, 투명 → 보임
	bool bAllSettled = NumRevealed >= Rows.Num();
	for (int32 RowIndex = 0; RowIndex < NumRevealed; ++RowIndex)
	{
		if (RowAges[RowIndex] < 0.f || !Rows[RowIndex])
		{
			continue;
		}
		const float Alpha = FMath::Clamp(RowAges[RowIndex] / FMath::Max(RevealPopTime, 0.01f), 0.f, 1.f);
		const float Scale = FMath::Lerp(1.25f, 1.f, FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.f));
		Rows[RowIndex]->SetRenderOpacity(Alpha);
		Rows[RowIndex]->SetRenderScale(FVector2D(Scale, Scale));
		if (Alpha < 1.f)
		{
			RowAges[RowIndex] += InDeltaTime;
			bAllSettled = false;
		}
	}

	if (!bRevealFinished && bAllSettled)
	{
		FinishReveal();
	}
}

void USurvivorChestRewardWidget::RevealAll()
{
	for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
	{
		RowAges[RowIndex] = RevealPopTime; // 바로 제 모습
		if (Rows[RowIndex])
		{
			Rows[RowIndex]->SetRenderOpacity(1.f);
			Rows[RowIndex]->SetRenderScale(FVector2D(1.f, 1.f));
		}
	}
	NumRevealed = Rows.Num();
	FinishReveal();
}

void USurvivorChestRewardWidget::FinishReveal()
{
	if (bRevealFinished)
	{
		return;
	}
	bRevealFinished = true;
	if (ConfirmButton)
	{
		ConfirmButton->SetVisibility(ESlateVisibility::Visible);
	}
	PlayUISound(USurvivorPickupSettings::Get()->ChestRewardCompleteSound);
}

bool USurvivorChestRewardWidget::CanAcceptInput() const
{
	return !bConfirmed && FPlatformTime::Seconds() - ShownTime >= InputDelay;
}

void USurvivorChestRewardWidget::HandleConfirmClicked()
{
	if (!CanAcceptInput())
	{
		return;
	}
	if (!bRevealFinished)
	{
		RevealAll();
		return;
	}
	bConfirmed = true;
	OnConfirmed.Broadcast();
}

FReply USurvivorChestRewardWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();

	// 일시정지 메뉴 (보상 창은 그대로 두고 위에 연다)
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
	{
		if (!InKeyEvent.IsRepeat())
		{
			OnOptionsRequested.Broadcast();
		}
		return FReply::Handled();
	}

	// 처음 누르면 남은 줄을 모두 보여 주고, 다 나온 뒤에 누르면 확인
	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		if (!InKeyEvent.IsRepeat())
		{
			HandleConfirmClicked();
		}
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void USurvivorChestRewardWidget::PlayUISound(const FSoftObjectPath& SoundPath) const
{
	if (USoundBase* Sound = SoundPath.IsValid() ? Cast<USoundBase>(SoundPath.TryLoad()) : nullptr)
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

#undef LOCTEXT_NAMESPACE
