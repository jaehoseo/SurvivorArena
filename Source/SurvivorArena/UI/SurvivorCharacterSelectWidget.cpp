// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorCharacterSelectWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "InputCoreTypes.h"
#include "Stats/SurvivorStatSettings.h"
#include "UI/SurvivorUIStyle.h"
#include "Weapons/SurvivorSkillDatabase.h"
#include "Weapons/SurvivorWeaponSettings.h"

#define LOCTEXT_NAMESPACE "SurvivorCharacterSelect"

namespace SurvivorCharacterSelectPrivate
{
	/** 숫자 키 1~9, 0 -> 타일 번호 0~9 (없으면 INDEX_NONE) */
	int32 GetTileIndexForKey(const FKey& Key)
	{
		static const FKey NumberKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine,
			EKeys::Zero };
		static const FKey NumPadKeys[] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive,
			EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine, EKeys::NumPadZero };
		const int32 NumKeys = UE_ARRAY_COUNT(NumberKeys);
		for (int32 Index = 0; Index < NumKeys; ++Index)
		{
			if (Key == NumberKeys[Index] || Key == NumPadKeys[Index])
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** 정보 창에 늘 보여 주는 능력치 (그 밖의 능력치는 캐릭터가 기본값과 다르게 정했을 때만) */
	TArray<FName> GetBaseStats()
	{
		return {
			SurvivorStats::MaxHealth(), SurvivorStats::Attack(), SurvivorStats::Defense(), SurvivorStats::MoveSpeed(),
			SurvivorStats::AttackSpeed(), SurvivorStats::CritChance(), SurvivorStats::CritDamage(), SurvivorStats::HealthRegen()
		};
	}

	const FLinearColor TileFrameColor(0.10f, 0.10f, 0.14f, 1.f);
	const FLinearColor InfoPanelColor(0.025f, 0.025f, 0.04f, 0.94f);
}

void USurvivorCharacterTileClickProxy::HandleClicked()
{
	if (USurvivorCharacterSelectWidget* Widget = Owner.Get())
	{
		Widget->SelectTile(TileIndex);
	}
}

USurvivorCharacterSelectWidget::USurvivorCharacterSelectWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 키보드/게임패드 입력을 창이 직접 받는다 (버튼은 포커스를 받지 않음)
	bIsFocusable = true;
	SetVisibility(ESlateVisibility::Visible);
}

TSharedRef<SWidget> USurvivorCharacterSelectWidget::RebuildWidget()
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

UTextBlock* USurvivorCharacterSelectWidget::MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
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

UWidget* USurvivorCharacterSelectWidget::MakeSeparator()
{
	UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Line->SetBrushColor(FLinearColor(1.f, 0.78f, 0.38f, 0.25f));
	Line->SetPadding(FMargin(0.f));
	USpacer* Thickness = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	Thickness->SetSize(FVector2D(1.f, 1.f));
	Line->SetContent(Thickness);
	return Line;
}

UButton* USurvivorCharacterSelectWidget::MakeButton(const FText& Label, bool bPrimary, UTextBlock*& OutLabel)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetStyle(bPrimary
		? SurvivorUI::MakeButtonStyle(SurvivorUI::ButtonSelected(), FLinearColor(0.66f, 0.44f, 0.13f, 1.f), SurvivorUI::ButtonPressed())
		: SurvivorUI::DefaultButtonStyle());
	Button->IsFocusable = false; // 키보드 포커스는 창이 가진다

	OutLabel = MakeText(Label, ButtonFontSize, SurvivorUI::Text(), true);
	OutLabel->SetJustification(ETextJustify::Center);
	Button->AddChild(OutLabel);
	return Button;
}

void USurvivorCharacterSelectWidget::BuildDefaultLayout()
{
	using namespace SurvivorCharacterSelectPrivate;

	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("RootOverlay"));
	WidgetTree->RootWidget = RootOverlay;

	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrushColor(SurvivorUI::ScreenBackground());
	if (UOverlaySlot* BackgroundSlot = RootOverlay->AddChildToOverlay(Background))
	{
		BackgroundSlot->SetHorizontalAlignment(HAlign_Fill);
		BackgroundSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Content"));
	if (UOverlaySlot* ContentSlot = RootOverlay->AddChildToOverlay(Content))
	{
		ContentSlot->SetHorizontalAlignment(HAlign_Center);
		ContentSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* TitleText = MakeText(LOCTEXT("Title", "캐릭터 선택"), TitleFontSize, SurvivorUI::Accent(), true);
	if (UVerticalBoxSlot* TitleSlot = Content->AddChildToVerticalBox(TitleText))
	{
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 28.f));
	}

	UHorizontalBox* MainRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MainRow"));
	if (UVerticalBoxSlot* MainSlot = Content->AddChildToVerticalBox(MainRow))
	{
		MainSlot->SetHorizontalAlignment(HAlign_Center);
	}

	// --- 왼쪽: 캐릭터 타일 ---
	UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("CharacterGrid"));
	Grid->SetSlotPadding(FMargin(TileSpacing * 0.5f));
	if (UHorizontalBoxSlot* GridSlot = MainRow->AddChildToHorizontalBox(Grid))
	{
		GridSlot->SetVerticalAlignment(VAlign_Top);
	}

	CharacterIds.Reset();
	TileProxies.Reset();
	TileButtons.Reset();
	TileFrames.Reset();
	TileNames.Reset();

	const int32 NumColumns = FMath::Max(1, Columns);
	const TArray<FSurvivorCharacterDefinition>& Characters = USurvivorStatSettings::Get()->Characters;
	for (int32 Index = 0; Index < Characters.Num(); ++Index)
	{
		CharacterIds.Add(Characters[Index].Id);
		if (UUniformGridSlot* TileSlot = Grid->AddChildToUniformGrid(BuildTile(Index, Characters[Index]), Index / NumColumns, Index % NumColumns))
		{
			TileSlot->SetHorizontalAlignment(HAlign_Fill);
			TileSlot->SetVerticalAlignment(VAlign_Fill);
		}
	}

	// --- 오른쪽: 정보 창 + [뒤로] [시작] ---
	const int32 NumRows = FMath::Max(1, (Characters.Num() + NumColumns - 1) / NumColumns);
	USizeBox* RightBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RightColumn"));
	RightBox->SetWidthOverride(InfoPanelWidth);
	// 타일 칸 높이(초상화 + 이름 두 줄)에 맞춰 두어 고를 때마다 창 크기가 바뀌지 않게
	RightBox->SetMinDesiredHeight(NumRows * (PortraitSize.Y + 80.f) + (NumRows - 1) * TileSpacing);
	if (UHorizontalBoxSlot* RightSlot = MainRow->AddChildToHorizontalBox(RightBox))
	{
		RightSlot->SetPadding(FMargin(36.f, TileSpacing * 0.5f, 0.f, TileSpacing * 0.5f));
		RightSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* RightColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	RightBox->AddChild(RightColumn);

	UBorder* InfoPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InfoPanel"));
	InfoPanel->SetBrushColor(InfoPanelColor);
	InfoPanel->SetPadding(FMargin(28.f, 24.f));
	if (UVerticalBoxSlot* InfoSlot = RightColumn->AddChildToVerticalBox(InfoPanel))
	{
		InfoSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	InfoBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InfoBox"));
	InfoPanel->SetContent(InfoBox);

	UHorizontalBox* ButtonRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ButtonRow"));
	if (UVerticalBoxSlot* ButtonRowSlot = RightColumn->AddChildToVerticalBox(ButtonRow))
	{
		ButtonRowSlot->SetHorizontalAlignment(HAlign_Right);
		ButtonRowSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
	}

	UTextBlock* BackLabel = nullptr;
	BackButton = MakeButton(LOCTEXT("Back", "뒤로"), false, BackLabel);
	BackButton->OnClicked.AddDynamic(this, &USurvivorCharacterSelectWidget::HandleBackClicked);
	USizeBox* BackBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BackBox->SetWidthOverride(ButtonSize.X * 0.7f);
	BackBox->SetHeightOverride(ButtonSize.Y);
	BackBox->AddChild(BackButton);
	if (UHorizontalBoxSlot* BackSlot = ButtonRow->AddChildToHorizontalBox(BackBox))
	{
		BackSlot->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
	}

	UTextBlock* StartLabel = nullptr;
	StartButton = MakeButton(LOCTEXT("Start", "시작"), true, StartLabel);
	StartButton->OnClicked.AddDynamic(this, &USurvivorCharacterSelectWidget::HandleStartClicked);
	USizeBox* StartBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	StartBox->SetWidthOverride(ButtonSize.X);
	StartBox->SetHeightOverride(ButtonSize.Y);
	StartBox->AddChild(StartButton);
	ButtonRow->AddChildToHorizontalBox(StartBox);

	// 키 안내
	UTextBlock* KeyHint = MakeText(LOCTEXT("KeyHint", "방향키 / 숫자 키: 고르기     Enter: 시작     Esc: 뒤로"), 14, SurvivorUI::SubText());
	if (UVerticalBoxSlot* HintSlot = Content->AddChildToVerticalBox(KeyHint))
	{
		HintSlot->SetHorizontalAlignment(HAlign_Center);
		HintSlot->SetPadding(FMargin(0.f, 22.f, 0.f, 0.f));
	}

	// 레이아웃 전에 받은 처음 선택
	SelectedIndex = CharacterIds.IndexOfByKey(PendingSelectedId);
	RefreshSelection();
}

UWidget* USurvivorCharacterSelectWidget::BuildTile(int32 TileIndex, const FSurvivorCharacterDefinition& Character)
{
	// 테두리(고르면 강조 색) > 버튼 > [초상화, 이름, 종족·무기]
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(SurvivorCharacterSelectPrivate::TileFrameColor);
	Frame->SetPadding(FMargin(3.f));
	TileFrames.Add(Frame);

	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style = SurvivorUI::DefaultButtonStyle();
	Style.SetNormalPadding(FMargin(4.f)).SetPressedPadding(FMargin(4.f, 5.f, 4.f, 3.f));
	Button->SetStyle(Style);
	Button->IsFocusable = false;
	Frame->SetContent(Button);
	TileButtons.Add(Button);

	USurvivorCharacterTileClickProxy* Proxy = NewObject<USurvivorCharacterTileClickProxy>(this);
	Proxy->TileIndex = TileIndex;
	Proxy->Owner = this;
	Button->OnClicked.AddDynamic(Proxy, &USurvivorCharacterTileClickProxy::HandleClicked);
	TileProxies.Add(Proxy);

	UVerticalBox* TileContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Button->AddChild(TileContent);

	USizeBox* PortraitBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	PortraitBox->SetWidthOverride(PortraitSize.X);
	PortraitBox->SetHeightOverride(PortraitSize.Y);
	if (UVerticalBoxSlot* PortraitSlot = TileContent->AddChildToVerticalBox(PortraitBox))
	{
		PortraitSlot->SetHorizontalAlignment(HAlign_Center);
	}

	// 초상화 위 오른쪽 아래에 시작 무기 아이콘을 겹친다
	UOverlay* PortraitOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	PortraitBox->AddChild(PortraitOverlay);

	UWidget* PortraitWidget = nullptr;
	UObject* PortraitObject = Character.Portrait.IsValid() ? Character.Portrait.TryLoad() : nullptr;
	if (PortraitObject)
	{
		UImage* Portrait = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Portrait->SetBrushResourceObject(PortraitObject); // Texture2D 또는 PaperSprite
		PortraitWidget = Portrait;
	}
	else
	{
		// 초상화가 없으면 이름 첫 글자
		UBorder* Placeholder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Placeholder->SetBrushColor(FLinearColor(0.06f, 0.06f, 0.09f, 1.f));
		Placeholder->SetHorizontalAlignment(HAlign_Center);
		Placeholder->SetVerticalAlignment(VAlign_Center);
		const FString Name = Character.DisplayName.ToString();
		Placeholder->SetContent(MakeText(FText::FromString(Name.Left(1)), 64, SurvivorUI::SubText(), true));
		PortraitWidget = Placeholder;
	}
	if (UOverlaySlot* PortraitSlot = PortraitOverlay->AddChildToOverlay(PortraitWidget))
	{
		PortraitSlot->SetHorizontalAlignment(HAlign_Fill);
		PortraitSlot->SetVerticalAlignment(VAlign_Fill);
	}

	if (Character.StartingWeapons.Num() > 0)
	{
		if (UOverlaySlot* WeaponSlot = PortraitOverlay->AddChildToOverlay(MakeWeaponTypeBadge(Character.StartingWeapons[0], TileWeaponIconSize)))
		{
			WeaponSlot->SetHorizontalAlignment(HAlign_Right);
			WeaponSlot->SetVerticalAlignment(VAlign_Bottom);
			WeaponSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 6.f));
		}
	}

	UTextBlock* NameText = MakeText(Character.DisplayName.IsEmpty() ? FText::FromName(Character.Id) : Character.DisplayName,
		TileNameFontSize, SurvivorUI::Text(), true);
	NameText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* NameSlot = TileContent->AddChildToVerticalBox(NameText))
	{
		NameSlot->SetHorizontalAlignment(HAlign_Center);
		NameSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}
	TileNames.Add(NameText);

	UTextBlock* SubtitleText = MakeText(Character.Subtitle, TileSubtitleFontSize, SurvivorUI::SubText());
	SubtitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* SubtitleSlot = TileContent->AddChildToVerticalBox(SubtitleText))
	{
		SubtitleSlot->SetHorizontalAlignment(HAlign_Center);
		SubtitleSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 6.f));
	}

	return Frame;
}

void USurvivorCharacterSelectWidget::SetSelectedCharacter(FName CharacterId)
{
	PendingSelectedId = CharacterId;
	if (InfoBox)
	{
		SelectTile(CharacterIds.IndexOfByKey(CharacterId));
	}
}

FName USurvivorCharacterSelectWidget::GetSelectedCharacterId() const
{
	return CharacterIds.IsValidIndex(SelectedIndex) ? CharacterIds[SelectedIndex] : NAME_None;
}

const FSurvivorCharacterDefinition* USurvivorCharacterSelectWidget::GetSelectedDefinition() const
{
	const FName CharacterId = GetSelectedCharacterId();
	return CharacterId.IsNone() ? nullptr : USurvivorStatSettings::Get()->FindCharacter(CharacterId);
}

void USurvivorCharacterSelectWidget::SelectTile(int32 TileIndex)
{
	const int32 NewIndex = CharacterIds.IsValidIndex(TileIndex) ? TileIndex : INDEX_NONE;
	if (NewIndex == SelectedIndex)
	{
		return;
	}
	SelectedIndex = NewIndex;
	RefreshSelection();
}

void USurvivorCharacterSelectWidget::RefreshSelection()
{
	for (int32 Index = 0; Index < TileButtons.Num(); ++Index)
	{
		const bool bSelected = Index == SelectedIndex;
		if (TileFrames.IsValidIndex(Index) && TileFrames[Index])
		{
			TileFrames[Index]->SetBrushColor(bSelected ? SurvivorUI::Accent() : SurvivorCharacterSelectPrivate::TileFrameColor);
		}
		if (TileButtons[Index])
		{
			FButtonStyle Style = bSelected ? SurvivorUI::SelectedButtonStyle() : SurvivorUI::DefaultButtonStyle();
			Style.SetNormalPadding(FMargin(4.f)).SetPressedPadding(FMargin(4.f, 5.f, 4.f, 3.f));
			TileButtons[Index]->SetStyle(Style);
		}
		if (TileNames.IsValidIndex(Index) && TileNames[Index])
		{
			TileNames[Index]->SetColorAndOpacity(FSlateColor(bSelected ? SurvivorUI::Accent() : SurvivorUI::Text()));
		}
	}

	if (StartButton)
	{
		StartButton->SetIsEnabled(SelectedIndex != INDEX_NONE);
	}

	RefreshInfoPanel();
}

void USurvivorCharacterSelectWidget::AddInfo(UWidget* Content, const FMargin& SlotPadding)
{
	if (UVerticalBoxSlot* InfoSlot = InfoBox->AddChildToVerticalBox(Content))
	{
		InfoSlot->SetHorizontalAlignment(HAlign_Fill);
		InfoSlot->SetPadding(SlotPadding);
	}
}

void USurvivorCharacterSelectWidget::RefreshInfoPanel()
{
	if (!InfoBox)
	{
		return;
	}
	InfoBox->ClearChildren();

	const FSurvivorCharacterDefinition* Character = GetSelectedDefinition();
	if (!Character)
	{
		UTextBlock* Hint = MakeText(LOCTEXT("PickHint", "왼쪽에서 캐릭터를 고르세요."), BodyFontSize + 2, SurvivorUI::SubText());
		Hint->SetAutoWrapText(true);
		AddInfo(Hint, FMargin(0.f, 8.f));
		return;
	}

	// 이름 / 종족·무기 / 설명
	AddInfo(MakeText(Character->DisplayName.IsEmpty() ? FText::FromName(Character->Id) : Character->DisplayName, NameFontSize, SurvivorUI::Accent(), true),
		FMargin(0.f));
	if (!Character->Subtitle.IsEmpty())
	{
		AddInfo(MakeText(Character->Subtitle, BodyFontSize + 1, SurvivorUI::SubText()), FMargin(0.f, 2.f, 0.f, 0.f));
	}
	if (!Character->Description.IsEmpty())
	{
		UTextBlock* Description = MakeText(Character->Description, BodyFontSize, SurvivorUI::Text());
		Description->SetAutoWrapText(true);
		AddInfo(Description, FMargin(0.f, 12.f, 0.f, 0.f));
	}

	// 기본 능력치
	AddInfo(MakeSeparator(), FMargin(0.f, 16.f, 0.f, 12.f));
	AddInfo(MakeText(LOCTEXT("StatsHeader", "기본 능력치"), SectionFontSize, SurvivorUI::Accent(), true), FMargin(0.f, 0.f, 0.f, 6.f));

	const USurvivorStatSettings* StatSettings = USurvivorStatSettings::Get();
	const TArray<FName> BaseStats = SurvivorCharacterSelectPrivate::GetBaseStats();
	for (const FName& StatId : BaseStats)
	{
		AddStatRow(*Character, StatId);
	}
	// 그 밖에 이 캐릭터가 따로 정한 능력치 (기본값과 같으면 생략, 계열 무기 스탯 같은 정의 없는 값도 생략)
	for (const TPair<FName, float>& Stat : Character->Stats)
	{
		const FSurvivorStatDefinition* Definition = StatSettings->FindStat(Stat.Key);
		if (BaseStats.Contains(Stat.Key) || !Definition || FMath::IsNearlyEqual(Character->GetStartingStat(Stat.Key), Definition->DefaultValue))
		{
			continue;
		}
		AddStatRow(*Character, Stat.Key);
	}

	// 시작 무기
	if (Character->StartingWeapons.Num() > 0)
	{
		AddInfo(MakeSeparator(), FMargin(0.f, 16.f, 0.f, 12.f));
		AddInfo(MakeText(LOCTEXT("WeaponHeader", "시작 무기"), SectionFontSize, SurvivorUI::Accent(), true), FMargin(0.f, 0.f, 0.f, 8.f));
		for (const FName& WeaponId : Character->StartingWeapons)
		{
			AddWeaponRow(WeaponId);
		}
	}
}

void USurvivorCharacterSelectWidget::AddStatRow(const FSurvivorCharacterDefinition& Character, FName StatId)
{
	const USurvivorStatSettings* StatSettings = USurvivorStatSettings::Get();
	const FSurvivorStatDefinition* Definition = StatSettings->FindStat(StatId);
	if (!Definition)
	{
		return;
	}

	const float Value = Character.GetStartingStat(StatId);
	FLinearColor ValueColor = SurvivorUI::Text();
	if (Value > Definition->DefaultValue + KINDA_SMALL_NUMBER)
	{
		ValueColor = BetterColor;
	}
	else if (Value < Definition->DefaultValue - KINDA_SMALL_NUMBER)
	{
		ValueColor = WorseColor;
	}

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* NameText = MakeText(StatSettings->GetStatDisplayName(StatId), BodyFontSize, SurvivorUI::SubText());
	if (UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(NameText))
	{
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}
	UTextBlock* ValueText = MakeText(StatSettings->FormatStatValue(StatId, Value), BodyFontSize, ValueColor, true);
	if (UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(ValueText))
	{
		ValueSlot->SetHorizontalAlignment(HAlign_Right);
		ValueSlot->SetVerticalAlignment(VAlign_Center);
	}
	AddInfo(Row, FMargin(0.f, 2.f));
}

UWidget* USurvivorCharacterSelectWidget::MakeWeaponIcon(FName WeaponId, float Size)
{
	const FSurvivorWeaponDefinition* Weapon = FSurvivorSkillDatabase::Get().FindWeapon(WeaponId);
	const FLinearColor GradeColor = Weapon ? USurvivorWeaponSettings::Get()->GetGradeColor(Weapon->Grade) : SurvivorUI::SubText();

	USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconBox->SetWidthOverride(Size);
	IconBox->SetHeightOverride(Size);
	UBorder* IconFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	IconFrame->SetBrushColor(GradeColor);
	IconFrame->SetPadding(FMargin(2.f));
	IconBox->AddChild(IconFrame);

	UObject* IconObject = Weapon && Weapon->Icon.IsValid() ? Weapon->Icon.TryLoad() : nullptr;
	if (IconObject)
	{
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetBrushResourceObject(IconObject); // Texture2D 또는 PaperSprite
		IconFrame->SetContent(Icon);
	}
	else
	{
		UBorder* Placeholder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Placeholder->SetBrushColor(FLinearColor(0.06f, 0.06f, 0.09f, 1.f));
		IconFrame->SetContent(Placeholder);
	}
	return IconBox;
}

UWidget* USurvivorCharacterSelectWidget::MakeWeaponTypeBadge(FName WeaponId, float Size)
{
	const FSurvivorWeaponDefinition* Weapon = FSurvivorSkillDatabase::Get().FindWeapon(WeaponId);
	const FSurvivorWeaponTypeInfo* TypeInfo = Weapon ? USurvivorWeaponSettings::Get()->FindWeaponType(Weapon->WeaponType) : nullptr;
	UObject* IconObject = TypeInfo && TypeInfo->Icon.IsValid() ? TypeInfo->Icon.TryLoad() : nullptr;
	if (!IconObject)
	{
		return MakeWeaponIcon(WeaponId, Size); // 계열 아이콘이 없으면 스킬 아이콘
	}

	USizeBox* BadgeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BadgeBox->SetWidthOverride(Size);
	BadgeBox->SetHeightOverride(Size);

	// 초상화 위에서도 보이게 어두운 바탕
	UBorder* Backing = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Backing->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.6f));
	Backing->SetPadding(FMargin(Size * 0.12f));
	BadgeBox->AddChild(Backing);

	UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Icon->SetBrushResourceObject(IconObject);
	Icon->SetColorAndOpacity(SurvivorUI::Text());
	Backing->SetContent(Icon);
	return BadgeBox;
}

void USurvivorCharacterSelectWidget::AddWeaponRow(FName WeaponId)
{
	const FSurvivorWeaponDefinition* Weapon = FSurvivorSkillDatabase::Get().FindWeapon(WeaponId);
	const USurvivorWeaponSettings* WeaponSettings = USurvivorWeaponSettings::Get();
	const FLinearColor GradeColor = Weapon ? WeaponSettings->GetGradeColor(Weapon->Grade) : SurvivorUI::SubText();

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	if (UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(MakeWeaponIcon(WeaponId, WeaponIconSize)))
	{
		IconSlot->SetVerticalAlignment(VAlign_Center);
		IconSlot->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
	}

	// 이름 / 계열 · 등급
	UVerticalBox* TextColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	const FText WeaponName = Weapon ? Weapon->Name : FText::FromName(WeaponId);
	UTextBlock* NameText = MakeText(WeaponName, BodyFontSize + 3, GradeColor, true);
	NameText->SetAutoWrapText(true);
	TextColumn->AddChildToVerticalBox(NameText);
	if (Weapon)
	{
		const FText GradeName = WeaponSettings->GetGradeName(Weapon->Grade);
		const FText TypeName = WeaponSettings->GetWeaponTypeName(Weapon->WeaponType);
		const FText Info = GradeName.IsEmpty() ? TypeName : FText::Format(LOCTEXT("WeaponTypeGrade", "{0} · {1}"), TypeName, GradeName);
		if (UVerticalBoxSlot* InfoSlot = TextColumn->AddChildToVerticalBox(MakeText(Info, BodyFontSize - 1, SurvivorUI::SubText())))
		{
			InfoSlot->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
		}
	}
	if (UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(TextColumn))
	{
		TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TextSlot->SetVerticalAlignment(VAlign_Center);
	}

	AddInfo(Row, FMargin(0.f, 2.f));
}

void USurvivorCharacterSelectWidget::MoveSelection(int32 Delta, bool bVertical)
{
	const int32 NumTiles = CharacterIds.Num();
	if (NumTiles <= 0)
	{
		return;
	}

	if (SelectedIndex == INDEX_NONE)
	{
		SelectTile(0); // 처음 누르면 첫 타일부터
		return;
	}

	const int32 NumColumns = FMath::Max(1, Columns);
	if (bVertical)
	{
		// 위/아래 줄의 같은 칸 (없으면 그대로)
		const int32 Target = SelectedIndex + Delta * NumColumns;
		if (CharacterIds.IsValidIndex(Target))
		{
			SelectTile(Target);
		}
	}
	else
	{
		SelectTile((SelectedIndex + Delta + NumTiles) % NumTiles);
	}
}

FReply USurvivorCharacterSelectWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();

	if (Key == EKeys::Escape || Key == EKeys::BackSpace || Key == EKeys::Gamepad_FaceButton_Right)
	{
		if (!InKeyEvent.IsRepeat())
		{
			HandleBackClicked();
		}
		return FReply::Handled();
	}

	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_Special_Right)
	{
		if (!InKeyEvent.IsRepeat())
		{
			Confirm();
		}
		return FReply::Handled();
	}

	const int32 TileIndex = SurvivorCharacterSelectPrivate::GetTileIndexForKey(Key);
	if (TileIndex != INDEX_NONE)
	{
		SelectTile(TileIndex);
		return FReply::Handled();
	}

	if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left)
	{
		MoveSelection(-1, false);
		return FReply::Handled();
	}
	if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right)
	{
		MoveSelection(1, false);
		return FReply::Handled();
	}
	if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up)
	{
		MoveSelection(-1, true);
		return FReply::Handled();
	}
	if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down)
	{
		MoveSelection(1, true);
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void USurvivorCharacterSelectWidget::Confirm()
{
	const FName CharacterId = GetSelectedCharacterId();
	if (!CharacterId.IsNone())
	{
		OnCharacterConfirmed.Broadcast(CharacterId);
	}
}

void USurvivorCharacterSelectWidget::HandleStartClicked()
{
	Confirm();
}

void USurvivorCharacterSelectWidget::HandleBackClicked()
{
	OnBackRequested.Broadcast();
}

#undef LOCTEXT_NAMESPACE
