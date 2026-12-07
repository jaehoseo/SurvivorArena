// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorPauseInfoWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Stats/SurvivorHealthComponent.h"
#include "Stats/SurvivorStatComponent.h"
#include "Stats/SurvivorStatSettings.h"
#include "UI/SurvivorUIStyle.h"
#include "Weapons/SurvivorSkillDatabase.h"
#include "Weapons/SurvivorWeaponSettings.h"

#define LOCTEXT_NAMESPACE "SurvivorPauseInfo"

namespace SurvivorPauseInfoPrivate
{
	FLinearColor ScaleColor(const FLinearColor& Color, float Factor, float Alpha)
	{
		return FLinearColor(Color.R * Factor, Color.G * Factor, Color.B * Factor, Alpha);
	}

	/** 아이콘 칸 버튼: 바탕 = 계열 색 (마우스를 올리면 밝게) */
	FButtonStyle MakeSlotStyle(const FLinearColor& BaseColor, bool bFilled)
	{
		const FLinearColor Normal = bFilled ? ScaleColor(BaseColor, 0.45f, 0.95f) : BaseColor;
		const FLinearColor Hovered = bFilled ? ScaleColor(BaseColor, 0.8f, 1.f) : BaseColor;
		const FLinearColor Pressed = bFilled ? ScaleColor(BaseColor, 0.3f, 1.f) : BaseColor;

		FButtonStyle Style;
		Style.SetNormal(FSlateColorBrush(Normal))
			.SetHovered(FSlateColorBrush(Hovered))
			.SetPressed(FSlateColorBrush(Pressed))
			.SetDisabled(FSlateColorBrush(Normal))
			.SetNormalPadding(FMargin(2.f))
			.SetPressedPadding(FMargin(2.f));
		return Style;
	}

	bool IsWeaponDamageStat(FName StatId)
	{
		return StatId.ToString().StartsWith(TEXT("WeaponDamage."));
	}
}

// ---------------------------------------------------------------------------------------------------------------------

void USurvivorPauseSlotProxy::HandleClicked()
{
	if (USurvivorPauseInfoWidget* Widget = Owner.Get())
	{
		Widget->HandleSlotClicked(ItemType, SlotIndex);
	}
}

// ---------------------------------------------------------------------------------------------------------------------

USurvivorPauseInfoWidget::USurvivorPauseInfoWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 패널 밖은 클릭이 가운데 옵션 패널로 지나가게
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	WeaponsTitle = LOCTEXT("WeaponsTitle", "무기  {0} / {1}");
	PassivesTitle = LOCTEXT("PassivesTitle", "패시브  {0} / {1}");
	StatsTitle = LOCTEXT("StatsTitle", "능력치");
	WeaponDamageStatsTitle = LOCTEXT("WeaponGroupStatsTitle", "무기 묶음별 능력치 (패시브)");
	DetailHint = LOCTEXT("DetailHint", "아이콘을 누르면 자세한 수치를 볼 수 있습니다.");
}

TSharedRef<SWidget> USurvivorPauseInfoWidget::RebuildWidget()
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

FReply USurvivorPauseInfoWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// 패널 바탕을 누른 클릭이 뒤의 게임 화면으로 새지 않게 (포커스는 옮기지 않는다 → Esc 는 계속 옵션 팝업이 받음)
	return FReply::Handled();
}

void USurvivorPauseInfoWidget::Refresh(USurvivorWeaponComponent* InWeapons, USurvivorStatComponent* InStats, USurvivorHealthComponent* InHealth)
{
	TakeWidget(); // 레이아웃부터

	WeaponSource = InWeapons;
	StatSource = InStats;
	HealthSource = InHealth;

	// 고르고 있던 것이 없어졌으면 선택 해제
	if (!SelectedId.IsNone())
	{
		const bool bStillOwned = InWeapons && (SelectedDataType == ESurvivorRewardType::Weapon
			? InWeapons->GetWeaponLevel(SelectedId) > 0
			: InWeapons->GetPassiveLevel(SelectedId) > 0);
		if (!bStillOwned)
		{
			SelectedId = NAME_None;
		}
	}

	FillSlots();
	RefreshSelectionOutline();
	RefreshDetail();
	RefreshStats();
}

void USurvivorPauseInfoWidget::HandleSlotClicked(ESurvivorRewardType ItemType, int32 SlotIndex)
{
	FSurvivorSlotItem Item;
	if (!GetSlotItem(ItemType, SlotIndex, Item))
	{
		return;
	}

	SelectedType = ItemType;
	SelectedDataType = Item.DataType;
	SelectedId = Item.Id;
	RefreshSelectionOutline();
	RefreshDetail();
}

bool USurvivorPauseInfoWidget::GetSlotItem(ESurvivorRewardType ItemType, int32 SlotIndex, FSurvivorSlotItem& OutItem) const
{
	const USurvivorWeaponComponent* Weapons = WeaponSource.Get();
	if (!Weapons)
	{
		return false;
	}
	const TArray<FSurvivorSlotItem> Items = Weapons->GetSlotItems(ItemType);
	if (!Items.IsValidIndex(SlotIndex))
	{
		return false;
	}
	OutItem = Items[SlotIndex];
	return true;
}

FName USurvivorPauseInfoWidget::GetItemId(ESurvivorRewardType ItemType, int32 SlotIndex) const
{
	FSurvivorSlotItem Item;
	return GetSlotItem(ItemType, SlotIndex, Item) ? Item.Id : NAME_None;
}

// ---------------------------------------------------------------------------------------------------------------------
// 아이콘 칸
// ---------------------------------------------------------------------------------------------------------------------

void USurvivorPauseInfoWidget::FillSlots()
{
	using namespace SurvivorPauseInfoPrivate;

	const USurvivorWeaponComponent* Weapons = WeaponSource.Get();
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	// 무기 칸 = 공격 무기, 패시브 칸 = 패시브 + 버프/오라/회복 스킬
	const TArray<FSurvivorSlotItem> WeaponItems = Weapons ? Weapons->GetSlotItems(ESurvivorRewardType::Weapon) : TArray<FSurvivorSlotItem>();
	const TArray<FSurvivorSlotItem> PassiveItems = Weapons ? Weapons->GetSlotItems(ESurvivorRewardType::Passive) : TArray<FSurvivorSlotItem>();
	const int32 NumWeapons = WeaponItems.Num();
	const int32 NumPassives = PassiveItems.Num();
	if (WeaponsTitleText)
	{
		WeaponsTitleText->SetText(FText::Format(WeaponsTitle, FText::AsNumber(NumWeapons), FText::AsNumber(Settings->MaxWeaponSlots)));
	}
	if (PassivesTitleText)
	{
		PassivesTitleText->SetText(FText::Format(PassivesTitle, FText::AsNumber(NumPassives), FText::AsNumber(Settings->MaxPassiveSlots)));
	}

	// 칸 하나 채우기 / 비우기
	auto FillSlot = [](UButton* Button, UImage* Icon, UTextBlock* LevelLabel, const FSoftObjectPath& IconPath, const FText& Name,
		const FLinearColor& TypeColor, int32 Level, bool bMaxLevel)
	{
		Button->SetStyle(MakeSlotStyle(TypeColor, true));
		Button->SetIsEnabled(true);
		Button->SetToolTipText(Name);

		UObject* IconObject = IconPath.IsValid() ? IconPath.TryLoad() : nullptr;
		if (IconObject)
		{
			Icon->SetBrushResourceObject(IconObject); // Texture2D 또는 PaperSprite
			Icon->SetColorAndOpacity(FLinearColor::White);
		}
		else
		{
			Icon->SetBrushResourceObject(nullptr);
			Icon->SetColorAndOpacity(ScaleColor(TypeColor, 1.f, 0.6f));
		}
		Icon->SetVisibility(ESlateVisibility::HitTestInvisible);

		LevelLabel->SetText(bMaxLevel ? LOCTEXT("SlotMaxLevel", "MAX") : FText::AsNumber(Level));
		LevelLabel->SetColorAndOpacity(FSlateColor(bMaxLevel ? SurvivorUI::Accent() : FLinearColor::White));
		LevelLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	};
	auto ClearSlot = [this](UButton* Button, UImage* Icon, UTextBlock* LevelLabel)
	{
		Button->SetStyle(MakeSlotStyle(EmptySlotColor, false));
		Button->SetIsEnabled(false);
		Button->SetToolTipText(FText::GetEmpty());
		Icon->SetVisibility(ESlateVisibility::Hidden);
		LevelLabel->SetVisibility(ESlateVisibility::Hidden);
	};

	auto FillRow = [&](const TArray<FSurvivorSlotItem>& Items, const TArray<UButton*>& Buttons, const TArray<UImage*>& Icons, const TArray<UTextBlock*>& Levels)
	{
		for (int32 SlotIndex = 0; SlotIndex < Buttons.Num(); ++SlotIndex)
		{
			if (Items.IsValidIndex(SlotIndex))
			{
				const FSurvivorSlotItem& Item = Items[SlotIndex];
				FillSlot(Buttons[SlotIndex], Icons[SlotIndex], Levels[SlotIndex], Item.Icon, Item.Name,
					Settings->GetWeaponTypeColor(Item.WeaponType), Item.Level, Item.bMaxLevel);
			}
			else
			{
				ClearSlot(Buttons[SlotIndex], Icons[SlotIndex], Levels[SlotIndex]);
			}
		}
	};
	FillRow(WeaponItems, WeaponButtons, WeaponIcons, WeaponLevels);
	FillRow(PassiveItems, PassiveButtons, PassiveIcons, PassiveLevels);
}

void USurvivorPauseInfoWidget::RefreshSelectionOutline()
{
	auto Apply = [this](const TArray<UBorder*>& Outlines, ESurvivorRewardType ItemType)
	{
		for (int32 SlotIndex = 0; SlotIndex < Outlines.Num(); ++SlotIndex)
		{
			const bool bSelected = !SelectedId.IsNone() && SelectedType == ItemType && GetItemId(ItemType, SlotIndex) == SelectedId;
			Outlines[SlotIndex]->SetBrushColor(bSelected ? SelectedSlotColor : FLinearColor::Transparent);
		}
	};
	Apply(WeaponOutlines, ESurvivorRewardType::Weapon);
	Apply(PassiveOutlines, ESurvivorRewardType::Passive);
}

// ---------------------------------------------------------------------------------------------------------------------
// 상세 수치
// ---------------------------------------------------------------------------------------------------------------------

void USurvivorPauseInfoWidget::RefreshDetail()
{
	using namespace SurvivorPauseInfoPrivate;

	if (!DetailBox)
	{
		return;
	}
	DetailBox->ClearChildren();

	const USurvivorWeaponComponent* Weapons = WeaponSource.Get();
	if (!Weapons || SelectedId.IsNone())
	{
		UTextBlock* Hint = MakeText(DetailHint, DetailFontSize, SurvivorUI::SubText());
		Hint->SetAutoWrapText(true);
		DetailBox->AddChildToVerticalBox(Hint);
		return;
	}

	const FSurvivorRewardDisplay Display = Weapons->DescribeOwned(SelectedDataType, SelectedId);
	const FLinearColor Accent = Display.AccentColor;

	// [아이콘] [이름 / Lv · 등급 / 계열]
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* HeaderSlot = DetailBox->AddChildToVerticalBox(Header))
	{
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconBox->SetWidthOverride(SlotSize);
	IconBox->SetHeightOverride(SlotSize);
	if (UHorizontalBoxSlot* IconSlot = Header->AddChildToHorizontalBox(IconBox))
	{
		IconSlot->SetVerticalAlignment(VAlign_Top);
	}
	UBorder* IconFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	IconFrame->SetBrushColor(Display.GradeText.IsEmpty() ? ScaleColor(Accent, 0.35f, 1.f) : ScaleColor(Display.GradeColor, 0.8f, 1.f));
	IconFrame->SetPadding(FMargin(2.f));
	IconBox->AddChild(IconFrame);
	if (UObject* IconObject = Display.Icon.IsValid() ? Display.Icon.TryLoad() : nullptr)
	{
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetBrushResourceObject(IconObject);
		IconFrame->AddChild(Icon);
	}

	UVerticalBox* HeaderText = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* HeaderTextSlot = Header->AddChildToHorizontalBox(HeaderText))
	{
		HeaderTextSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
		HeaderTextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	UTextBlock* NameText = MakeText(Display.Name, DetailNameFontSize, SurvivorUI::Text(), true);
	NameText->SetAutoWrapText(true);
	HeaderText->AddChildToVerticalBox(NameText);

	UHorizontalBox* LevelRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	HeaderText->AddChildToVerticalBox(LevelRow);
	if (UHorizontalBoxSlot* LevelSlot = LevelRow->AddChildToHorizontalBox(MakeText(Display.LevelText, DetailFontSize, SurvivorUI::Accent(), true)))
	{
		LevelSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}
	if (!Display.GradeText.IsEmpty())
	{
		LevelRow->AddChildToHorizontalBox(MakeText(Display.GradeText, DetailFontSize, Display.GradeColor, true));
	}

	UTextBlock* CategoryText = MakeText(Display.CategoryText, DetailFontSize - 2, Accent);
	CategoryText->SetAutoWrapText(true);
	HeaderText->AddChildToVerticalBox(CategoryText);

	// 수치
	for (const FSurvivorDetailLine& Line : Display.DetailLines)
	{
		AddDetailRow(DetailBox, Line.Label, Line.Value);
	}

	// 데이터 설명
	if (!Display.FlavorText.IsEmpty())
	{
		UTextBlock* Flavor = MakeText(Display.FlavorText, FlavorFontSize, SurvivorUI::SubText());
		Flavor->SetAutoWrapText(true);
		if (UVerticalBoxSlot* FlavorSlot = DetailBox->AddChildToVerticalBox(Flavor))
		{
			FlavorSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
		}
	}
}

void USurvivorPauseInfoWidget::AddDetailRow(UVerticalBox* Parent, const FText& Label, const FText& Value)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(Row))
	{
		RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
	}

	USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LabelBox->SetWidthOverride(DetailLabelWidth);
	LabelBox->AddChild(MakeText(Label, DetailFontSize, SurvivorUI::SubText()));
	if (UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(LabelBox))
	{
		LabelSlot->SetVerticalAlignment(VAlign_Top);
	}

	UTextBlock* ValueText = MakeText(Value, DetailFontSize, SurvivorUI::Text());
	ValueText->SetAutoWrapText(true);
	if (UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(ValueText))
	{
		ValueSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// 스탯
// ---------------------------------------------------------------------------------------------------------------------

void USurvivorPauseInfoWidget::RefreshStats()
{
	using namespace SurvivorPauseInfoPrivate;

	if (!StatList)
	{
		return;
	}
	StatList->ClearChildren();

	const USurvivorStatSettings* StatSettings = USurvivorStatSettings::Get();
	const USurvivorStatComponent* Stats = StatSource.Get();
	auto GetValue = [Stats](const FSurvivorStatDefinition& Definition)
	{
		return Stats ? Stats->GetStat(Definition.Id) : Definition.Clamp(Definition.DefaultValue);
	};

	// 체력: 지금 / 최대
	const USurvivorHealthComponent* Health = HealthSource.Get();
	if (Health)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 0;
		AddStatRow(StatSettings->GetStatDisplayName(SurvivorStats::MaxHealth()),
			FText::Format(LOCTEXT("HealthValue", "{0} / {1}"), FText::AsNumber(FMath::CeilToFloat(Health->GetHealth()), &Options),
				FText::AsNumber(FMath::RoundToFloat(Health->GetMaxHealth()), &Options)),
			SurvivorUI::Accent());
	}

	// 일반 스탯 (정의 순서)
	for (const FSurvivorStatDefinition& Definition : StatSettings->StatDefinitions)
	{
		if ((Health && Definition.Id == SurvivorStats::MaxHealth()) || IsWeaponDamageStat(Definition.Id))
		{
			continue;
		}
		AddStatRow(StatSettings->GetStatDisplayName(Definition.Id), StatSettings->FormatStatValue(Definition.Id, GetValue(Definition)), SurvivorUI::Accent());
	}

	// 묶음별 무기 능력치: 패시브 칸의 무기 스탯(공격력/피해 증가/공격 속도/치명타/넉백 강도)은 같은 묶음(WeaponGroups) 계열 무기에만 붙는다.
	// 묶음마다 위의 전체 값과 다른 스탯만 (+ 계열 피해 스탯이 0 이 아니면)
	const USurvivorWeaponSettings* WeaponSettings = USurvivorWeaponSettings::Get();
	TArray<FName> WeaponTypes;
	TArray<FName> WeaponScopes;
	for (const FSurvivorWeaponTypeInfo& Info : WeaponSettings->WeaponTypes)
	{
		WeaponTypes.Add(Info.Type);
		WeaponScopes.AddUnique(WeaponSettings->GetWeaponStatScope(Info.Type));
	}
	if (Stats)
	{
		for (const FName& Scope : Stats->GetWeaponTypesWithBonuses())
		{
			WeaponScopes.AddUnique(Scope);
		}
	}

	bool bAddedTitle = false;
	auto AddTitleOnce = [this, &bAddedTitle]()
	{
		if (bAddedTitle)
		{
			return;
		}
		bAddedTitle = true;
		if (UVerticalBoxSlot* TitleSlot = StatList->AddChildToVerticalBox(MakeTitle(WeaponDamageStatsTitle)))
		{
			TitleSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 8.f));
		}
	};

	if (Stats)
	{
		for (const FName& Scope : WeaponScopes)
		{
			for (const FName& StatId : WeaponSettings->WeaponTypeStats)
			{
				const float Value = Stats->GetWeaponStat(StatId, Scope);
				if (FMath::IsNearlyEqual(Value, Stats->GetStat(StatId)))
				{
					continue;
				}
				AddTitleOnce();
				AddStatRow(FText::Format(LOCTEXT("WeaponTypeStatLabel", "{0} {1}"), WeaponSettings->GetWeaponScopeName(Scope), StatSettings->GetStatDisplayName(StatId)),
					StatSettings->FormatStatValue(StatId, Value), SurvivorUI::Accent());
			}
		}
	}

	for (const FName& Type : WeaponTypes)
	{
		const FName DamageStatId = SurvivorStats::WeaponDamage(Type);
		if (const FSurvivorStatDefinition* DamageDefinition = StatSettings->FindStat(DamageStatId))
		{
			const float Value = GetValue(*DamageDefinition);
			if (!FMath::IsNearlyZero(Value))
			{
				AddTitleOnce();
				AddStatRow(StatSettings->GetStatDisplayName(DamageStatId), StatSettings->FormatStatValue(DamageStatId, Value), SurvivorUI::Accent());
			}
		}
	}

	if (!bAddedTitle)
	{
		AddTitleOnce();
		AddStatRow(LOCTEXT("NoWeaponTypeStats", "없음"), LOCTEXT("NoWeaponTypeStatsValue", "-"), SurvivorUI::SubText());
	}
}

void USurvivorPauseInfoWidget::AddStatRow(const FText& Label, const FText& Value, const FLinearColor& ValueColor)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* RowSlot = StatList->AddChildToVerticalBox(Row))
	{
		RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}

	if (UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(MakeText(Label, StatFontSize, SurvivorUI::Text())))
	{
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* ValueText = MakeText(Value, StatFontSize, ValueColor, true);
	ValueText->SetJustification(ETextJustify::Right);
	if (UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(ValueText))
	{
		ValueSlot->SetHorizontalAlignment(HAlign_Right);
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		ValueSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// 레이아웃
//
// RootCanvas (클릭 통과)
//  ├ 왼쪽 위 패널: 무기 n/10 [아이콘 칸] / 패시브 n/10 [아이콘 칸] / ─── / 고른 아이콘의 상세 수치
//  └ 오른쪽 위 패널: 능력치 (체력, 스탯..., 계열별 무기 능력치)
// 두 패널 모두 MaxPanelHeight 를 넘으면 스크롤된다.
// ---------------------------------------------------------------------------------------------------------------------

UTextBlock* USurvivorPauseInfoWidget::MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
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

UWidget* USurvivorPauseInfoWidget::MakeTitle(const FText& Text)
{
	return MakeText(Text, TitleFontSize, SurvivorUI::Accent(), true);
}

void USurvivorPauseInfoWidget::BuildSlots(UVerticalBox* Grid, ESurvivorRewardType ItemType, int32 NumSlots)
{
	using namespace SurvivorPauseInfoPrivate;

	const bool bWeapon = ItemType == ESurvivorRewardType::Weapon;
	TArray<UBorder*>& Outlines = bWeapon ? WeaponOutlines : PassiveOutlines;
	TArray<UButton*>& Buttons = bWeapon ? WeaponButtons : PassiveButtons;
	TArray<UImage*>& Icons = bWeapon ? WeaponIcons : PassiveIcons;
	TArray<UTextBlock*>& Levels = bWeapon ? WeaponLevels : PassiveLevels;

	const int32 PerRow = FMath::Max(SlotsPerRow, 1);
	UHorizontalBox* Row = nullptr;
	for (int32 SlotIndex = 0; SlotIndex < NumSlots; ++SlotIndex)
	{
		if (SlotIndex % PerRow == 0)
		{
			Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			if (UVerticalBoxSlot* RowSlot = Grid->AddChildToVerticalBox(Row))
			{
				RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, SlotSpacing));
			}
		}

		USizeBox* SlotBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SlotBox->SetWidthOverride(SlotSize);
		SlotBox->SetHeightOverride(SlotSize);
		if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(SlotBox))
		{
			BoxSlot->SetPadding(FMargin(0.f, 0.f, SlotSpacing, 0.f));
		}

		// 고른 칸 표시 테두리
		UBorder* Outline = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Outline->SetBrushColor(FLinearColor::Transparent);
		Outline->SetPadding(FMargin(3.f));
		SlotBox->AddChild(Outline);

		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Button->SetStyle(MakeSlotStyle(EmptySlotColor, false));
		Button->IsFocusable = false; // 키보드 포커스(Esc)는 옵션 팝업에 둔다
		Button->SetIsEnabled(false);
		Outline->AddChild(Button);

		UOverlay* SlotOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Button->AddChild(SlotOverlay);

		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetVisibility(ESlateVisibility::Hidden);
		if (UOverlaySlot* IconSlot = SlotOverlay->AddChildToOverlay(Icon))
		{
			IconSlot->SetHorizontalAlignment(HAlign_Fill);
			IconSlot->SetVerticalAlignment(VAlign_Fill);
		}

		UTextBlock* LevelText = MakeText(FText::GetEmpty(), SlotLevelFontSize, FLinearColor::White, true);
		LevelText->SetVisibility(ESlateVisibility::Hidden);
		if (UOverlaySlot* LevelSlot = SlotOverlay->AddChildToOverlay(LevelText))
		{
			LevelSlot->SetHorizontalAlignment(HAlign_Right);
			LevelSlot->SetVerticalAlignment(VAlign_Bottom);
			LevelSlot->SetPadding(FMargin(0.f, 0.f, 1.f, -1.f));
		}

		USurvivorPauseSlotProxy* Proxy = NewObject<USurvivorPauseSlotProxy>(this);
		Proxy->Owner = this;
		Proxy->ItemType = ItemType;
		Proxy->SlotIndex = SlotIndex;
		Button->OnClicked.AddDynamic(Proxy, &USurvivorPauseSlotProxy::HandleClicked);
		SlotProxies.Add(Proxy);

		Outlines.Add(Outline);
		Buttons.Add(Button);
		Icons.Add(Icon);
		Levels.Add(LevelText);
	}
}

void USurvivorPauseInfoWidget::BuildDefaultLayout()
{
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	// 패널 하나: [SizeBox(너비, 최대 높이)] > [Border] > [ScrollBox] > [VerticalBox]
	auto MakePanel = [this, RootCanvas](float Width, bool bRightSide, FName PanelName) -> UVerticalBox*
	{
		USizeBox* PanelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), PanelName);
		PanelBox->SetWidthOverride(Width);
		PanelBox->SetMaxDesiredHeight(MaxPanelHeight);
		if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(PanelBox))
		{
			PanelSlot->SetAnchors(FAnchors(bRightSide ? 1.f : 0.f, 0.f));
			PanelSlot->SetAlignment(FVector2D(bRightSide ? 1.f : 0.f, 0.f));
			PanelSlot->SetAutoSize(true);
			PanelSlot->SetPosition(FVector2D(bRightSide ? -ScreenMargin.X : ScreenMargin.X, ScreenMargin.Y));
		}

		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(SurvivorUI::PanelBackground());
		Panel->SetPadding(FMargin(24.f, 20.f));
		PanelBox->AddChild(Panel);

		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Panel->AddChild(Scroll);

		UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Scroll->AddChild(Content);
		return Content;
	};

	// --- 왼쪽: 무기 / 패시브 / 상세 ---
	UVerticalBox* LeftContent = MakePanel(LeftPanelWidth, false, TEXT("InventoryPanel"));

	WeaponsTitleText = MakeText(FText::GetEmpty(), TitleFontSize, SurvivorUI::Accent(), true);
	if (UVerticalBoxSlot* TitleSlot = LeftContent->AddChildToVerticalBox(WeaponsTitleText))
	{
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}
	WeaponGrid = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("WeaponGrid"));
	LeftContent->AddChildToVerticalBox(WeaponGrid);

	PassivesTitleText = MakeText(FText::GetEmpty(), TitleFontSize, SurvivorUI::Accent(), true);
	if (UVerticalBoxSlot* TitleSlot = LeftContent->AddChildToVerticalBox(PassivesTitleText))
	{
		TitleSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 8.f));
	}
	PassiveGrid = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PassiveGrid"));
	LeftContent->AddChildToVerticalBox(PassiveGrid);

	WeaponOutlines.Reset();
	WeaponButtons.Reset();
	WeaponIcons.Reset();
	WeaponLevels.Reset();
	PassiveOutlines.Reset();
	PassiveButtons.Reset();
	PassiveIcons.Reset();
	PassiveLevels.Reset();
	SlotProxies.Reset();
	BuildSlots(WeaponGrid, ESurvivorRewardType::Weapon, Settings->MaxWeaponSlots);
	BuildSlots(PassiveGrid, ESurvivorRewardType::Passive, Settings->MaxPassiveSlots);

	// 구분선
	USizeBox* LineBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LineBox->SetHeightOverride(2.f);
	UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Line->SetBrushColor(SurvivorPauseInfoPrivate::ScaleColor(SurvivorUI::Accent(), 1.f, 0.35f));
	LineBox->AddChild(Line);
	if (UVerticalBoxSlot* LineSlot = LeftContent->AddChildToVerticalBox(LineBox))
	{
		LineSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 14.f));
	}

	DetailBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DetailBox"));
	LeftContent->AddChildToVerticalBox(DetailBox);

	// --- 오른쪽: 능력치 ---
	UVerticalBox* RightContent = MakePanel(RightPanelWidth, true, TEXT("StatsPanel"));
	if (UVerticalBoxSlot* TitleSlot = RightContent->AddChildToVerticalBox(MakeTitle(StatsTitle)))
	{
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}
	StatList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StatList"));
	RightContent->AddChildToVerticalBox(StatList);
}

#undef LOCTEXT_NAMESPACE
