// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivorHudWidget.generated.h"

class ASurvivorMonster;
class ASurvivorMonsterSpawner;
class UBorder;
class UButton;
class UCanvasPanel;
class UImage;
class UProgressBar;
class UTextBlock;
class UWidget;
class USurvivorExperienceComponent;
class USurvivorMinimapWidget;
class USurvivorWeaponComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivorHudActionSignature);

/**
 * 플레이 화면 HUD.
 * - 위쪽 가운데: [Lv N] + 경험치 바 (바 안에 진행도 "37.5%", 최대 레벨이면 "MAX")
 * - 경험치 바 아래: 버틴 시간 + 처치 수 (게임이 멈춘 시간은 빠진다). 다음 보스가 BossCountdownSeconds 안이면 "보스 0:25" 도 붙는다
 * - 그 아래 가운데: 보스가 살아 있는 동안 보스 이름 + 체력 바
 * - 화면 위쪽 1/3: 보스가 나오면 "<이름> 등장!" 을 BossBannerTime 동안 보여주고 흐려진다
 * - 화면 가장자리: 보스 성소(깨어난 동안)나 보스가 화면 밖이면 그쪽 방향 화살표 + 거리 ("성소 42m")
 * - 왼쪽 위: 무기 슬롯 줄 + 패시브 슬롯 줄 (아이콘 + 레벨, 빈 칸은 어둡게)
 * - 오른쪽 위: [옵션 ESC] 버튼. 플레이 중에는 커서가 숨겨져 있으므로 옵션은 Esc(게임패드 Start)로 연다.
 * - 옵션 버튼 아래 오른쪽: 피해 미터. 가진 공격 무기마다 최근 DamageMeterWindow 초 동안 준 피해 + 초당 피해 + 막대 (피해 큰 순).
 *   옵션 '데미지 미터 표시' 로 끈다. DamageMeterRefreshInterval 마다 갱신
 * - 오른쪽 아래: 미니맵 (USurvivorMinimapWidget, bShowMinimap)
 * 경험치는 SetExperienceSource() 로 받은 컴포넌트를 따라가고, 버튼 동작은 델리게이트로만 알린다. (처리: ASurvivorPlayerController)
 */
UCLASS()
class SURVIVORARENA_API USurvivorHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorHudWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintAssignable, Category = "HUD")
	FSurvivorHudActionSignature OnOptionsRequested;

	/** 경험치 바가 보여줄 대상. nullptr 이면 경험치 바를 숨긴다. */
	void SetExperienceSource(USurvivorExperienceComponent* InExperience);

	/** 무기/패시브 슬롯이 보여줄 대상. nullptr 이면 슬롯을 숨긴다. */
	void SetWeaponSource(USurvivorWeaponComponent* InWeapons);

	/** 버틴 시간 표시 시작 (월드 게임 시간 기준이라 일시정지 시간은 빠진다). 음수면 숨김 */
	void SetRunStartTime(float InWorldTime);

	/** 버틴 시간을 이 값에서 멈춘다 (사망) */
	void FreezeRunTime(float InElapsedSeconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// --- 텍스트 ---
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText OptionsLabel;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText OptionsKeyHint;

	/** {0} = 레벨 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText LevelFormat;

	/** 최대 레벨일 때 경험치 바 안에 표시 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText MaxLevelText;

	/** {0} = 버틴 시간, {1} = 처치 수 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText RunInfoFormat;

	/** 다음 보스가 가까울 때 RunInfo 뒤에 붙는다. {0} = 남은 시간 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText BossCountdownFormat;

	/** 보스 등장 알림. {0} = 보스 이름 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText BossBannerFormat;

	// --- 배치 ---
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Layout")
	FVector2D OptionsButtonSize = FVector2D(156.f, 50.f);

	/** 화면 오른쪽 위 모서리에서 떨어진 거리 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Layout")
	FVector2D ScreenMargin = FVector2D(24.f, 24.f);

	/** 경험치 바 크기 (레벨 표시 제외) */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Layout")
	FVector2D ExpBarSize = FVector2D(720.f, 26.f);

	/** 레벨 표시 칸 너비 (경험치 바 왼쪽) */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Layout")
	float LevelTextWidth = 110.f;

	/** 무기/패시브 슬롯 한 칸 크기 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Layout")
	float ItemSlotSize = 44.f;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Layout")
	float ItemSlotSpacing = 4.f;

	// --- 스타일 ---
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Style")
	int32 ButtonFontSize = 20;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Style")
	int32 LevelFontSize = 26;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Style")
	int32 ExpPercentFontSize = 15;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Style")
	FLinearColor ExpBarFillColor = FLinearColor(0.30f, 0.72f, 1.f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Style")
	FLinearColor ExpBarBackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.6f);

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Style")
	FLinearColor EmptySlotColor = FLinearColor(0.f, 0.f, 0.f, 0.35f);

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Style")
	int32 SlotLevelFontSize = 11;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Style")
	int32 RunInfoFontSize = 20;

	// --- 보스 ---
	/** 다음 보스까지 이 시간(초) 이하가 되면 남은 시간을 보여준다 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss", meta = (ClampMin = "0.0", Units = "s"))
	float BossCountdownSeconds = 30.f;

	/** 보스 등장 알림을 보여주는 시간 (마지막 1/3 동안 흐려진다) */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss", meta = (ClampMin = "0.0", Units = "s"))
	float BossBannerTime = 3.f;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss")
	FVector2D BossBarSize = FVector2D(600.f, 18.f);

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss")
	int32 BossNameFontSize = 20;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss")
	int32 BossBannerFontSize = 44;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss")
	FLinearColor BossColor = FLinearColor(1.f, 0.35f, 0.25f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss")
	FLinearColor BossBarFillColor = FLinearColor(0.85f, 0.15f, 0.12f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss")
	FLinearColor BossBarBackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.6f);

	/** 성소/보스가 화면 밖이면 화면 가장자리에 방향과 거리를 보여준다 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss")
	bool bShowBossMarker = true;

	/** 화면 가장자리에서 방향 표시까지 여백 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss", meta = (ClampMin = "0.0"))
	float BossMarkerEdgeMargin = 70.f;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss")
	int32 BossMarkerFontSize = 18;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Boss")
	int32 BossMarkerArrowSize = 30;

	/** {0} = 거리 (m) */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText SanctuaryMarkerFormat;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText BossMarkerFormat;

	// --- 미니맵 ---
	/** 오른쪽 아래에 미니맵 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Minimap")
	bool bShowMinimap = true;

	/** 비우면 USurvivorMinimapWidget */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Minimap", meta = (EditCondition = "bShowMinimap"))
	TSubclassOf<USurvivorMinimapWidget> MinimapClass;

	// --- 피해 미터 ---
	/** 제목. {0} = 집계 시간 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText DamageMeterTitleFormat;

	/** 초당 피해. {0} = 값 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Text")
	FText DamagePerSecondFormat;

	/** 최근 몇 초 동안의 피해를 보여줄지 (최대 120초) */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter", meta = (ClampMin = "1.0", ClampMax = "120.0", Units = "s"))
	float DamageMeterWindow = 60.f;

	/** 숫자/막대를 다시 계산하는 간격 (기록이 1초 칸이라 1초면 충분하다) */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter", meta = (ClampMin = "0.05", Units = "s"))
	float DamageMeterRefreshInterval = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter")
	float DamageMeterWidth = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter")
	float DamageMeterIconSize = 32.f;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter")
	float DamageMeterBarHeight = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter")
	int32 DamageMeterTitleFontSize = 13;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter")
	int32 DamageMeterNameFontSize = 14;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter")
	int32 DamageMeterValueFontSize = 14;

	/** 초당 피해 글자 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter")
	int32 DamageMeterSubFontSize = 11;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter")
	FLinearColor DamageMeterBackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.45f);

	UPROPERTY(EditDefaultsOnly, Category = "HUD|DamageMeter")
	FLinearColor DamageMeterBarBackgroundColor = FLinearColor(1.f, 1.f, 1.f, 0.08f);

private:
	UFUNCTION()
	void HandleOptionsClicked();

	UFUNCTION()
	void HandleExperienceChanged(USurvivorExperienceComponent* ExperienceComponent);

	UFUNCTION()
	void HandleInventoryChanged(USurvivorWeaponComponent* WeaponComponent);

	void BuildDefaultLayout();
	void RefreshExperience();
	void UnbindExperience();

	/** 버틴 시간 / 처치 수 / 보스 카운트다운 */
	void RefreshRunInfo(const UWorld* World, const ASurvivorMonsterSpawner* Spawner);
	/** 보스 체력 바 / 등장 알림 */
	void RefreshBoss(const UWorld* World, const ASurvivorMonsterSpawner* Spawner);
	/** 화면 밖 성소/보스 방향 표시 */
	void RefreshBossMarker(const ASurvivorMonsterSpawner* Spawner);
	ASurvivorMonsterSpawner* FindSpawner(const UWorld* World);

	/** 슬롯 줄 하나 (무기 또는 패시브) */
	UWidget* BuildItemRow(int32 NumSlots, TArray<UBorder*>& OutFrames, TArray<UImage*>& OutIcons, TArray<UTextBlock*>& OutLevels);
	void RefreshItemSlots();
	void UnbindWeapons();

	/** 피해 미터 (오른쪽, 옵션 버튼 아래). 줄은 무기 칸 수만큼 미리 만든다 */
	void BuildDamageMeter(UCanvasPanel* RootCanvas);
	/** 줄 하나: [아이콘] 이름 ......... 피해 / [막대] 초당 피해 */
	UWidget* BuildDamageMeterRow();
	/** InDeltaTime 만큼 기다렸다가 DamageMeterRefreshInterval 마다 다시 채운다 */
	void RefreshDamageMeter(float InDeltaTime);

	UPROPERTY(Transient)
	UButton* OptionsButton = nullptr;

	/** 레벨 + 경험치 바 묶음 (대상이 없으면 숨김) */
	UPROPERTY(Transient)
	UWidget* ExpPanel = nullptr;

	UPROPERTY(Transient)
	UTextBlock* LevelText = nullptr;

	UPROPERTY(Transient)
	UProgressBar* ExpBar = nullptr;

	UPROPERTY(Transient)
	UTextBlock* ExpPercentText = nullptr;

	TWeakObjectPtr<USurvivorExperienceComponent> ExperienceSource;

	/** 무기/패시브 슬롯 묶음 (대상이 없으면 숨김) */
	UPROPERTY(Transient)
	UWidget* ItemPanel = nullptr;

	UPROPERTY(Transient)
	TArray<UBorder*> WeaponFrames;

	UPROPERTY(Transient)
	TArray<UImage*> WeaponIcons;

	UPROPERTY(Transient)
	TArray<UTextBlock*> WeaponLevels;

	UPROPERTY(Transient)
	TArray<UBorder*> PassiveFrames;

	UPROPERTY(Transient)
	TArray<UImage*> PassiveIcons;

	UPROPERTY(Transient)
	TArray<UTextBlock*> PassiveLevels;

	TWeakObjectPtr<USurvivorWeaponComponent> WeaponSource;

	/** 버틴 시간 / 처치 수 */
	UPROPERTY(Transient)
	UTextBlock* RunInfoText = nullptr;

	float RunStartTime = -1.f;
	float FrozenElapsed = -1.f;
	int32 ShownSeconds = -1;
	int32 ShownKills = -1;
	int32 ShownBossCountdown = -1;

	// --- 보스 ---
	UPROPERTY(Transient)
	UWidget* BossPanel = nullptr;

	UPROPERTY(Transient)
	UTextBlock* BossNameText = nullptr;

	UPROPERTY(Transient)
	UProgressBar* BossBar = nullptr;

	UPROPERTY(Transient)
	UTextBlock* BossBannerText = nullptr;

	/** 화면 가장자리 방향 표시 (화살표 + 거리) */
	UPROPERTY(Transient)
	UWidget* BossMarker = nullptr;

	UPROPERTY(Transient)
	UTextBlock* BossMarkerArrow = nullptr;

	UPROPERTY(Transient)
	UTextBlock* BossMarkerLabel = nullptr;

	TWeakObjectPtr<ASurvivorMonsterSpawner> CachedSpawner;
	/** 스포너를 마지막으로 찾아본 월드 시간 (없을 때 매 프레임 찾지 않게) */
	float LastSpawnerSearchTime = -100.f;

	/** 지금 체력 바/알림이 보여주는 보스 */
	TWeakObjectPtr<ASurvivorMonster> ShownBoss;
	/** 알림을 띄운 월드 시간 (음수 = 없음) */
	float BossBannerStartTime = -1.f;

	// --- 피해 미터 ---
	UPROPERTY(Transient)
	UWidget* DamageMeterPanel = nullptr;

	UPROPERTY(Transient)
	UTextBlock* DamageMeterTitle = nullptr;

	/** 줄마다 (같은 순서) */
	UPROPERTY(Transient)
	TArray<UWidget*> DamageMeterRows;

	UPROPERTY(Transient)
	TArray<UBorder*> DamageMeterIconFrames;

	UPROPERTY(Transient)
	TArray<UImage*> DamageMeterIcons;

	UPROPERTY(Transient)
	TArray<UTextBlock*> DamageMeterNames;

	UPROPERTY(Transient)
	TArray<UTextBlock*> DamageMeterValues;

	UPROPERTY(Transient)
	TArray<UTextBlock*> DamageMeterRates;

	UPROPERTY(Transient)
	TArray<UProgressBar*> DamageMeterBars;

	/** 줄마다 지금 보여주는 무기 (바뀔 때만 아이콘/이름/색을 다시 넣는다) */
	TArray<FName> DamageMeterRowIds;

	/** 다음 갱신까지 남은 시간 (0 이하 = 바로) */
	float DamageMeterRefreshTimer = 0.f;

	UPROPERTY(Transient)
	USurvivorMinimapWidget* Minimap = nullptr;
};
