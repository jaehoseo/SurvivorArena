// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Weapons/SurvivorWeaponComponent.h"
#include "SurvivorPauseInfoWidget.generated.h"

class UBorder;
class UButton;
class UImage;
class UTextBlock;
class UVerticalBox;
class USurvivorHealthComponent;
class USurvivorPauseInfoWidget;
class USurvivorStatComponent;

/** 아이콘 칸 클릭을 (종류, 칸 번호) 로 정보 위젯에 전달하는 내부용 객체 */
UCLASS()
class SURVIVORARENA_API USurvivorPauseSlotProxy : public UObject
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<USurvivorPauseInfoWidget> Owner;
	ESurvivorRewardType ItemType = ESurvivorRewardType::Weapon;
	int32 SlotIndex = 0;

	UFUNCTION()
	void HandleClicked();
};

/**
 * 일시정지(인게임 옵션 팝업) 때 화면 양옆에 보여주는 정보.
 * - 왼쪽 위: 가진 무기 / 패시브 아이콘 (계열 색 칸 + 레벨). 아이콘을 누르면 그 아래에 자세한 수치
 *   (무기: 피해/치명타/초당 피해/쿨타임/대상 수/범위/사거리/넉백..., 패시브: 스탯 보너스와 지금 스탯 값)
 * - 오른쪽: 플레이어의 모든 스탯 (체력은 지금 / 최대)
 * 옵션 위젯의 SetSideContent 로 블러 위에 놓인다. 바탕은 클릭을 통과시키고, 아이콘 버튼은 키보드 포커스를 가져가지 않는다
 * (Esc 는 계속 옵션 팝업이 받는다). 띄울 때마다 Refresh() 로 다시 채운다 (게임이 멈춰 있으므로 그동안 값은 그대로).
 */
UCLASS()
class SURVIVORARENA_API USurvivorPauseInfoWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorPauseInfoWidget(const FObjectInitializer& ObjectInitializer);

	/** 보여줄 대상으로 다시 채운다. 고르고 있던 아이콘이 아직 있으면 그 상세를 계속 보여준다 */
	void Refresh(USurvivorWeaponComponent* InWeapons, USurvivorStatComponent* InStats, USurvivorHealthComponent* InHealth);

	/** USurvivorPauseSlotProxy 에서 호출 */
	void HandleSlotClicked(ESurvivorRewardType ItemType, int32 SlotIndex);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	// --- 글자 ---
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Text")
	FText WeaponsTitle;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Text")
	FText PassivesTitle;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Text")
	FText StatsTitle;

	/** 계열별 무기 능력치 (패시브의 무기 스탯은 같은 계열 무기에만 붙는다) */
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Text")
	FText WeaponDamageStatsTitle;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Text")
	FText DetailHint;

	// --- 배치 ---
	/** 화면 가장자리에서 떨어진 거리 */
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Layout")
	FVector2D ScreenMargin = FVector2D(24.f, 24.f);

	/** 왼쪽 (무기/패시브) 패널 너비. 가운데 옵션 패널(760)과 16:10 화면에서도 겹치지 않게 */
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Layout")
	float LeftPanelWidth = 450.f;

	/** 오른쪽 (스탯) 패널 너비 */
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Layout")
	float RightPanelWidth = 420.f;

	/** 패널 최대 높이 (넘으면 스크롤) */
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Layout")
	float MaxPanelHeight = 1030.f;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Layout")
	float SlotSize = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Layout")
	float SlotSpacing = 6.f;

	/** 한 줄에 놓는 아이콘 수 */
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Layout", meta = (ClampMin = "1"))
	int32 SlotsPerRow = 6;

	/** 상세 수치에서 이름 칸 너비 */
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Layout")
	float DetailLabelWidth = 110.f;

	// --- 스타일 ---
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Style")
	int32 TitleFontSize = 20;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Style")
	int32 SlotLevelFontSize = 13;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Style")
	int32 DetailNameFontSize = 22;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Style")
	int32 DetailFontSize = 16;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Style")
	int32 FlavorFontSize = 13;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Style")
	int32 StatFontSize = 17;

	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Style")
	FLinearColor EmptySlotColor = FLinearColor(0.f, 0.f, 0.f, 0.35f);

	/** 고른 아이콘 테두리 */
	UPROPERTY(EditDefaultsOnly, Category = "PauseInfo|Style")
	FLinearColor SelectedSlotColor = FLinearColor(1.f, 0.78f, 0.38f, 1.f);

private:
	void BuildDefaultLayout();
	/** 아이콘 칸 NumSlots 개를 SlotsPerRow 개씩 줄로 만든다 */
	void BuildSlots(UVerticalBox* Grid, ESurvivorRewardType ItemType, int32 NumSlots);
	void FillSlots();
	void RefreshSelectionOutline();
	void RefreshDetail();
	void RefreshStats();

	/** ItemType 줄의 SlotIndex 번째 가진 것 (없으면 None) */
	FName GetItemId(ESurvivorRewardType ItemType, int32 SlotIndex) const;

	/** ItemType 줄(무기/패시브)의 SlotIndex 번째 칸. 패시브 줄에는 버프/오라/회복 스킬도 있다 */
	bool GetSlotItem(ESurvivorRewardType ItemType, int32 SlotIndex, FSurvivorSlotItem& OutItem) const;

	UTextBlock* MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold = false);
	UWidget* MakeTitle(const FText& Text);
	void AddDetailRow(UVerticalBox* Parent, const FText& Label, const FText& Value);
	void AddStatRow(const FText& Label, const FText& Value, const FLinearColor& ValueColor);

	UPROPERTY(Transient)
	UTextBlock* WeaponsTitleText = nullptr;

	UPROPERTY(Transient)
	UTextBlock* PassivesTitleText = nullptr;

	UPROPERTY(Transient)
	UVerticalBox* WeaponGrid = nullptr;

	UPROPERTY(Transient)
	UVerticalBox* PassiveGrid = nullptr;

	UPROPERTY(Transient)
	UVerticalBox* DetailBox = nullptr;

	UPROPERTY(Transient)
	UVerticalBox* StatList = nullptr;

	/** 칸마다: 고른 표시 테두리 / 버튼 / 아이콘 / 레벨 */
	UPROPERTY(Transient)
	TArray<UBorder*> WeaponOutlines;

	UPROPERTY(Transient)
	TArray<UBorder*> PassiveOutlines;

	UPROPERTY(Transient)
	TArray<UButton*> WeaponButtons;

	UPROPERTY(Transient)
	TArray<UButton*> PassiveButtons;

	UPROPERTY(Transient)
	TArray<UImage*> WeaponIcons;

	UPROPERTY(Transient)
	TArray<UImage*> PassiveIcons;

	UPROPERTY(Transient)
	TArray<UTextBlock*> WeaponLevels;

	UPROPERTY(Transient)
	TArray<UTextBlock*> PassiveLevels;

	UPROPERTY(Transient)
	TArray<USurvivorPauseSlotProxy*> SlotProxies;

	TWeakObjectPtr<USurvivorWeaponComponent> WeaponSource;
	TWeakObjectPtr<USurvivorStatComponent> StatSource;
	TWeakObjectPtr<USurvivorHealthComponent> HealthSource;

	/** 고른 아이콘 (Id 로 기억: 순서가 바뀌어도 같은 것) */
	/** 고른 칸이 있는 줄 (무기/패시브) */
	ESurvivorRewardType SelectedType = ESurvivorRewardType::Weapon;

	/** 고른 것의 데이터 종류 (패시브 줄의 버프 스킬은 Weapon) */
	ESurvivorRewardType SelectedDataType = ESurvivorRewardType::Weapon;
	FName SelectedId;
};
