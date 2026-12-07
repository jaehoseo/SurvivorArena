// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "Weapons/SurvivorWeaponComponent.h"
#include "SurvivorLevelUpWidget.generated.h"

class UButton;
class UHorizontalBox;
class UTextBlock;
class UWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSurvivorRewardSelectedSignature, int32, ChoiceIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivorLevelUpOptionsSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivorLevelUpRerollSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSurvivorLevelUpBanishSignature, int32, ChoiceIndex);

/** 보상 창의 다시 뽑기 / 제외 상태 (ShowChoices) */
struct FSurvivorLevelUpActions
{
	/** 남은 다시 뽑기 횟수 (음수 = 버튼 숨김) */
	int32 RerollsLeft = INDEX_NONE;
	/** 남은 제외 횟수 (음수 = 제외 버튼 숨김) */
	int32 BanishesLeft = INDEX_NONE;
	/** 카드마다 제외할 수 있는지 (새 무기/패시브만) */
	TArray<bool> Banishable;
};

/**
 * 레벨업 보상 선택 창 (게임이 멈춘 상태로 표시).
 * 카드 하나 = 무기 또는 패시브 (아이콘, 이름, NEW / Lv 2 → 3, 계열, 효과).
 * 고르기: 클릭, 숫자 키 1~4, 또는 ←/→ (게임패드 방향키/스틱) 으로 카드를 옮기고 Enter/Space (게임패드 A).
 * Esc (게임패드 Start): 일시정지 메뉴(옵션 + 가진 무기/스탯)를 위에 연다 → OnOptionsRequested. 닫으면 다시 이 창으로.
 * 다시 뽑기: 카드 아래 버튼, R (게임패드 Y) → OnRerollRequested.
 * 제외 (새 무기/패시브 카드만): 그 카드 아래 버튼, Shift + 숫자 키, 또는 고르고 있는 카드에 X (게임패드 X) → OnBanishRequested.
 * 고른 결과는 델리게이트로만 알린다 (처리: ASurvivorPlayerController 가 카드를 바꿔 ShowChoices 를 다시 부른다).
 */
UCLASS()
class SURVIVORARENA_API USurvivorLevelUpWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorLevelUpWidget(const FObjectInitializer& ObjectInitializer);

	/**
	 * 카드를 다시 만든다 (최대 4장). 카드를 놓을 레이아웃이 없으면 false.
	 * bKeepHighlight: 다시 뽑기/제외 뒤 다시 그릴 때 (고르고 있던 카드 자리 유지, 입력 대기는 RefreshInputDelay)
	 */
	bool ShowChoices(const FText& InTitle, const FText& InSubtitle, const TArray<FSurvivorRewardDisplay>& Choices,
		const FSurvivorLevelUpActions& InActions = FSurvivorLevelUpActions(), bool bKeepHighlight = false);

	UPROPERTY(BlueprintAssignable, Category = "LevelUp")
	FSurvivorRewardSelectedSignature OnChoiceSelected;

	/** Esc / 게임패드 Start */
	UPROPERTY(BlueprintAssignable, Category = "LevelUp")
	FSurvivorLevelUpOptionsSignature OnOptionsRequested;

	/** 다시 뽑기 (남은 횟수가 있을 때만 알린다) */
	UPROPERTY(BlueprintAssignable, Category = "LevelUp")
	FSurvivorLevelUpRerollSignature OnRerollRequested;

	/** 카드 하나 제외 (제외할 수 있는 카드이고 남은 횟수가 있을 때만 알린다) */
	UPROPERTY(BlueprintAssignable, Category = "LevelUp")
	FSurvivorLevelUpBanishSignature OnBanishRequested;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	// --- 배치 ---
	/** 카드 크기 (높이는 최소값: 수치 줄이 많으면 늘어나고, 모든 카드가 가장 긴 카드에 맞춘다) */
	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Layout")
	FVector2D CardSize = FVector2D(300.f, 440.f);

	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Layout")
	float CardSpacing = 24.f;

	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Layout")
	float IconSize = 84.f;

	/** 창이 뜬 직후 이 시간(초) 동안은 입력을 받지 않는다 (공격 중 누르던 키/클릭으로 잘못 고르지 않게) */
	UPROPERTY(EditDefaultsOnly, Category = "LevelUp")
	float InputDelay = 0.4f;

	/** 다시 뽑기/제외로 카드가 바뀐 뒤 입력을 받지 않는 시간 (초, 연타로 바로 고르지 않게) */
	UPROPERTY(EditDefaultsOnly, Category = "LevelUp")
	float RefreshInputDelay = 0.2f;

	/** 카드 아래 제외 버튼 줄 높이 */
	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Layout")
	float BanishButtonHeight = 36.f;

	// --- 글자 ---
	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Style")
	int32 TitleFontSize = 40;

	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Style")
	int32 SubtitleFontSize = 18;

	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Style")
	int32 NameFontSize = 23;

	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Style")
	int32 LevelFontSize = 17;

	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Style")
	int32 CategoryFontSize = 14;

	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Style")
	int32 EffectFontSize = 16;

	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Style")
	int32 FlavorFontSize = 13;

	/** NEW 표시 색 */
	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Style")
	FLinearColor NewColor = FLinearColor(0.45f, 1.f, 0.55f, 1.f);

	/** 제외 버튼 색 (마우스를 올렸을 때) */
	UPROPERTY(EditDefaultsOnly, Category = "LevelUp|Style")
	FLinearColor BanishColor = FLinearColor(0.85f, 0.25f, 0.2f, 1.f);

private:
	UFUNCTION()
	void HandleCard0Clicked();

	UFUNCTION()
	void HandleCard1Clicked();

	UFUNCTION()
	void HandleCard2Clicked();

	UFUNCTION()
	void HandleCard3Clicked();

	UFUNCTION()
	void HandleRerollClicked();

	UFUNCTION()
	void HandleBanish0Clicked();

	UFUNCTION()
	void HandleBanish1Clicked();

	UFUNCTION()
	void HandleBanish2Clicked();

	UFUNCTION()
	void HandleBanish3Clicked();

	void Select(int32 ChoiceIndex);
	void RequestReroll();
	void RequestBanish(int32 ChoiceIndex);
	bool IsInputBlocked() const;
	/** 카드 아래 제외 버튼 (제외할 수 없는 카드면 빈 칸) */
	UWidget* BuildBanishSlot(int32 ChoiceIndex);
	void UpdateActionRow();
	void MoveHighlight(int32 Direction);
	void ApplyHighlight();
	void BuildDefaultLayout();
	UWidget* BuildCard(int32 ChoiceIndex, const FSurvivorRewardDisplay& Display);
	UTextBlock* MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold = false);

	UPROPERTY(Transient)
	UTextBlock* TitleText = nullptr;

	UPROPERTY(Transient)
	UTextBlock* SubtitleText = nullptr;

	UPROPERTY(Transient)
	UHorizontalBox* CardRow = nullptr;

	/** 카드 아래: [다시 뽑기] 버튼 + 키 안내 */
	UPROPERTY(Transient)
	UHorizontalBox* ActionRow = nullptr;

	UPROPERTY(Transient)
	UButton* RerollButton = nullptr;

	UPROPERTY(Transient)
	UTextBlock* RerollLabel = nullptr;

	UPROPERTY(Transient)
	UTextBlock* ActionHint = nullptr;

	/** 카드 버튼 (카드 순서) */
	UPROPERTY(Transient)
	TArray<UButton*> CardButtons;

	/** 카드별 기본 스타일 (강조 표시를 끄면 이걸로 되돌린다) */
	TArray<FButtonStyle> CardStyles;

	/** 키보드/게임패드로 고르고 있는 카드 (없으면 INDEX_NONE) */
	int32 HighlightIndex = INDEX_NONE;

	int32 NumChoices = 0;
	double ShownTime = 0.0;
	/** 이번에 보여준 카드의 입력 대기 시간 (InputDelay 또는 RefreshInputDelay) */
	float CurrentInputDelay = 0.f;

	FSurvivorLevelUpActions Actions;
};
