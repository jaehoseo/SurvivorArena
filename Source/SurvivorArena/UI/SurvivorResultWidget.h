// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UObject/SoftObjectPath.h"
#include "SurvivorResultWidget.generated.h"

class UButton;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;
class UWidget;

/** 결과 화면에 보여줄 무기/패시브 하나 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorResultItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	FSoftObjectPath Icon;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	FText Name;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	bool bMaxLevel = false;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	FLinearColor Color = FLinearColor::White;

	/** 무기별 누적 피해 줄(FSurvivorRunSummary::WeaponDamage)만: 이번 판에 준 피해 */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	float Damage = 0.f;

	/** 무기별 누적 피해 줄만: 가진 시간 동안의 초당 피해 */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	float DamagePerSecond = 0.f;
};

/** 한 판의 결과 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorRunSummary
{
	GENERATED_BODY()

	/** 버틴 시간 (초, 일시정지 시간 제외) */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	float SurvivalTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 Level = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	float DamageDealt = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	TArray<FSurvivorResultItem> Weapons;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	TArray<FSurvivorResultItem> Passives;

	/** 무기별 누적 피해 (피해 큰 순, USurvivorWeaponComponent::GetTotalDamageByWeapon) */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	TArray<FSurvivorResultItem> WeaponDamage;

	/** 스테이지 클리어 (마지막 보스 처치). false = 쓰러짐 */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	bool bCleared = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivorResultActionSignature);

/**
 * 사망 / 스테이지 클리어 후 결과 화면 (게임이 멈춘 상태로 표시). 제목만 다르다 ("쓰러졌습니다" / "스테이지 클리어").
 * 왼쪽: 버틴 시간 / 레벨 / 처치 수 / 준 피해 + 가졌던 무기·패시브 아이콘. 오른쪽: 무기별 누적 피해
 * (아이콘, 이름, 피해, 1등 대비 막대, 전체 중 비율 · 가진 시간 동안의 초당 피해. 많으면 스크롤). 아래 [다시 하기] [타이틀로].
 * 키: Enter/Space (게임패드 A) = 다시 하기, 게임패드 B = 타이틀로. 버튼 동작은 델리게이트로만 알린다 (처리: ASurvivorPlayerController).
 */
UCLASS()
class SURVIVORARENA_API USurvivorResultWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorResultWidget(const FObjectInitializer& ObjectInitializer);

	void ShowSummary(const FSurvivorRunSummary& Summary);

	UPROPERTY(BlueprintAssignable, Category = "Result")
	FSurvivorResultActionSignature OnRetryRequested;

	UPROPERTY(BlueprintAssignable, Category = "Result")
	FSurvivorResultActionSignature OnTitleRequested;

	/** "05:23" / "1:02:05" */
	static FText FormatTime(float Seconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText TitleLabel;

	/** 스테이지 클리어일 때 제목 */
	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText ClearedTitleLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText TimeLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText LevelLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText KillsLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText DamageLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText WeaponsLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText PassivesLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText WeaponDamageLabel;

	/** 무기별 누적 피해 줄 아래 글: {0} = 전체 중 비율 (예: 34%), {1} = 초당 피해 */
	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText WeaponDamageDetailFormat;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText RetryLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Text")
	FText TitleButtonLabel;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Layout")
	float PanelWidth = 1120.f;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Layout")
	float ItemIconSize = 40.f;

	/** 오른쪽 무기별 누적 피해 칸의 폭 */
	UPROPERTY(EditDefaultsOnly, Category = "Result|Layout")
	float WeaponDamageWidth = 470.f;

	/** 무기별 누적 피해 목록이 이보다 길면 스크롤 */
	UPROPERTY(EditDefaultsOnly, Category = "Result|Layout")
	float WeaponDamageMaxHeight = 500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Layout")
	float WeaponDamageIconSize = 36.f;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Layout")
	float WeaponDamageBarHeight = 6.f;

	/** 창이 뜬 직후 이 시간(초) 동안은 입력을 받지 않는다 (마지막 순간 누르던 키로 바로 넘어가지 않게) */
	UPROPERTY(EditDefaultsOnly, Category = "Result")
	float InputDelay = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Result|Style")
	FLinearColor TitleColor = FLinearColor(0.95f, 0.35f, 0.3f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Result|Style")
	FLinearColor ClearedTitleColor = FLinearColor(1.f, 0.8f, 0.3f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Result|Style")
	FLinearColor WeaponDamageBarBackgroundColor = FLinearColor(1.f, 1.f, 1.f, 0.08f);

private:
	UFUNCTION()
	void HandleRetryClicked();

	UFUNCTION()
	void HandleTitleClicked();

	void BuildDefaultLayout();
	UTextBlock* MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold = false);
	UTextBlock* AddStatRow(UVerticalBox* Parent, const FText& Label);
	UHorizontalBox* AddItemSection(UVerticalBox* Parent, const FText& Label);
	void FillItems(UHorizontalBox* Row, const TArray<FSurvivorResultItem>& Items);
	/** 등급 색 테두리 + 아이콘 + 오른쪽 아래 레벨 (MAX) */
	UWidget* MakeItemIcon(const FSurvivorResultItem& Item, float Size);
	void FillWeaponDamage(const TArray<FSurvivorResultItem>& Items);
	/** 무기별 누적 피해 한 줄. TopDamage = 1등 피해 (막대), TotalDamage = 전부 더한 피해 (비율) */
	UWidget* MakeWeaponDamageRow(const FSurvivorResultItem& Item, float TopDamage, float TotalDamage);
	UButton* MakeButton(const FText& Label, bool bPrimary);
	bool CanAcceptInput() const;

	UPROPERTY(Transient)
	UTextBlock* TitleText = nullptr;

	UPROPERTY(Transient)
	UTextBlock* TimeValue = nullptr;

	UPROPERTY(Transient)
	UTextBlock* LevelValue = nullptr;

	UPROPERTY(Transient)
	UTextBlock* KillsValue = nullptr;

	UPROPERTY(Transient)
	UTextBlock* DamageValue = nullptr;

	UPROPERTY(Transient)
	UHorizontalBox* WeaponRow = nullptr;

	UPROPERTY(Transient)
	UHorizontalBox* PassiveRow = nullptr;

	UPROPERTY(Transient)
	UVerticalBox* WeaponDamageList = nullptr;

	double ShownTime = 0.0;
	bool bActionTaken = false;
};
