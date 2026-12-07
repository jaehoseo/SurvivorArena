// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorOptionsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Slider.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "InputCoreTypes.h"
#include "Art/SurvivorArtStyle.h"
#include "Options/SurvivorGameUserSettings.h"
#include "Options/SurvivorOptionSettings.h"
#include "UI/SurvivorUIStyle.h"

#define LOCTEXT_NAMESPACE "SurvivorOptions"

namespace SurvivorOptionsWidgetPrivate
{
	void FillOverlaySlot(UOverlaySlot* OverlaySlot)
	{
		if (OverlaySlot)
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Fill);
			OverlaySlot->SetVerticalAlignment(VAlign_Fill);
		}
	}

	void SetPercentText(UTextBlock* TextBlock, float Volume)
	{
		if (TextBlock)
		{
			TextBlock->SetText(FText::AsNumber(FMath::RoundToInt(Volume * 100.f)));
		}
	}

	void HighlightChoice(const TArray<UButton*>& Buttons, int32 SelectedIndex)
	{
		for (int32 Index = 0; Index < Buttons.Num(); ++Index)
		{
			if (Buttons[Index])
			{
				Buttons[Index]->SetStyle(Index == SelectedIndex ? SurvivorUI::SelectedButtonStyle() : SurvivorUI::DefaultButtonStyle());
			}
		}
	}

	bool IsBackKey(const FKey& Key)
	{
		return Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right || Key == EKeys::Gamepad_FaceButton_Right;
	}
}

// ---------------------------------------------------------------------------------------------------------------------

void USurvivorOptionChoiceProxy::HandleClicked()
{
	if (USurvivorOptionsWidget* OptionsWidget = Owner.Get())
	{
		OptionsWidget->HandleChoice(Choice, Value);
	}
}

// ---------------------------------------------------------------------------------------------------------------------

USurvivorOptionsWidget::USurvivorOptionsWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Esc를 직접 처리하기 위해 키보드 포커스를 받는다
	bIsFocusable = true;
	// 화면 전체를 덮는 창: 뒤쪽으로 마우스 입력이 새지 않게 한다
	SetVisibility(ESlateVisibility::Visible);

	TitleLabel = LOCTEXT("Title", "옵션");
	SfxLabel = LOCTEXT("Sfx", "효과음");
	BgmLabel = LOCTEXT("Bgm", "배경음");
	GraphicsLabel = LOCTEXT("Graphics", "그래픽 품질");
	VfxLabel = LOCTEXT("Vfx", "이펙트 품질");
	DamageNumbersLabel = LOCTEXT("DamageNumbers", "데미지 숫자 표시");
	DamageMeterLabel = LOCTEXT("DamageMeter", "데미지 미터 표시");
	ArtStyleLabel = LOCTEXT("ArtStyle", "아트 스타일");
	QualityLevelLabels = {
		LOCTEXT("QualityLow", "낮음"),
		LOCTEXT("QualityMedium", "중간"),
		LOCTEXT("QualityHigh", "높음"),
		LOCTEXT("QualityEpic", "최고"),
	};
	OnLabel = LOCTEXT("On", "켜기");
	OffLabel = LOCTEXT("Off", "끄기");
	BackLabel = LOCTEXT("Back", "뒤로가기");
	ReturnToTitleLabel = LOCTEXT("ReturnToTitle", "시작 화면으로");
	ConfirmMessage = LOCTEXT("ConfirmMessage", "시작 화면으로 돌아가시겠습니까?\n진행 중인 게임은 저장되지 않습니다.");
	ConfirmYesLabel = LOCTEXT("ConfirmYes", "돌아가기");
	ConfirmNoLabel = LOCTEXT("ConfirmNo", "취소");
}

void USurvivorOptionsWidget::SetMode(ESurvivorOptionsMode InMode)
{
	Mode = InMode;
	ApplyMode();
}

TSharedRef<SWidget> USurvivorOptionsWidget::RebuildWidget()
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

void USurvivorOptionsWidget::NativeConstruct()
{
	Super::NativeConstruct();

	ApplyMode();
	SetConfirmVisible(false, /*bMoveFocus*/ false);
	RefreshFromSettings();
}

FReply USurvivorOptionsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (SurvivorOptionsWidgetPrivate::IsBackKey(InKeyEvent.GetKey()))
	{
		// 창을 연 Esc를 누르고 있을 때 바로 닫히지 않도록 반복 입력은 무시
		if (!InKeyEvent.IsRepeat())
		{
			if (IsConfirmVisible())
			{
				SetConfirmVisible(false);
			}
			else
			{
				HandleBackClicked();
			}
		}
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void USurvivorOptionsWidget::HandleChoice(ESurvivorOptionChoice Choice, int32 Value)
{
	USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get();
	if (!Settings)
	{
		return;
	}

	switch (Choice)
	{
	case ESurvivorOptionChoice::GraphicsQuality:
		Settings->SetGraphicsQuality(Value);
		break;
	case ESurvivorOptionChoice::VfxQuality:
		Settings->SetVfxQuality(Value);
		break;
	case ESurvivorOptionChoice::DamageNumbers:
		Settings->SetShowDamageNumbers(Value == 0);
		break;
	case ESurvivorOptionChoice::DamageMeter:
		Settings->SetShowDamageMeter(Value == 0);
		break;
	case ESurvivorOptionChoice::ArtStyle:
	{
		// 타이틀 화면에서만: 바로 적용한다 (모델/FX/맵 등은 다음에 만들어지는 것부터 바뀐다)
		const ESurvivorArtStyle NewStyle = static_cast<ESurvivorArtStyle>(FMath::Clamp(Value, 0, static_cast<int32>(ESurvivorArtStyle::LowPoly)));
		if (Mode == ESurvivorOptionsMode::TitleScreen && Settings->GetArtStyle() != NewStyle)
		{
			Settings->SetArtStyle(NewStyle);
			USurvivorArtStyleSubsystem::ApplyStyle(NewStyle);
		}
		break;
	}
	default:
		break;
	}

	RefreshChoiceButtons();
}

void USurvivorOptionsWidget::HandleSfxChanged(float Value)
{
	if (USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get())
	{
		Settings->SetSfxVolume(Value);
	}
	SurvivorOptionsWidgetPrivate::SetPercentText(SfxValueText, Value);
}

void USurvivorOptionsWidget::HandleBgmChanged(float Value)
{
	if (USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get())
	{
		Settings->SetBgmVolume(Value);
	}
	SurvivorOptionsWidgetPrivate::SetPercentText(BgmValueText, Value);
}

void USurvivorOptionsWidget::HandleBackClicked()
{
	OnBackRequested.Broadcast();
}

void USurvivorOptionsWidget::HandleReturnToTitleClicked()
{
	SetConfirmVisible(true);
}

void USurvivorOptionsWidget::HandleConfirmYesClicked()
{
	SetConfirmVisible(false, /*bMoveFocus*/ false);
	OnReturnToTitleRequested.Broadcast();
}

void USurvivorOptionsWidget::HandleConfirmNoClicked()
{
	SetConfirmVisible(false);
}

void USurvivorOptionsWidget::SetSideContent(UWidget* Content)
{
	using namespace SurvivorOptionsWidgetPrivate;

	TakeWidget(); // 레이아웃부터
	if (!SideContentHolder)
	{
		return;
	}

	if (Content && Content->GetParent() == SideContentHolder)
	{
		return;
	}
	SideContentHolder->ClearChildren();
	if (Content)
	{
		Content->RemoveFromParent();
		FillOverlaySlot(SideContentHolder->AddChildToOverlay(Content));
	}
}

void USurvivorOptionsWidget::ApplyMode()
{
	const bool bPopup = Mode == ESurvivorOptionsMode::InGamePopup;

	if (BackgroundBlur)
	{
		BackgroundBlur->SetBlurStrength(USurvivorOptionSettings::Get()->PopupBlurStrength);
		BackgroundBlur->SetVisibility(bPopup ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (BackgroundImage)
	{
		BackgroundImage->SetVisibility(bPopup ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (ArtStyleRow)
	{
		// 아트 스타일은 타이틀 화면에서만 바꾼다
		ArtStyleRow->SetVisibility(bPopup ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (ReturnToTitleButton)
	{
		// 버튼을 감싼 SizeBox까지 접어서 자리를 남기지 않는다
		UWidget* ButtonBox = ReturnToTitleButton->GetParent() ? static_cast<UWidget*>(ReturnToTitleButton->GetParent()) : ReturnToTitleButton;
		ButtonBox->SetVisibility(bPopup ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void USurvivorOptionsWidget::RefreshFromSettings()
{
	const USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get();
	const float SfxVolume = Settings ? Settings->GetSfxVolume() : 1.f;
	const float BgmVolume = Settings ? Settings->GetBgmVolume() : 1.f;

	if (SfxSlider)
	{
		SfxSlider->SetValue(SfxVolume);
	}
	if (BgmSlider)
	{
		BgmSlider->SetValue(BgmVolume);
	}
	SurvivorOptionsWidgetPrivate::SetPercentText(SfxValueText, SfxVolume);
	SurvivorOptionsWidgetPrivate::SetPercentText(BgmValueText, BgmVolume);

	RefreshChoiceButtons();
}

void USurvivorOptionsWidget::RefreshChoiceButtons()
{
	const USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get();

	SurvivorOptionsWidgetPrivate::HighlightChoice(GraphicsButtons, Settings ? Settings->GetGraphicsQuality() : INDEX_NONE);
	SurvivorOptionsWidgetPrivate::HighlightChoice(VfxButtons, Settings ? Settings->GetVfxQuality() : INDEX_NONE);
	SurvivorOptionsWidgetPrivate::HighlightChoice(DamageNumberButtons, (Settings ? Settings->GetShowDamageNumbers() : true) ? 0 : 1);
	SurvivorOptionsWidgetPrivate::HighlightChoice(DamageMeterButtons, (Settings ? Settings->GetShowDamageMeter() : true) ? 0 : 1);
	SurvivorOptionsWidgetPrivate::HighlightChoice(ArtStyleButtons, Settings ? static_cast<int32>(Settings->GetArtStyle()) : 0);
}

void USurvivorOptionsWidget::SetConfirmVisible(bool bVisible, bool bMoveFocus)
{
	if (!ConfirmLayer)
	{
		return;
	}

	ConfirmLayer->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	if (bMoveFocus)
	{
		if (bVisible && ConfirmNoButton)
		{
			ConfirmNoButton->SetKeyboardFocus();
		}
		else
		{
			// 옵션 창으로 포커스를 돌려서 Esc가 계속 동작하게 한다
			SetKeyboardFocus();
		}
	}
}

bool USurvivorOptionsWidget::IsConfirmVisible() const
{
	return ConfirmLayer && ConfirmLayer->GetVisibility() == ESlateVisibility::Visible;
}

// ---------------------------------------------------------------------------------------------------------------------
// 레이아웃
//
// RootOverlay
//  ├ BackgroundBlur   (인게임: 뒤의 게임 화면 블러)
//  ├ BackgroundImage  (타이틀: 화면 전체 배경)
//  ├ Panel            (가운데: 제목 / 항목 5개 / [시작 화면으로] ... [뒤로가기])
//  └ ConfirmLayer     (어두운 막 + 확인 팝업, 평소에는 접혀 있음)
// ---------------------------------------------------------------------------------------------------------------------

void USurvivorOptionsWidget::BuildDefaultLayout()
{
	using namespace SurvivorOptionsWidgetPrivate;

	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("RootOverlay"));
	WidgetTree->RootWidget = RootOverlay;

	BackgroundBlur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass(), TEXT("BackgroundBlur"));
	BackgroundBlur->SetBlurStrength(USurvivorOptionSettings::Get()->PopupBlurStrength);
	FillOverlaySlot(RootOverlay->AddChildToOverlay(BackgroundBlur));

	BackgroundImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("BackgroundImage"));
	BackgroundImage->SetColorAndOpacity(SurvivorUI::ScreenBackground());
	FillOverlaySlot(RootOverlay->AddChildToOverlay(BackgroundImage));

	// --- 패널 ---
	USizeBox* PanelSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSizeBox"));
	PanelSizeBox->SetWidthOverride(PanelWidth);
	if (UOverlaySlot* PanelSlot = RootOverlay->AddChildToOverlay(PanelSizeBox))
	{
		PanelSlot->SetHorizontalAlignment(HAlign_Center);
		PanelSlot->SetVerticalAlignment(VAlign_Center);
	}

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(SurvivorUI::PanelBackground());
	Panel->SetPadding(FMargin(44.f, 36.f));
	PanelSizeBox->AddChild(Panel);

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Content"));
	Panel->AddChild(Content);

	UTextBlock* Title = MakeText(TitleLabel, TitleFontSize, SurvivorUI::Accent());
	Title->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* TitleSlot = Content->AddChildToVerticalBox(Title))
	{
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 28.f));
	}

	// 아트 스타일 (타이틀 화면에서만 보인다: ApplyMode)
	AddChoiceRow(Content, ArtStyleLabel, ESurvivorOptionChoice::ArtStyle,
		{ USurvivorArtStyleSubsystem::GetStyleDisplayName(ESurvivorArtStyle::Realistic), USurvivorArtStyleSubsystem::GetStyleDisplayName(ESurvivorArtStyle::LowPoly) },
		ArtStyleButtons);
	ArtStyleRow = ArtStyleButtons.Num() > 0 ? ArtStyleButtons[0]->GetParent() : nullptr;

	SfxSlider = AddVolumeRow(Content, SfxLabel, SfxValueText);
	SfxSlider->OnValueChanged.AddDynamic(this, &USurvivorOptionsWidget::HandleSfxChanged);

	BgmSlider = AddVolumeRow(Content, BgmLabel, BgmValueText);
	BgmSlider->OnValueChanged.AddDynamic(this, &USurvivorOptionsWidget::HandleBgmChanged);

	AddChoiceRow(Content, GraphicsLabel, ESurvivorOptionChoice::GraphicsQuality, QualityLevelLabels, GraphicsButtons);
	AddChoiceRow(Content, VfxLabel, ESurvivorOptionChoice::VfxQuality, QualityLevelLabels, VfxButtons);
	AddChoiceRow(Content, DamageNumbersLabel, ESurvivorOptionChoice::DamageNumbers, { OnLabel, OffLabel }, DamageNumberButtons);
	AddChoiceRow(Content, DamageMeterLabel, ESurvivorOptionChoice::DamageMeter, { OnLabel, OffLabel }, DamageMeterButtons);

	// --- 아래 버튼: [시작 화면으로] (인게임만) ... [뒤로가기] ---
	UHorizontalBox* Footer = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Footer"));
	if (UVerticalBoxSlot* FooterSlot = Content->AddChildToVerticalBox(Footer))
	{
		FooterSlot->SetPadding(FMargin(0.f, 30.f - RowSpacing, 0.f, 0.f));
	}

	auto AddFooterButton = [this, Footer](const FText& LabelText, FName ButtonName) -> UButton*
	{
		USizeBox* ButtonSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ButtonSizeBox->SetWidthOverride(FooterButtonSize.X);
		ButtonSizeBox->SetHeightOverride(FooterButtonSize.Y);

		UButton* Button = MakeTextButton(LabelText, ButtonFontSize, ButtonName);
		ButtonSizeBox->AddChild(Button);

		if (UHorizontalBoxSlot* ButtonSlot = Footer->AddChildToHorizontalBox(ButtonSizeBox))
		{
			ButtonSlot->SetVerticalAlignment(VAlign_Center);
		}
		return Button;
	};

	ReturnToTitleButton = AddFooterButton(ReturnToTitleLabel, TEXT("ReturnToTitleButton"));
	ReturnToTitleButton->OnClicked.AddDynamic(this, &USurvivorOptionsWidget::HandleReturnToTitleClicked);

	USpacer* FooterSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	if (UHorizontalBoxSlot* SpacerSlot = Footer->AddChildToHorizontalBox(FooterSpacer))
	{
		SpacerSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	BackButton = AddFooterButton(BackLabel, TEXT("BackButton"));
	BackButton->OnClicked.AddDynamic(this, &USurvivorOptionsWidget::HandleBackClicked);

	// --- 양옆 정보 (인게임 일시정지: 가진 무기/스탯). 바탕은 클릭을 통과시킨다 ---
	SideContentHolder = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("SideContentHolder"));
	SideContentHolder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	FillOverlaySlot(RootOverlay->AddChildToOverlay(SideContentHolder));

	// --- 확인 팝업 ---
	ConfirmLayer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ConfirmLayer"));
	ConfirmLayer->SetBrushColor(SurvivorUI::ModalDim());
	ConfirmLayer->SetPadding(FMargin(0.f));
	ConfirmLayer->SetHorizontalAlignment(HAlign_Center);
	ConfirmLayer->SetVerticalAlignment(VAlign_Center);
	FillOverlaySlot(RootOverlay->AddChildToOverlay(ConfirmLayer));

	USizeBox* DialogSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ConfirmDialogSizeBox"));
	DialogSizeBox->SetWidthOverride(560.f);
	ConfirmLayer->AddChild(DialogSizeBox);

	UBorder* Dialog = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ConfirmDialog"));
	Dialog->SetBrushColor(SurvivorUI::PanelBackground());
	Dialog->SetPadding(FMargin(40.f, 34.f));
	DialogSizeBox->AddChild(Dialog);

	UVerticalBox* DialogContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Dialog->AddChild(DialogContent);

	UTextBlock* Message = MakeText(ConfirmMessage, LabelFontSize, SurvivorUI::Text());
	Message->SetJustification(ETextJustify::Center);
	Message->SetAutoWrapText(true);
	if (UVerticalBoxSlot* MessageSlot = DialogContent->AddChildToVerticalBox(Message))
	{
		MessageSlot->SetHorizontalAlignment(HAlign_Fill);
		MessageSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 30.f));
	}

	UHorizontalBox* DialogButtons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* DialogButtonsSlot = DialogContent->AddChildToVerticalBox(DialogButtons))
	{
		DialogButtonsSlot->SetHorizontalAlignment(HAlign_Center);
	}

	auto AddDialogButton = [this, DialogButtons](const FText& LabelText, FName ButtonName, bool bLeftGap) -> UButton*
	{
		USizeBox* ButtonSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ButtonSizeBox->SetWidthOverride(200.f);
		ButtonSizeBox->SetHeightOverride(FooterButtonSize.Y);

		UButton* Button = MakeTextButton(LabelText, ButtonFontSize, ButtonName);
		ButtonSizeBox->AddChild(Button);

		if (UHorizontalBoxSlot* ButtonSlot = DialogButtons->AddChildToHorizontalBox(ButtonSizeBox))
		{
			ButtonSlot->SetPadding(FMargin(bLeftGap ? 20.f : 0.f, 0.f, 0.f, 0.f));
		}
		return Button;
	};

	UButton* ConfirmYesButton = AddDialogButton(ConfirmYesLabel, TEXT("ConfirmYesButton"), false);
	ConfirmYesButton->OnClicked.AddDynamic(this, &USurvivorOptionsWidget::HandleConfirmYesClicked);

	ConfirmNoButton = AddDialogButton(ConfirmNoLabel, TEXT("ConfirmNoButton"), true);
	ConfirmNoButton->OnClicked.AddDynamic(this, &USurvivorOptionsWidget::HandleConfirmNoClicked);

	ConfirmLayer->SetVisibility(ESlateVisibility::Collapsed);
	ApplyMode();
}

UTextBlock* USurvivorOptionsWidget::MakeText(const FText& InText, int32 FontSize, const FLinearColor& TextColor)
{
	UTextBlock* TextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	TextBlock->SetText(InText);
	SurvivorUI::SetFontSize(TextBlock, FontSize);
	TextBlock->SetColorAndOpacity(FSlateColor(TextColor));
	return TextBlock;
}

UButton* USurvivorOptionsWidget::MakeTextButton(const FText& LabelText, int32 FontSize, FName ButtonName)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
	Button->SetStyle(SurvivorUI::DefaultButtonStyle());

	UTextBlock* Label = MakeText(LabelText, FontSize, SurvivorUI::Text());
	Label->SetJustification(ETextJustify::Center);
	Button->AddChild(Label); // UButtonSlot 기본 정렬이 가운데

	return Button;
}

UHorizontalBox* USurvivorOptionsWidget::AddRow(UVerticalBox* Parent, const FText& LabelText)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(Row))
	{
		RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, RowSpacing));
	}

	// 항목 이름 (고정 폭, 행 높이도 여기서 정한다)
	USizeBox* LabelSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LabelSizeBox->SetWidthOverride(LabelWidth);
	LabelSizeBox->SetHeightOverride(RowHeight);

	UTextBlock* Label = MakeText(LabelText, LabelFontSize, SurvivorUI::Text());
	if (USizeBoxSlot* LabelSlot = Cast<USizeBoxSlot>(LabelSizeBox->AddChild(Label)))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Left);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	Row->AddChildToHorizontalBox(LabelSizeBox);

	return Row;
}

USlider* USurvivorOptionsWidget::AddVolumeRow(UVerticalBox* Parent, const FText& LabelText, UTextBlock*& OutValueText)
{
	UHorizontalBox* Row = AddRow(Parent, LabelText);

	USlider* VolumeSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
	VolumeSlider->SetMinValue(0.f);
	VolumeSlider->SetMaxValue(1.f);
	VolumeSlider->SetStepSize(0.01f);
	VolumeSlider->SetSliderBarColor(FLinearColor(0.25f, 0.24f, 0.22f, 1.f));
	VolumeSlider->SetSliderHandleColor(SurvivorUI::Accent());
	if (UHorizontalBoxSlot* SliderSlot = Row->AddChildToHorizontalBox(VolumeSlider))
	{
		SliderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SliderSlot->SetVerticalAlignment(VAlign_Center);
		SliderSlot->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
	}

	// 0~100 숫자
	USizeBox* ValueSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ValueSizeBox->SetWidthOverride(56.f);
	OutValueText = MakeText(FText::AsNumber(100), LabelFontSize, SurvivorUI::Accent());
	OutValueText->SetJustification(ETextJustify::Right);
	ValueSizeBox->AddChild(OutValueText);
	if (UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(ValueSizeBox))
	{
		ValueSlot->SetVerticalAlignment(VAlign_Center);
	}

	return VolumeSlider;
}

void USurvivorOptionsWidget::AddChoiceRow(UVerticalBox* Parent, const FText& LabelText, ESurvivorOptionChoice Choice,
	const TArray<FText>& ChoiceLabels, TArray<UButton*>& OutButtons)
{
	UHorizontalBox* Row = AddRow(Parent, LabelText);
	OutButtons.Reset();

	for (int32 Index = 0; Index < ChoiceLabels.Num(); ++Index)
	{
		UButton* Button = MakeTextButton(ChoiceLabels[Index], ChoiceFontSize);

		// UButton::OnClicked 에는 인자가 없으므로 (묶음, 값)을 들고 있는 프록시로 받는다
		USurvivorOptionChoiceProxy* Proxy = NewObject<USurvivorOptionChoiceProxy>(this);
		Proxy->Owner = this;
		Proxy->Choice = Choice;
		Proxy->Value = Index;
		ChoiceProxies.Add(Proxy);
		Button->OnClicked.AddDynamic(Proxy, &USurvivorOptionChoiceProxy::HandleClicked);

		if (UHorizontalBoxSlot* ButtonSlot = Row->AddChildToHorizontalBox(Button))
		{
			ButtonSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			ButtonSlot->SetPadding(FMargin(Index == 0 ? 0.f : 6.f, 0.f, 0.f, 0.f));
		}
		OutButtons.Add(Button);
	}
}

#undef LOCTEXT_NAMESPACE
