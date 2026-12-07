// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UObject/SoftObjectPath.h"
#include "Weapons/SurvivorWeaponComponent.h"
#include "SurvivorChestRewardWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;
class UWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivorChestRewardActionSignature);

/**
 * 보물 상자 보상 창 (게임이 멈춘 상태로 표시). 이미 받은 강화 목록을 보여준다.
 * 한 줄 = [아이콘] 이름 / Lv 2 → 3 (NEW) / 계열 / 바뀐 수치. 줄이 RevealInterval 마다 하나씩 튀어나오며 소리가 나고,
 * 다 나오면 [확인] 버튼이 나타난다.
 * 키: Enter/Space (게임패드 A) = 다 보여 주기 → 확인, Esc (게임패드 Start) = 일시정지 메뉴를 위에 연다 (OnOptionsRequested).
 * 확인은 OnConfirmed 로만 알린다 (처리: ASurvivorPlayerController).
 */
UCLASS()
class SURVIVORARENA_API USurvivorChestRewardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorChestRewardWidget(const FObjectInitializer& ObjectInitializer);

	/** 목록을 다시 만들고 처음부터 하나씩 보여 준다. 레이아웃이 없으면 false */
	bool ShowRewards(const FText& InTitle, const FText& InSubtitle, const TArray<FSurvivorRewardDisplay>& Rewards);

	UPROPERTY(BlueprintAssignable, Category = "Chest")
	FSurvivorChestRewardActionSignature OnConfirmed;

	UPROPERTY(BlueprintAssignable, Category = "Chest")
	FSurvivorChestRewardActionSignature OnOptionsRequested;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UPROPERTY(EditDefaultsOnly, Category = "Chest|Text")
	FText ConfirmLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Chest|Text")
	FText HintLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Chest|Layout")
	float PanelWidth = 820.f;

	UPROPERTY(EditDefaultsOnly, Category = "Chest|Layout")
	float IconSize = 64.f;

	/** 줄이 하나씩 나오는 간격 (실제 시간, 게임이 멈춰 있어도 흐른다) */
	UPROPERTY(EditDefaultsOnly, Category = "Chest", meta = (ClampMin = "0.0", Units = "s"))
	float RevealInterval = 0.28f;

	/** 첫 줄이 나오기 전 */
	UPROPERTY(EditDefaultsOnly, Category = "Chest", meta = (ClampMin = "0.0", Units = "s"))
	float FirstRevealDelay = 0.35f;

	/** 한 줄이 튀어나오는 시간 (크게 → 제 크기, 투명 → 보임) */
	UPROPERTY(EditDefaultsOnly, Category = "Chest", meta = (ClampMin = "0.01", Units = "s"))
	float RevealPopTime = 0.22f;

	/** 창이 뜬 직후 이 시간 동안은 확인을 받지 않는다 (상자에 닿을 때 누르던 키로 바로 닫히지 않게) */
	UPROPERTY(EditDefaultsOnly, Category = "Chest", meta = (ClampMin = "0.0", Units = "s"))
	float InputDelay = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Chest|Style")
	FLinearColor TitleColor = FLinearColor(1.f, 0.8f, 0.3f, 1.f);

	/** NEW 표시 색 */
	UPROPERTY(EditDefaultsOnly, Category = "Chest|Style")
	FLinearColor NewColor = FLinearColor(0.45f, 1.f, 0.55f, 1.f);

	/** 한 줄에 보여 줄 바뀐 수치 줄 수 (최대) */
	UPROPERTY(EditDefaultsOnly, Category = "Chest|Style", meta = (ClampMin = "0"))
	int32 MaxEffectLines = 2;

private:
	UFUNCTION()
	void HandleConfirmClicked();

	void BuildDefaultLayout();
	UWidget* BuildRow(const FSurvivorRewardDisplay& Display);
	UTextBlock* MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold = false);

	/** 남은 줄을 모두 바로 보여 준다 */
	void RevealAll();
	void FinishReveal();
	bool CanAcceptInput() const;
	void PlayUISound(const FSoftObjectPath& SoundPath) const;

	UPROPERTY(Transient)
	UTextBlock* TitleText = nullptr;

	UPROPERTY(Transient)
	UTextBlock* SubtitleText = nullptr;

	UPROPERTY(Transient)
	UVerticalBox* RowList = nullptr;

	UPROPERTY(Transient)
	UButton* ConfirmButton = nullptr;

	UPROPERTY(Transient)
	UTextBlock* HintText = nullptr;

	/** 줄 (보여 줄 순서) */
	UPROPERTY(Transient)
	TArray<UWidget*> Rows;

	/** 지금까지 나오기 시작한 줄 수 */
	int32 NumRevealed = 0;
	/** 줄마다 나오기 시작한 뒤 흐른 시간 (튀어나오는 연출) */
	TArray<float> RowAges;
	/** 다음 줄까지 남은 시간 */
	float RevealTimer = 0.f;
	bool bRevealFinished = false;
	bool bConfirmed = false;
	double ShownTime = 0.0;
};
