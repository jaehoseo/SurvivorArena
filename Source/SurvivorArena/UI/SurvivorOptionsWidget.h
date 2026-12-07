// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivorOptionsWidget.generated.h"

class UBackgroundBlur;
class UBorder;
class UButton;
class UHorizontalBox;
class UImage;
class UOverlay;
class USlider;
class UWidget;
class UTextBlock;
class UVerticalBox;
class USurvivorOptionsWidget;

/** 옵션 창을 어디서 띄웠는지 */
UENUM(BlueprintType)
enum class ESurvivorOptionsMode : uint8
{
	/** 타이틀 화면: 화면 전체를 덮는 별도 화면 */
	TitleScreen,
	/** 플레이 중: 블러 처리된 게임 화면 위의 팝업 + '시작 화면으로' 버튼 */
	InGamePopup,
};

/** 선택형 버튼 묶음 (품질 단계, 켜기/끄기) */
UENUM()
enum class ESurvivorOptionChoice : uint8
{
	GraphicsQuality,
	VfxQuality,
	DamageNumbers,
	DamageMeter,
	/** 아트 스타일 (타이틀 화면에서만) */
	ArtStyle,
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivorOptionsActionSignature);

/** 선택형 버튼 클릭을 (묶음, 값) 으로 옵션 위젯에 전달하는 내부용 객체 */
UCLASS()
class SURVIVORARENA_API USurvivorOptionChoiceProxy : public UObject
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<USurvivorOptionsWidget> Owner;
	ESurvivorOptionChoice Choice = ESurvivorOptionChoice::GraphicsQuality;
	int32 Value = 0;

	UFUNCTION()
	void HandleClicked();
};

/**
 * 옵션 창: (타이틀 화면에서만) 아트 스타일, 효과음/배경음 볼륨, 그래픽 품질, 이펙트 품질, 데미지 숫자 표시, 데미지 미터 표시, 뒤로가기
 * (+ 인게임 팝업에서는 '시작 화면으로' -> 확인 팝업).
 *
 * - 레이아웃은 코드로 구성한다 (타이틀 메뉴와 같은 방식).
 * - 값은 바뀌는 즉시 USurvivorGameUserSettings 에 적용된다. 저장은 창을 닫는 쪽(컨트롤러)에서 한다.
 * - Esc / 게임패드 Start, B: 확인 팝업이 떠 있으면 닫고, 아니면 뒤로가기.
 * - 버튼 동작(창 닫기, 맵 이동)은 직접 하지 않고 델리게이트로 알린다.
 *   (처리: ATitlePlayerController / ASurvivorPlayerController)
 * - 띄우기 전에 SetMode() 로 모드를 정한다.
 * - SetSideContent(): 인게임 팝업 양옆에 다른 위젯을 함께 보여준다 (일시정지 정보: 가진 무기/패시브, 스탯).
 *   블러 위, 확인 팝업 아래에 놓인다. 가운데 패널을 가리지 않도록 그 위젯의 바탕은 클릭을 통과시켜야 한다.
 */
UCLASS()
class SURVIVORARENA_API USurvivorOptionsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorOptionsWidget(const FObjectInitializer& ObjectInitializer);

	void SetMode(ESurvivorOptionsMode InMode);
	ESurvivorOptionsMode GetMode() const { return Mode; }

	/** 패널 양옆에 함께 보여줄 위젯 (화면 전체 크기로 놓인다). nullptr 이면 뗀다 */
	void SetSideContent(UWidget* Content);

	/** '뒤로가기' (또는 Esc) */
	UPROPERTY(BlueprintAssignable, Category = "Options")
	FSurvivorOptionsActionSignature OnBackRequested;

	/** 확인 팝업에서 '돌아가기'를 눌렀을 때 (인게임 팝업 전용) */
	UPROPERTY(BlueprintAssignable, Category = "Options")
	FSurvivorOptionsActionSignature OnReturnToTitleRequested;

	/** USurvivorOptionChoiceProxy 에서 호출 */
	void HandleChoice(ESurvivorOptionChoice Choice, int32 Value);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	// --- 텍스트 ---
	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText TitleLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText SfxLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText BgmLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText GraphicsLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText VfxLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText DamageNumbersLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText DamageMeterLabel;

	/** 아트 스타일 (사실적/로우폴리 이름은 USurvivorArtStyleSubsystem::GetStyleDisplayName) */
	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText ArtStyleLabel;

	/** 품질 단계 이름 (낮음/중간/높음/최고) */
	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	TArray<FText> QualityLevelLabels;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText OnLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText OffLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText BackLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText ReturnToTitleLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText ConfirmMessage;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText ConfirmYesLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Text")
	FText ConfirmNoLabel;

	// --- 배치 ---
	UPROPERTY(EditDefaultsOnly, Category = "Options|Layout")
	float PanelWidth = 760.f;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Layout")
	float LabelWidth = 230.f;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Layout")
	float RowHeight = 48.f;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Layout")
	float RowSpacing = 14.f;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Layout")
	FVector2D FooterButtonSize = FVector2D(230.f, 54.f);

	// --- 글자 크기 ---
	UPROPERTY(EditDefaultsOnly, Category = "Options|Style")
	int32 TitleFontSize = 38;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Style")
	int32 LabelFontSize = 22;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Style")
	int32 ChoiceFontSize = 19;

	UPROPERTY(EditDefaultsOnly, Category = "Options|Style")
	int32 ButtonFontSize = 22;

private:
	UFUNCTION()
	void HandleSfxChanged(float Value);

	UFUNCTION()
	void HandleBgmChanged(float Value);

	UFUNCTION()
	void HandleBackClicked();

	UFUNCTION()
	void HandleReturnToTitleClicked();

	UFUNCTION()
	void HandleConfirmYesClicked();

	UFUNCTION()
	void HandleConfirmNoClicked();

	void BuildDefaultLayout();
	void ApplyMode();
	void RefreshFromSettings();
	void RefreshChoiceButtons();
	void SetConfirmVisible(bool bVisible, bool bMoveFocus = true);
	bool IsConfirmVisible() const;

	// --- 레이아웃 도우미 ---
	UTextBlock* MakeText(const FText& InText, int32 FontSize, const FLinearColor& TextColor);
	UButton* MakeTextButton(const FText& LabelText, int32 FontSize, FName ButtonName = NAME_None);
	UHorizontalBox* AddRow(UVerticalBox* Parent, const FText& LabelText);
	USlider* AddVolumeRow(UVerticalBox* Parent, const FText& LabelText, UTextBlock*& OutValueText);
	void AddChoiceRow(UVerticalBox* Parent, const FText& LabelText, ESurvivorOptionChoice Choice, const TArray<FText>& ChoiceLabels, TArray<UButton*>& OutButtons);

	ESurvivorOptionsMode Mode = ESurvivorOptionsMode::TitleScreen;

	UPROPERTY(Transient)
	UBackgroundBlur* BackgroundBlur = nullptr;

	UPROPERTY(Transient)
	UImage* BackgroundImage = nullptr;

	UPROPERTY(Transient)
	USlider* SfxSlider = nullptr;

	UPROPERTY(Transient)
	USlider* BgmSlider = nullptr;

	UPROPERTY(Transient)
	UTextBlock* SfxValueText = nullptr;

	UPROPERTY(Transient)
	UTextBlock* BgmValueText = nullptr;

	UPROPERTY(Transient)
	TArray<UButton*> GraphicsButtons;

	UPROPERTY(Transient)
	TArray<UButton*> VfxButtons;

	/** [0] 켜기, [1] 끄기 */
	UPROPERTY(Transient)
	TArray<UButton*> DamageNumberButtons;

	/** [0] 켜기, [1] 끄기 */
	UPROPERTY(Transient)
	TArray<UButton*> DamageMeterButtons;

	/** ESurvivorArtStyle 순서 */
	UPROPERTY(Transient)
	TArray<UButton*> ArtStyleButtons;

	/** 아트 스타일 줄 (인게임 팝업에서는 접는다) */
	UPROPERTY(Transient)
	UWidget* ArtStyleRow = nullptr;

	UPROPERTY(Transient)
	TArray<USurvivorOptionChoiceProxy*> ChoiceProxies;

	UPROPERTY(Transient)
	UButton* BackButton = nullptr;

	UPROPERTY(Transient)
	UButton* ReturnToTitleButton = nullptr;

	UPROPERTY(Transient)
	UBorder* ConfirmLayer = nullptr;

	/** SetSideContent 의 위젯을 담는 칸 (패널 위, 확인 팝업 아래) */
	UPROPERTY(Transient)
	UOverlay* SideContentHolder = nullptr;

	UPROPERTY(Transient)
	UButton* ConfirmNoButton = nullptr;
};
