// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Weapons/SurvivorWeaponComponent.h"
#include "SurvivorPlayerController.generated.h"

class ASurvivorTreasureChest;
class USurvivorChestRewardWidget;
class USurvivorDamageNumberWidget;
class USurvivorExperienceComponent;
class USurvivorHealthComponent;
class USurvivorHudWidget;
class USurvivorLevelUpWidget;
class USurvivorLoadingWidget;
class USurvivorOptionsWidget;
class USurvivorPauseInfoWidget;
class USurvivorResultWidget;

/**
 * 인게임 플레이어 컨트롤러.
 * - 시작: 로딩 화면 (주변 지형 스트리밍이 끝나고 캐릭터가 땅에 내려설 때까지). 그동안 입력/HUD 꺼짐
 * - 평소: 게임 입력 전용 (커서 숨김, 마우스로 카메라 회전), HUD 표시 (위쪽 레벨/경험치 바, 오른쪽 위 [옵션 ESC])
 * - Esc(게임패드 Start): 옵션 팝업 열기. 열려 있는 동안 게임 일시정지 + 커서 표시, 뒤 화면 블러.
 *   팝업 양옆에 일시정지 정보(USurvivorPauseInfoWidget: 왼쪽 위 가진 무기/패시브 + 누르면 상세 수치, 오른쪽 능력치)를 함께 보여준다.
 *   레벨업 보상 창에서도 Esc 로 열 수 있다 (닫으면 보상 창으로 돌아감)
 * - 팝업의 '시작 화면으로' -> 확인 -> 타이틀 맵으로 이동
 * - 레벨업 보상: 레벨이 오를 때마다 보상 선택 창 (게임 일시정지). 여러 레벨이 한 번에 오르면 그 수만큼 차례로 고른다.
 *   시작 무기가 없으면 로딩이 끝난 뒤 시작 무기 선택 창부터 띄운다.
 * - 데미지 숫자: 무기가 피해를 줄 때마다 / 플레이어가 맞을 때마다 화면에 표시 (옵션에서 끌 수 있음)
 * - 사망: ResultDelay 초 뒤 결과 화면 (버틴 시간/레벨/처치 수/준 피해/무기). [다시 하기] = 로딩 화면 후 같은 맵 다시 열기, [타이틀로]
 * - 스테이지 클리어 (마지막 보스 처치, ASurvivorMonsterSpawner 가 알림): 시간을 멈추고 무적, ResultDelay 초 뒤 "스테이지 클리어" 결과 화면
 * - 보물 상자 (보스를 잡으면 나오는 ASurvivorTreasureChest 에 닿으면): 게임 정지 + 무작위 강화 (USurvivorPickupSettings::ChestRewardCount 개)
 *   + 받은 것을 보여 주는 창 (USurvivorChestRewardWidget). [확인] 하면 상자가 사라지고 게임 재개 (밀린 레벨업 보상이 있으면 그 창부터)
 */
UCLASS()
class SURVIVORARENA_API ASurvivorPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASurvivorPlayerController();

	UFUNCTION(BlueprintCallable, Category = "Survivor|UI")
	void OpenOptions();

	UFUNCTION(BlueprintCallable, Category = "Survivor|UI")
	void CloseOptions();

	UFUNCTION(BlueprintPure, Category = "Survivor|UI")
	bool IsOptionsOpen() const;

	/** 맵을 연 뒤 로딩 화면을 보여주는 중인지 (사라지는 중이면 false). 몬스터 스포너도 이 값을 보고 기다린다 */
	UFUNCTION(BlueprintPure, Category = "Survivor|UI")
	bool IsLoadingScreenActive() const { return bLoadingScreenActive; }

	/** 레벨업 보상(또는 시작 무기) 선택 창이 떠 있는지 */
	UFUNCTION(BlueprintPure, Category = "Survivor|UI")
	bool IsRewardSelectionOpen() const;

	/** 받을 레벨업 보상 수 (선택 창은 다음 틱에 뜬다) */
	void QueueLevelUpRewards(int32 Count);

	/** 로딩이 끝난 뒤 지금까지 버틴 시간 (일시정지 시간 제외, 사망/클리어하면 멈춤) */
	float GetSurvivalTime() const;

	/** 마지막 보스를 잡았을 때 (스포너가 부른다): 시간 정지, 무적, 잠시 뒤 클리어 결과 화면 */
	void HandleStageCleared();

	bool IsStageCleared() const { return bStageCleared; }

	/** 사망 또는 클리어로 이번 판이 끝났는지 */
	bool IsRunOver() const { return bPlayerDead || bStageCleared; }

	/**
	 * 보물 상자를 열었을 때 (상자가 부른다): 게임을 멈추고 무작위 강화를 받은 뒤 보상 창을 띄운다.
	 * 창을 띄우지 못했으면 false (상자는 바로 사라진다). [확인] 하면 Chest->FinishOpen()
	 */
	bool OpenTreasureChest(ASurvivorTreasureChest* Chest);

	/** 보물 상자 보상 창이 떠 있는지 */
	bool IsChestRewardOpen() const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	/** 플레이 화면 HUD. USurvivorHudWidget을 부모로 한 위젯 블루프린트로 교체 가능 */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USurvivorHudWidget> HudClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USurvivorOptionsWidget> OptionsClass;

	/** 일시정지(옵션 팝업) 때 양옆에 보여줄 정보: 가진 무기/패시브, 능력치 */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USurvivorPauseInfoWidget> PauseInfoClass;

	/** 로딩 화면 (타이틀과 같은 클래스를 쓰면 이어져 보인다) */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USurvivorLoadingWidget> LoadingClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USurvivorLevelUpWidget> LevelUpClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USurvivorDamageNumberWidget> DamageNumberClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USurvivorResultWidget> ResultClass;

	/** 보물 상자 보상 창 */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USurvivorChestRewardWidget> ChestRewardClass;

	/** 쓰러진 뒤 결과 화면까지 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ClampMin = "0.0", Units = "s"))
	float ResultDelay = 2.5f;

private:
	void HandleOptionsInput();

	/** HUD 경험치 바가 지금 조종 중인 폰의 경험치를 보여주게 한다 */
	void RefreshHudExperienceSource();

	UFUNCTION()
	void HandleOptionsBack();

	UFUNCTION()
	void HandleReturnToTitle();

	void BeginLoadingScreen();
	void UpdateLoadingScreen(float DeltaSeconds);
	void FinishLoadingScreen(bool bTimedOut);

	/**
	 * 로딩 화면 동안 시작 무기 후보를 미리 뽑고 FX 를 불러 둔다 (한 번만, 무기 컴포넌트가 준비된 뒤).
	 * 로딩 화면은 이것까지 다 불러올 때까지 기다리므로 시작 무기를 고른 순간 멈추지 않는다
	 */
	void PrepareStartingChoices();

	/** 조종 중인 폰의 경험치/무기 컴포넌트에 연결 (레벨업 알림, 데미지 숫자, HUD 슬롯) */
	void BindGameplayComponents();
	void UnbindGameplayComponents();

	UFUNCTION()
	void HandleLevelUp(int32 NewLevel);

	UFUNCTION()
	void HandleRewardSelected(int32 ChoiceIndex);

	/** 보상 창: 카드 전체를 새로 뽑는다 (다시 뽑기 한 번 씀, 지금 카드와 다른 것 먼저) */
	UFUNCTION()
	void HandleRerollRequested();

	/** 보상 창: 그 카드(새 무기/패시브)를 이번 판에서 빼고 그 자리에만 새 카드 (제외 한 번 씀) */
	UFUNCTION()
	void HandleBanishRequested(int32 ChoiceIndex);

	void HandleDamageDealt(const FVector& WorldLocation, float Damage, bool bCritical);

	UFUNCTION()
	void HandleDamageTaken(USurvivorHealthComponent* HealthComponent, float Damage, bool bDodged, AActor* DamageInstigator);

	UFUNCTION()
	void HandlePlayerDeath(USurvivorHealthComponent* HealthComponent, AActor* Killer);

	void ShowResultScreen();

	UFUNCTION()
	void HandleRetryRequested();

	/** 로딩 화면을 그린 뒤 같은 맵을 다시 연다 */
	void OpenRetryMap();

	UFUNCTION()
	void HandleChestRewardConfirmed();

	/** 받을 보상이 있고 다른 창이 없으면 선택 창을 띄운다 */
	void TryShowRewardSelection();
	void ShowRewardSelection(bool bStartingWeapon);
	/** CurrentChoices 로 보상 창 카드를 다시 그린다 (다시 뽑기/제외 남은 횟수 포함) */
	bool RefreshRewardPopup(bool bKeepHighlight);
	void CloseRewardSelection();

	UPROPERTY(Transient)
	USurvivorHudWidget* Hud = nullptr;

	UPROPERTY(Transient)
	USurvivorOptionsWidget* OptionsPopup = nullptr;

	UPROPERTY(Transient)
	USurvivorPauseInfoWidget* PauseInfo = nullptr;

	UPROPERTY(Transient)
	USurvivorLoadingWidget* LoadingScreen = nullptr;

	UPROPERTY(Transient)
	USurvivorLevelUpWidget* LevelUpPopup = nullptr;

	UPROPERTY(Transient)
	USurvivorDamageNumberWidget* DamageNumbers = nullptr;

	/** 지금 선택 창에 보여주는 보상 (카드 순서) */
	UPROPERTY(Transient)
	TArray<FSurvivorRewardChoice> CurrentChoices;

	TWeakObjectPtr<USurvivorExperienceComponent> BoundExperience;
	TWeakObjectPtr<USurvivorWeaponComponent> BoundWeapons;
	TWeakObjectPtr<USurvivorHealthComponent> BoundHealth;

	UPROPERTY(Transient)
	USurvivorResultWidget* ResultScreen = nullptr;

	UPROPERTY(Transient)
	USurvivorChestRewardWidget* ChestRewardPopup = nullptr;

	/** 보상 창이 떠 있는 동안 열린 상자 */
	TWeakObjectPtr<ASurvivorTreasureChest> OpenedChest;

	/** 로딩이 끝난 순간의 월드 게임 시간 (음수 = 아직 시작 전) */
	float RunStartTime = -1.f;
	/** 사망한 순간까지 버틴 시간 (음수 = 살아 있음) */
	float FinalSurvivalTime = -1.f;
	bool bPlayerDead = false;
	bool bStageCleared = false;
	FTimerHandle ResultTimerHandle;

	/** 다시 하기: 로딩 화면을 그린 뒤 맵을 열기까지 남은 시간 (게임이 멈춰 있어도 컨트롤러 Tick 으로 센다) */
	bool bRetryPending = false;
	float RetryCountdown = 0.f;
	FString RetryMapName;
	FString RetryOptions;
	FDelegateHandle DamageDealtHandle;

	/** 아직 고르지 않은 레벨업 보상 수 */
	int32 PendingLevelUpRewards = 0;

	/** 로딩이 끝나면 시작 무기를 고른다 */
	bool bStartingWeaponPending = false;

	/** 지금 떠 있는 창이 시작 무기 선택인지 */
	bool bShowingStartingChoice = false;

	/** 로딩 화면에서 미리 뽑아 FX 를 불러 둔 시작 무기 후보 (시작 무기 창을 열 때 쓴다) */
	UPROPERTY(Transient)
	TArray<FSurvivorRewardChoice> PreparedStartingChoices;
	bool bStartingChoicesPrepared = false;

	bool bLoadingScreenActive = false;
	float LoadingElapsed = 0.f;
	/** 준비가 끝난 상태가 이어진 시간 */
	float LoadingReadyTime = 0.f;
};
