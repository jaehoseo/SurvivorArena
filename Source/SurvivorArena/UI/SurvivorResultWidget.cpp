// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorResultWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "UI/SurvivorUIStyle.h"

#define LOCTEXT_NAMESPACE "SurvivorResult"

USurvivorResultWidget::USurvivorResultWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsFocusable = true;
	SetVisibility(ESlateVisibility::Visible); // 뒤쪽으로 마우스 입력이 새지 않게

	TitleLabel = LOCTEXT("Title", "쓰러졌습니다");
	ClearedTitleLabel = LOCTEXT("ClearedTitle", "스테이지 클리어");
	TimeLabel = LOCTEXT("Time", "버틴 시간");
	LevelLabel = LOCTEXT("Level", "레벨");
	KillsLabel = LOCTEXT("Kills", "처치한 몬스터");
	DamageLabel = LOCTEXT("Damage", "준 피해");
	WeaponsLabel = LOCTEXT("Weapons", "무기");
	PassivesLabel = LOCTEXT("Passives", "패시브");
	WeaponDamageLabel = LOCTEXT("WeaponDamage", "무기별 누적 피해");
	WeaponDamageDetailFormat = LOCTEXT("WeaponDamageDetail", "{0} · 초당 {1}");
	RetryLabel = LOCTEXT("Retry", "다시 하기");
	TitleButtonLabel = LOCTEXT("ToTitle", "타이틀로");
}

FText USurvivorResultWidget::FormatTime(float Seconds)
{
	const int32 Total = FMath::Max(FMath::FloorToInt(Seconds), 0);
	const int32 Hours = Total / 3600;
	const int32 Minutes = (Total / 60) % 60;
	const int32 Secs = Total % 60;
	return Hours > 0
		? FText::FromString(FString::Printf(TEXT("%d:%02d:%02d"), Hours, Minutes, Secs))
		: FText::FromString(FString::Printf(TEXT("%02d:%02d"), Minutes, Secs));
}

TSharedRef<SWidget> USurvivorResultWidget::RebuildWidget()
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

UTextBlock* USurvivorResultWidget::MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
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

UTextBlock* USurvivorResultWidget::AddStatRow(UVerticalBox* Parent, const FText& Label)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(Row))
	{
		RowSlot->SetPadding(FMargin(0.f, 4.f));
	}

	UTextBlock* LabelText = MakeText(Label, 20, SurvivorUI::SubText());
	if (UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(LabelText))
	{
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* ValueText = MakeText(FText::GetEmpty(), 24, SurvivorUI::Text(), true);
	if (UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(ValueText))
	{
		ValueSlot->SetVerticalAlignment(VAlign_Center);
	}
	return ValueText;
}

UHorizontalBox* USurvivorResultWidget::AddItemSection(UVerticalBox* Parent, const FText& Label)
{
	UTextBlock* LabelText = MakeText(Label, 16, SurvivorUI::SubText());
	if (UVerticalBoxSlot* LabelSlot = Parent->AddChildToVerticalBox(LabelText))
	{
		LabelSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 6.f));
	}

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Parent->AddChildToVerticalBox(Row);
	return Row;
}

UButton* USurvivorResultWidget::MakeButton(const FText& Label, bool bPrimary)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetStyle(bPrimary ? SurvivorUI::SelectedButtonStyle() : SurvivorUI::DefaultButtonStyle());
	Button->IsFocusable = false; // 키 입력은 창이 받는다

	USizeBox* ButtonBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ButtonBox->SetWidthOverride(220.f);
	ButtonBox->SetHeightOverride(52.f);
	Button->AddChild(ButtonBox);

	UTextBlock* LabelText = MakeText(Label, 20, SurvivorUI::Text(), bPrimary);
	LabelText->SetJustification(ETextJustify::Center);
	ButtonBox->AddChild(LabelText);
	if (USizeBoxSlot* LabelSlot = Cast<USizeBoxSlot>(LabelText->Slot))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	return Button;
}

void USurvivorResultWidget::BuildDefaultLayout()
{
	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("RootOverlay"));
	WidgetTree->RootWidget = RootOverlay;

	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.72f));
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

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(SurvivorUI::PanelBackground());
	Panel->SetPadding(FMargin(44.f, 36.f));
	PanelBox->AddChild(Panel);

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Content"));
	Panel->AddChild(Content);

	TitleText = MakeText(TitleLabel, 40, TitleColor, true);
	TitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* TitleSlot = Content->AddChildToVerticalBox(TitleText))
	{
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 26.f));
	}

	// 왼쪽: 기록 + 가졌던 무기/패시브 | 오른쪽: 무기별 누적 피해
	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Columns"));
	Content->AddChildToVerticalBox(Columns);

	UVerticalBox* SummaryColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SummaryColumn"));
	if (UHorizontalBoxSlot* SummarySlot = Columns->AddChildToHorizontalBox(SummaryColumn))
	{
		SummarySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	TimeValue = AddStatRow(SummaryColumn, TimeLabel);
	LevelValue = AddStatRow(SummaryColumn, LevelLabel);
	KillsValue = AddStatRow(SummaryColumn, KillsLabel);
	DamageValue = AddStatRow(SummaryColumn, DamageLabel);

	WeaponRow = AddItemSection(SummaryColumn, WeaponsLabel);
	PassiveRow = AddItemSection(SummaryColumn, PassivesLabel);

	USizeBox* WeaponDamageBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("WeaponDamageBox"));
	WeaponDamageBox->SetWidthOverride(WeaponDamageWidth);
	if (UHorizontalBoxSlot* WeaponDamageSlot = Columns->AddChildToHorizontalBox(WeaponDamageBox))
	{
		WeaponDamageSlot->SetPadding(FMargin(48.f, 0.f, 0.f, 0.f));
	}

	UVerticalBox* WeaponDamageColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("WeaponDamageColumn"));
	WeaponDamageBox->AddChild(WeaponDamageColumn);

	UTextBlock* WeaponDamageTitle = MakeText(WeaponDamageLabel, 16, SurvivorUI::SubText());
	if (UVerticalBoxSlot* WeaponDamageTitleSlot = WeaponDamageColumn->AddChildToVerticalBox(WeaponDamageTitle))
	{
		WeaponDamageTitleSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 12.f));
	}

	// 무기가 많으면 스크롤
	USizeBox* WeaponDamageListBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("WeaponDamageListBox"));
	WeaponDamageListBox->SetMaxDesiredHeight(WeaponDamageMaxHeight);
	WeaponDamageColumn->AddChildToVerticalBox(WeaponDamageListBox);

	UScrollBox* WeaponDamageScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("WeaponDamageScroll"));
	WeaponDamageListBox->AddChild(WeaponDamageScroll);

	WeaponDamageList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("WeaponDamageList"));
	WeaponDamageScroll->AddChild(WeaponDamageList);

	// [다시 하기] [타이틀로]
	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Buttons"));
	if (UVerticalBoxSlot* ButtonsSlot = Content->AddChildToVerticalBox(Buttons))
	{
		ButtonsSlot->SetHorizontalAlignment(HAlign_Center);
		ButtonsSlot->SetPadding(FMargin(0.f, 32.f, 0.f, 0.f));
	}

	UButton* RetryButton = MakeButton(RetryLabel, true);
	RetryButton->OnClicked.AddDynamic(this, &USurvivorResultWidget::HandleRetryClicked);
	if (UHorizontalBoxSlot* RetrySlot = Buttons->AddChildToHorizontalBox(RetryButton))
	{
		RetrySlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}

	UButton* TitleButton = MakeButton(TitleButtonLabel, false);
	TitleButton->OnClicked.AddDynamic(this, &USurvivorResultWidget::HandleTitleClicked);
	if (UHorizontalBoxSlot* TitleButtonSlot = Buttons->AddChildToHorizontalBox(TitleButton))
	{
		TitleButtonSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
	}
}

void USurvivorResultWidget::ShowSummary(const FSurvivorRunSummary& Summary)
{
	TakeWidget(); // 레이아웃부터
	if (!TimeValue)
	{
		return;
	}

	FNumberFormattingOptions Grouping;
	Grouping.UseGrouping = true;
	Grouping.MaximumFractionalDigits = 0;

	if (TitleText)
	{
		TitleText->SetText(Summary.bCleared ? ClearedTitleLabel : TitleLabel);
		TitleText->SetColorAndOpacity(Summary.bCleared ? ClearedTitleColor : TitleColor);
	}

	TimeValue->SetText(FormatTime(Summary.SurvivalTime));
	LevelValue->SetText(FText::AsNumber(Summary.Level));
	KillsValue->SetText(FText::AsNumber(Summary.Kills, &Grouping));
	DamageValue->SetText(FText::AsNumber(FMath::RoundToInt(Summary.DamageDealt), &Grouping));

	FillItems(WeaponRow, Summary.Weapons);
	FillItems(PassiveRow, Summary.Passives);
	FillWeaponDamage(Summary.WeaponDamage);

	ShownTime = FPlatformTime::Seconds();
	bActionTaken = false;
}

void USurvivorResultWidget::FillItems(UHorizontalBox* Row, const TArray<FSurvivorResultItem>& Items)
{
	if (!Row)
	{
		return;
	}
	Row->ClearChildren();

	if (Items.Num() == 0)
	{
		Row->AddChildToHorizontalBox(MakeText(LOCTEXT("None", "-"), 16, SurvivorUI::SubText()));
		return;
	}

	for (const FSurvivorResultItem& Item : Items)
	{
		if (UHorizontalBoxSlot* ItemSlot = Row->AddChildToHorizontalBox(MakeItemIcon(Item, ItemIconSize)))
		{
			ItemSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
		}
	}
}

UWidget* USurvivorResultWidget::MakeItemIcon(const FSurvivorResultItem& Item, float Size)
{
	USizeBox* ItemBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ItemBox->SetWidthOverride(Size);
	ItemBox->SetHeightOverride(Size);
	ItemBox->SetToolTipText(Item.Name);

	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(FLinearColor(Item.Color.R * 0.45f, Item.Color.G * 0.45f, Item.Color.B * 0.45f, 0.9f));
	Frame->SetPadding(FMargin(2.f));
	ItemBox->AddChild(Frame);

	UOverlay* ItemOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Frame->AddChild(ItemOverlay);

	UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	UObject* IconObject = Item.Icon.IsValid() ? Item.Icon.TryLoad() : nullptr;
	if (IconObject)
	{
		Icon->SetBrushResourceObject(IconObject);
	}
	else
	{
		Icon->SetColorAndOpacity(FLinearColor(Item.Color.R, Item.Color.G, Item.Color.B, 0.6f));
	}
	if (UOverlaySlot* IconSlot = ItemOverlay->AddChildToOverlay(Icon))
	{
		IconSlot->SetHorizontalAlignment(HAlign_Fill);
		IconSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UTextBlock* LevelText = MakeText(Item.bMaxLevel ? LOCTEXT("Max", "MAX") : FText::AsNumber(Item.Level), 10,
		Item.bMaxLevel ? SurvivorUI::Accent() : FLinearColor::White, true);
	if (UOverlaySlot* LevelSlot = ItemOverlay->AddChildToOverlay(LevelText))
	{
		LevelSlot->SetHorizontalAlignment(HAlign_Right);
		LevelSlot->SetVerticalAlignment(VAlign_Bottom);
	}
	return ItemBox;
}

void USurvivorResultWidget::FillWeaponDamage(const TArray<FSurvivorResultItem>& Items)
{
	if (!WeaponDamageList)
	{
		return;
	}
	WeaponDamageList->ClearChildren();

	if (Items.Num() == 0)
	{
		WeaponDamageList->AddChildToVerticalBox(MakeText(LOCTEXT("None", "-"), 16, SurvivorUI::SubText()));
		return;
	}

	float TopDamage = 0.f;
	float TotalDamage = 0.f;
	for (const FSurvivorResultItem& Item : Items)
	{
		TopDamage = FMath::Max(TopDamage, Item.Damage);
		TotalDamage += FMath::Max(Item.Damage, 0.f);
	}

	for (const FSurvivorResultItem& Item : Items)
	{
		if (UVerticalBoxSlot* RowSlot = WeaponDamageList->AddChildToVerticalBox(MakeWeaponDamageRow(Item, TopDamage, TotalDamage)))
		{
			RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		}
	}
}

UWidget* USurvivorResultWidget::MakeWeaponDamageRow(const FSurvivorResultItem& Item, float TopDamage, float TotalDamage)
{
	FNumberFormattingOptions Grouping;
	Grouping.UseGrouping = true;
	Grouping.MaximumFractionalDigits = 0;

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(MakeItemIcon(Item, WeaponDamageIconSize)))
	{
		IconSlot->SetVerticalAlignment(VAlign_Center);
	}

	// 이름 ............ 피해
	// [막대 ───────] 34% · 초당 120
	UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* InfoSlot = Row->AddChildToHorizontalBox(Info))
	{
		InfoSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		InfoSlot->SetVerticalAlignment(VAlign_Center);
		InfoSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}

	UHorizontalBox* TopLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Info->AddChildToVerticalBox(TopLine);

	UTextBlock* NameText = MakeText(Item.Name, 17, SurvivorUI::Text());
	NameText->SetClipping(EWidgetClipping::ClipToBounds);
	if (UHorizontalBoxSlot* NameSlot = TopLine->AddChildToHorizontalBox(NameText))
	{
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	const bool bDealtDamage = Item.Damage > 0.f;
	UTextBlock* DamageText = MakeText(FText::AsNumber(FMath::RoundToInt(Item.Damage), &Grouping), 19,
		bDealtDamage ? SurvivorUI::Text() : SurvivorUI::SubText(), true);
	if (UHorizontalBoxSlot* DamageSlot = TopLine->AddChildToHorizontalBox(DamageText))
	{
		DamageSlot->SetVerticalAlignment(VAlign_Center);
		DamageSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}

	UHorizontalBox* BottomLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* BottomSlot = Info->AddChildToVerticalBox(BottomLine))
	{
		BottomSlot->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
	}

	// 막대 = 1등 무기 대비
	USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BarBox->SetHeightOverride(WeaponDamageBarHeight);
	if (UHorizontalBoxSlot* BarSlot = BottomLine->AddChildToHorizontalBox(BarBox))
	{
		BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BarSlot->SetVerticalAlignment(VAlign_Center);
	}

	UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	Bar->WidgetStyle
		.SetBackgroundImage(FSlateColorBrush(WeaponDamageBarBackgroundColor))
		.SetFillImage(FSlateColorBrush(FLinearColor::White))
		.SetMarqueeImage(FSlateColorBrush(FLinearColor::White));
	Bar->SetFillColorAndOpacity(Item.Color);
	Bar->SetPercent(TopDamage > 0.f ? FMath::Clamp(Item.Damage / TopDamage, 0.f, 1.f) : 0.f);
	BarBox->AddChild(Bar);

	// 전체 중 비율 · 가진 시간 동안의 초당 피해 (폭을 고정해 막대 길이를 맞춘다)
	FNumberFormattingOptions PercentOptions;
	PercentOptions.MaximumFractionalDigits = 0;
	const FText ShareText = FText::AsPercent(TotalDamage > 0.f ? FMath::Max(Item.Damage, 0.f) / TotalDamage : 0.f, &PercentOptions);

	USizeBox* DetailBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	DetailBox->SetWidthOverride(150.f);
	if (UHorizontalBoxSlot* DetailSlot = BottomLine->AddChildToHorizontalBox(DetailBox))
	{
		DetailSlot->SetVerticalAlignment(VAlign_Center);
		DetailSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}

	UTextBlock* DetailText = MakeText(FText::Format(WeaponDamageDetailFormat, ShareText,
		FText::AsNumber(FMath::RoundToInt(Item.DamagePerSecond), &Grouping)), 13, SurvivorUI::SubText());
	DetailText->SetJustification(ETextJustify::Right);
	DetailBox->AddChild(DetailText);
	return Row;
}

bool USurvivorResultWidget::CanAcceptInput() const
{
	return !bActionTaken && FPlatformTime::Seconds() - ShownTime >= InputDelay;
}

FReply USurvivorResultWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		if (!InKeyEvent.IsRepeat())
		{
			HandleRetryClicked();
		}
		return FReply::Handled();
	}
	if (Key == EKeys::Gamepad_FaceButton_Right)
	{
		if (!InKeyEvent.IsRepeat())
		{
			HandleTitleClicked();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void USurvivorResultWidget::HandleRetryClicked()
{
	if (!CanAcceptInput())
	{
		return;
	}
	bActionTaken = true;
	OnRetryRequested.Broadcast();
}

void USurvivorResultWidget::HandleTitleClicked()
{
	if (!CanAcceptInput())
	{
		return;
	}
	bActionTaken = true;
	OnTitleRequested.Broadcast();
}

#undef LOCTEXT_NAMESPACE
