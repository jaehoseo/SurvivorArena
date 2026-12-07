// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorLevelUpWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "UI/SurvivorUIStyle.h"

#define LOCTEXT_NAMESPACE "SurvivorLevelUp"

namespace SurvivorLevelUpWidgetPrivate
{
	const int32 MaxCards = 4;

	/** 숫자 키 -> 카드 번호 (없으면 -1) */
	int32 GetChoiceIndexForKey(const FKey& Key)
	{
		if (Key == EKeys::One || Key == EKeys::NumPadOne)		{ return 0; }
		if (Key == EKeys::Two || Key == EKeys::NumPadTwo)		{ return 1; }
		if (Key == EKeys::Three || Key == EKeys::NumPadThree)	{ return 2; }
		if (Key == EKeys::Four || Key == EKeys::NumPadFour)		{ return 3; }
		return INDEX_NONE;
	}
}

USurvivorLevelUpWidget::USurvivorLevelUpWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 숫자 키를 직접 받는다
	bIsFocusable = true;
	// 화면 전체를 덮는다: 뒤쪽 HUD 로 마우스 입력이 새지 않게
	SetVisibility(ESlateVisibility::Visible);
}

TSharedRef<SWidget> USurvivorLevelUpWidget::RebuildWidget()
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

UTextBlock* USurvivorLevelUpWidget::MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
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

void USurvivorLevelUpWidget::BuildDefaultLayout()
{
	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("RootOverlay"));
	WidgetTree->RootWidget = RootOverlay;

	// 뒤 화면을 어둡게
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	if (UOverlaySlot* DimSlot = RootOverlay->AddChildToOverlay(Dim))
	{
		DimSlot->SetHorizontalAlignment(HAlign_Fill);
		DimSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Content"));
	if (UOverlaySlot* ContentSlot = RootOverlay->AddChildToOverlay(Content))
	{
		ContentSlot->SetHorizontalAlignment(HAlign_Center);
		ContentSlot->SetVerticalAlignment(VAlign_Center);
	}

	TitleText = MakeText(FText::GetEmpty(), TitleFontSize, SurvivorUI::Accent(), true);
	TitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* TitleSlot = Content->AddChildToVerticalBox(TitleText))
	{
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
	}

	SubtitleText = MakeText(FText::GetEmpty(), SubtitleFontSize, SurvivorUI::SubText());
	SubtitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* SubtitleSlot = Content->AddChildToVerticalBox(SubtitleText))
	{
		SubtitleSlot->SetHorizontalAlignment(HAlign_Center);
		SubtitleSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 30.f));
	}

	CardRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CardRow"));
	if (UVerticalBoxSlot* RowSlot = Content->AddChildToVerticalBox(CardRow))
	{
		RowSlot->SetHorizontalAlignment(HAlign_Center);
	}

	// 카드 아래: [다시 뽑기] + 제외 안내
	ActionRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ActionRow"));
	if (UVerticalBoxSlot* ActionSlot = Content->AddChildToVerticalBox(ActionRow))
	{
		ActionSlot->SetHorizontalAlignment(HAlign_Center);
		ActionSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
	}

	RerollButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("RerollButton"));
	FButtonStyle RerollStyle = SurvivorUI::DefaultButtonStyle();
	RerollStyle.SetNormalPadding(FMargin(22.f, 8.f)).SetPressedPadding(FMargin(22.f, 9.f, 22.f, 7.f));
	RerollButton->SetStyle(RerollStyle);
	RerollButton->IsFocusable = false; // 키보드 포커스는 창이 가진다
	RerollButton->OnClicked.AddDynamic(this, &USurvivorLevelUpWidget::HandleRerollClicked);
	RerollLabel = MakeText(FText::GetEmpty(), EffectFontSize + 2, SurvivorUI::Text(), true);
	RerollButton->AddChild(RerollLabel);
	if (UHorizontalBoxSlot* RerollSlot = ActionRow->AddChildToHorizontalBox(RerollButton))
	{
		RerollSlot->SetVerticalAlignment(VAlign_Center);
	}

	ActionHint = MakeText(FText::GetEmpty(), CategoryFontSize, SurvivorUI::SubText());
	if (UHorizontalBoxSlot* HintSlot = ActionRow->AddChildToHorizontalBox(ActionHint))
	{
		HintSlot->SetVerticalAlignment(VAlign_Center);
		HintSlot->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
	}
}

bool USurvivorLevelUpWidget::ShowChoices(const FText& InTitle, const FText& InSubtitle, const TArray<FSurvivorRewardDisplay>& Choices,
	const FSurvivorLevelUpActions& InActions, bool bKeepHighlight)
{
	// 아직 화면에 안 붙었으면 레이아웃부터
	TakeWidget();
	if (!CardRow || !TitleText || !SubtitleText)
	{
		return false;
	}

	TitleText->SetText(InTitle);
	SubtitleText->SetText(InSubtitle);

	const int32 PreviousHighlight = HighlightIndex;
	Actions = InActions;

	CardRow->ClearChildren();
	CardButtons.Reset();
	CardStyles.Reset();
	HighlightIndex = INDEX_NONE;
	NumChoices = FMath::Min(Choices.Num(), SurvivorLevelUpWidgetPrivate::MaxCards);
	for (int32 ChoiceIndex = 0; ChoiceIndex < NumChoices; ++ChoiceIndex)
	{
		// 카드 + 그 아래 제외 버튼 칸 (제외할 수 없는 카드도 같은 높이의 빈 칸이라 카드 높이가 맞는다)
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UWidget* Card = BuildCard(ChoiceIndex, Choices[ChoiceIndex]);
		if (UVerticalBoxSlot* CardSlot = Column->AddChildToVerticalBox(Card))
		{
			CardSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		if (Actions.BanishesLeft >= 0)
		{
			if (UVerticalBoxSlot* BanishSlot = Column->AddChildToVerticalBox(BuildBanishSlot(ChoiceIndex)))
			{
				BanishSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
			}
		}
		if (UHorizontalBoxSlot* ColumnSlot = CardRow->AddChildToHorizontalBox(Column))
		{
			ColumnSlot->SetPadding(FMargin(ChoiceIndex == 0 ? 0.f : CardSpacing * 0.5f, 0.f, ChoiceIndex == NumChoices - 1 ? 0.f : CardSpacing * 0.5f, 0.f));
			ColumnSlot->SetVerticalAlignment(VAlign_Fill); // 내용이 많은 카드에 맞춰 모두 같은 높이
		}
	}
	UpdateActionRow();

	// 다시 뽑기/제외 뒤: 고르고 있던 자리 유지
	if (bKeepHighlight && PreviousHighlight != INDEX_NONE && NumChoices > 0)
	{
		HighlightIndex = FMath::Min(PreviousHighlight, NumChoices - 1);
		ApplyHighlight();
	}

	ShownTime = FPlatformTime::Seconds();
	CurrentInputDelay = bKeepHighlight ? RefreshInputDelay : InputDelay;
	return NumChoices > 0;
}

UWidget* USurvivorLevelUpWidget::BuildBanishSlot(int32 ChoiceIndex)
{
	USizeBox* SlotBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SlotBox->SetHeightOverride(BanishButtonHeight);
	if (!Actions.Banishable.IsValidIndex(ChoiceIndex) || !Actions.Banishable[ChoiceIndex])
	{
		return SlotBox; // 가진 것 강화 / 회복 카드: 빈 칸
	}

	const bool bCanBanish = Actions.BanishesLeft > 0;
	UButton* BanishButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	BanishButton->SetStyle(SurvivorUI::MakeButtonStyle(
		FLinearColor(0.07f, 0.035f, 0.035f, 0.92f),
		FLinearColor(BanishColor.R * 0.45f, BanishColor.G * 0.45f, BanishColor.B * 0.45f, 0.96f),
		FLinearColor(BanishColor.R * 0.3f, BanishColor.G * 0.3f, BanishColor.B * 0.3f, 1.f)));
	BanishButton->IsFocusable = false;
	BanishButton->SetIsEnabled(bCanBanish);
	switch (ChoiceIndex)
	{
	case 0: BanishButton->OnClicked.AddDynamic(this, &USurvivorLevelUpWidget::HandleBanish0Clicked); break;
	case 1: BanishButton->OnClicked.AddDynamic(this, &USurvivorLevelUpWidget::HandleBanish1Clicked); break;
	case 2: BanishButton->OnClicked.AddDynamic(this, &USurvivorLevelUpWidget::HandleBanish2Clicked); break;
	default: BanishButton->OnClicked.AddDynamic(this, &USurvivorLevelUpWidget::HandleBanish3Clicked); break;
	}

	UTextBlock* Label = MakeText(FText::Format(LOCTEXT("BanishButton", "이번 게임에서 제외  [Shift+{0}]"), FText::AsNumber(ChoiceIndex + 1)),
		CategoryFontSize, bCanBanish ? SurvivorUI::Text() : SurvivorUI::SubText());
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(BanishButton->AddChild(Label)))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	SlotBox->AddChild(BanishButton);
	return SlotBox;
}

void USurvivorLevelUpWidget::UpdateActionRow()
{
	if (!ActionRow)
	{
		return;
	}

	const bool bShowReroll = Actions.RerollsLeft >= 0;
	const bool bShowBanish = Actions.BanishesLeft >= 0;
	ActionRow->SetVisibility(bShowReroll || bShowBanish ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	if (RerollButton)
	{
		RerollButton->SetVisibility(bShowReroll ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		RerollButton->SetIsEnabled(Actions.RerollsLeft > 0 && NumChoices > 0);
	}
	if (RerollLabel)
	{
		RerollLabel->SetText(FText::Format(LOCTEXT("RerollButton", "다시 뽑기 [R]  ·  남은 {0}"), FText::AsNumber(FMath::Max(Actions.RerollsLeft, 0))));
		RerollLabel->SetColorAndOpacity(FSlateColor(Actions.RerollsLeft > 0 ? SurvivorUI::Text() : SurvivorUI::SubText()));
	}
	if (ActionHint)
	{
		ActionHint->SetVisibility(bShowBanish ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		ActionHint->SetText(FText::Format(
			LOCTEXT("BanishHint", "제외 남은 {0}  ·  제외한 새 무기/패시브는 이번 게임에 다시 나오지 않음  ·  X: 고르고 있는 카드 제외  (게임패드 Y 다시 뽑기 / X 제외)"),
			FText::AsNumber(FMath::Max(Actions.BanishesLeft, 0))));
	}
}

UWidget* USurvivorLevelUpWidget::BuildCard(int32 ChoiceIndex, const FSurvivorRewardDisplay& Display)
{
	const FLinearColor Accent = Display.AccentColor;

	UButton* CardButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style = SurvivorUI::MakeButtonStyle(
		FLinearColor(0.03f, 0.03f, 0.05f, 0.96f),
		FLinearColor(Accent.R * 0.28f, Accent.G * 0.28f, Accent.B * 0.28f, 0.98f),
		FLinearColor(Accent.R * 0.18f, Accent.G * 0.18f, Accent.B * 0.18f, 1.f));
	Style.SetNormalPadding(FMargin(20.f, 18.f)).SetPressedPadding(FMargin(20.f, 19.f, 20.f, 17.f));
	CardButton->SetStyle(Style);
	CardButton->IsFocusable = false; // 키보드 포커스는 창이 가진다 (숫자 키, 방향키)
	CardButtons.Add(CardButton);
	CardStyles.Add(Style);

	switch (ChoiceIndex)
	{
	case 0: CardButton->OnClicked.AddDynamic(this, &USurvivorLevelUpWidget::HandleCard0Clicked); break;
	case 1: CardButton->OnClicked.AddDynamic(this, &USurvivorLevelUpWidget::HandleCard1Clicked); break;
	case 2: CardButton->OnClicked.AddDynamic(this, &USurvivorLevelUpWidget::HandleCard2Clicked); break;
	default: CardButton->OnClicked.AddDynamic(this, &USurvivorLevelUpWidget::HandleCard3Clicked); break;
	}

	USizeBox* CardBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	CardBox->SetWidthOverride(CardSize.X);
	CardBox->SetMinDesiredHeight(CardSize.Y); // 수치 줄이 많으면 늘어난다
	if (UButtonSlot* CardBoxSlot = Cast<UButtonSlot>(CardButton->AddChild(CardBox)))
	{
		CardBoxSlot->SetHorizontalAlignment(HAlign_Fill);
		CardBoxSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	CardBox->AddChild(Body);

	// --- 위: [아이콘] [NEW / Lv 2 → 3, 계열] ---
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Body->AddChildToVerticalBox(Header);

	USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconBox->SetWidthOverride(IconSize);
	IconBox->SetHeightOverride(IconSize);
	if (UHorizontalBoxSlot* IconSlot = Header->AddChildToHorizontalBox(IconBox))
	{
		IconSlot->SetVerticalAlignment(VAlign_Top);
	}

	UBorder* IconFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	// 아이콘 테두리는 등급 색 (등급이 없으면 계열 색을 어둡게)
	const FLinearColor FrameColor = Display.GradeText.IsEmpty()
		? FLinearColor(Accent.R * 0.35f, Accent.G * 0.35f, Accent.B * 0.35f, 1.f)
		: FLinearColor(Display.GradeColor.R * 0.8f, Display.GradeColor.G * 0.8f, Display.GradeColor.B * 0.8f, 1.f);
	IconFrame->SetBrushColor(FrameColor);
	IconFrame->SetPadding(FMargin(2.f));
	IconBox->AddChild(IconFrame);

	UObject* IconObject = Display.Icon.IsValid() ? Display.Icon.TryLoad() : nullptr;
	if (IconObject)
	{
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetBrushResourceObject(IconObject); // Texture2D 또는 PaperSprite
		IconFrame->AddChild(Icon);
	}
	else
	{
		// 아이콘이 없으면 이름 첫 글자
		const FString NameString = Display.Name.ToString();
		UTextBlock* Placeholder = MakeText(FText::FromString(NameString.Left(1)), 34, Accent, true);
		IconFrame->SetHorizontalAlignment(HAlign_Center);
		IconFrame->SetVerticalAlignment(VAlign_Center);
		IconFrame->AddChild(Placeholder);
	}

	UVerticalBox* HeaderText = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* HeaderTextSlot = Header->AddChildToHorizontalBox(HeaderText))
	{
		HeaderTextSlot->SetPadding(FMargin(14.f, 2.f, 0.f, 0.f));
		HeaderTextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// [NEW / Lv 2 → 3] [등급]
	if (!Display.LevelText.IsEmpty() || !Display.GradeText.IsEmpty())
	{
		UHorizontalBox* LevelRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		HeaderText->AddChildToVerticalBox(LevelRow);

		if (!Display.LevelText.IsEmpty())
		{
			UTextBlock* LevelLabel = MakeText(Display.LevelText, LevelFontSize, Display.bIsNew ? NewColor : SurvivorUI::Accent(), true);
			if (UHorizontalBoxSlot* LevelSlot = LevelRow->AddChildToHorizontalBox(LevelLabel))
			{
				LevelSlot->SetVerticalAlignment(VAlign_Bottom);
				LevelSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
			}
		}
		if (!Display.GradeText.IsEmpty())
		{
			UTextBlock* GradeLabel = MakeText(Display.GradeText, CategoryFontSize + 2, Display.GradeColor, true);
			if (UHorizontalBoxSlot* GradeSlot = LevelRow->AddChildToHorizontalBox(GradeLabel))
			{
				GradeSlot->SetVerticalAlignment(VAlign_Bottom);
			}
		}
	}

	UTextBlock* CategoryLabel = MakeText(Display.CategoryText, CategoryFontSize, Accent);
	CategoryLabel->SetAutoWrapText(true);
	if (UVerticalBoxSlot* CategorySlot = HeaderText->AddChildToVerticalBox(CategoryLabel))
	{
		CategorySlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	}

	// --- 이름 ---
	UTextBlock* NameLabel = MakeText(Display.Name, NameFontSize, SurvivorUI::Text(), true);
	NameLabel->SetAutoWrapText(true);
	if (UVerticalBoxSlot* NameSlot = Body->AddChildToVerticalBox(NameLabel))
	{
		NameSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 8.f));
	}

	// 구분선
	USizeBox* LineBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LineBox->SetHeightOverride(2.f);
	UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Line->SetBrushColor(FLinearColor(Accent.R, Accent.G, Accent.B, 0.45f));
	LineBox->AddChild(Line);
	if (UVerticalBoxSlot* LineSlot = Body->AddChildToVerticalBox(LineBox))
	{
		LineSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	// --- 효과 ---
	for (const FText& EffectLine : Display.EffectLines)
	{
		UTextBlock* EffectLabel = MakeText(EffectLine, EffectFontSize, SurvivorUI::Text());
		EffectLabel->SetAutoWrapText(true);
		if (UVerticalBoxSlot* EffectSlot = Body->AddChildToVerticalBox(EffectLabel))
		{
			EffectSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		}
	}

	// 남은 공간
	USpacer* Filler = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	if (UVerticalBoxSlot* FillerSlot = Body->AddChildToVerticalBox(Filler))
	{
		FillerSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// --- 아래: 설명, 키 ---
	if (!Display.FlavorText.IsEmpty())
	{
		UTextBlock* FlavorLabel = MakeText(Display.FlavorText, FlavorFontSize, SurvivorUI::SubText());
		FlavorLabel->SetAutoWrapText(true);
		if (UVerticalBoxSlot* FlavorSlot = Body->AddChildToVerticalBox(FlavorLabel))
		{
			FlavorSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 8.f));
		}
	}

	UTextBlock* KeyHint = MakeText(FText::Format(LOCTEXT("KeyHint", "[{0}]"), FText::AsNumber(ChoiceIndex + 1)), CategoryFontSize, SurvivorUI::SubText());
	if (UVerticalBoxSlot* KeySlot = Body->AddChildToVerticalBox(KeyHint))
	{
		KeySlot->SetHorizontalAlignment(HAlign_Center);
	}

	return CardButton;
}

FReply USurvivorLevelUpWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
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

	// 다시 뽑기
	if (Key == EKeys::R || Key == EKeys::Gamepad_FaceButton_Top)
	{
		if (!InKeyEvent.IsRepeat())
		{
			RequestReroll();
		}
		return FReply::Handled();
	}

	// 고르고 있는 카드 제외
	if (Key == EKeys::X || Key == EKeys::Gamepad_FaceButton_Left)
	{
		if (!InKeyEvent.IsRepeat() && HighlightIndex != INDEX_NONE)
		{
			RequestBanish(HighlightIndex);
		}
		return FReply::Handled();
	}

	// 숫자 키 = 고르기, Shift + 숫자 키 = 제외
	const int32 ChoiceIndex = SurvivorLevelUpWidgetPrivate::GetChoiceIndexForKey(Key);
	if (ChoiceIndex != INDEX_NONE)
	{
		if (!InKeyEvent.IsRepeat())
		{
			if (InKeyEvent.IsShiftDown())
			{
				RequestBanish(ChoiceIndex);
			}
			else
			{
				Select(ChoiceIndex);
			}
		}
		return FReply::Handled();
	}

	// 방향키 / 게임패드: 카드를 옮겨 고르고 확인
	if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left)
	{
		MoveHighlight(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right)
	{
		MoveHighlight(1);
		return FReply::Handled();
	}
	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		if (!InKeyEvent.IsRepeat() && HighlightIndex != INDEX_NONE)
		{
			Select(HighlightIndex);
		}
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void USurvivorLevelUpWidget::MoveHighlight(int32 Direction)
{
	if (NumChoices <= 0)
	{
		return;
	}

	if (HighlightIndex == INDEX_NONE)
	{
		// 처음 누르면 가장자리 카드부터
		HighlightIndex = Direction > 0 ? 0 : NumChoices - 1;
	}
	else
	{
		HighlightIndex = (HighlightIndex + Direction + NumChoices) % NumChoices;
	}
	ApplyHighlight();
}

void USurvivorLevelUpWidget::ApplyHighlight()
{
	for (int32 CardIndex = 0; CardIndex < CardButtons.Num(); ++CardIndex)
	{
		if (!CardButtons[CardIndex] || !CardStyles.IsValidIndex(CardIndex))
		{
			continue;
		}

		FButtonStyle Style = CardStyles[CardIndex];
		if (CardIndex == HighlightIndex)
		{
			// 고르고 있는 카드는 마우스를 올린 것처럼 보인다
			Style.SetNormal(Style.Hovered);
		}
		CardButtons[CardIndex]->SetStyle(Style);
	}
}

void USurvivorLevelUpWidget::HandleCard0Clicked() { Select(0); }
void USurvivorLevelUpWidget::HandleCard1Clicked() { Select(1); }
void USurvivorLevelUpWidget::HandleCard2Clicked() { Select(2); }
void USurvivorLevelUpWidget::HandleCard3Clicked() { Select(3); }
void USurvivorLevelUpWidget::HandleRerollClicked() { RequestReroll(); }
void USurvivorLevelUpWidget::HandleBanish0Clicked() { RequestBanish(0); }
void USurvivorLevelUpWidget::HandleBanish1Clicked() { RequestBanish(1); }
void USurvivorLevelUpWidget::HandleBanish2Clicked() { RequestBanish(2); }
void USurvivorLevelUpWidget::HandleBanish3Clicked() { RequestBanish(3); }

bool USurvivorLevelUpWidget::IsInputBlocked() const
{
	return FPlatformTime::Seconds() - ShownTime < CurrentInputDelay;
}

void USurvivorLevelUpWidget::RequestReroll()
{
	if (NumChoices <= 0 || Actions.RerollsLeft <= 0 || IsInputBlocked())
	{
		return;
	}
	OnRerollRequested.Broadcast();
}

void USurvivorLevelUpWidget::RequestBanish(int32 ChoiceIndex)
{
	if (ChoiceIndex < 0 || ChoiceIndex >= NumChoices || Actions.BanishesLeft <= 0
		|| !Actions.Banishable.IsValidIndex(ChoiceIndex) || !Actions.Banishable[ChoiceIndex] || IsInputBlocked())
	{
		return;
	}
	OnBanishRequested.Broadcast(ChoiceIndex);
}

void USurvivorLevelUpWidget::Select(int32 ChoiceIndex)
{
	if (ChoiceIndex < 0 || ChoiceIndex >= NumChoices)
	{
		return;
	}
	if (IsInputBlocked())
	{
		return;
	}

	// 같은 선택이 두 번 들어가지 않게 (다음 선택지는 ShowChoices 로 다시 채워진다)
	NumChoices = 0;
	OnChoiceSelected.Broadcast(ChoiceIndex);
}

#undef LOCTEXT_NAMESPACE
