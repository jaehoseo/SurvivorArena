// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorPlayerController.h"

#include "Components/InputComponent.h"
#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "GameMapsSettings.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "Game/SurvivorCharacter.h"
#include "Monster/SurvivorMonsterSpawner.h"
#include "Options/SurvivorGameUserSettings.h"
#include "Pickups/SurvivorPickupSettings.h"
#include "Pickups/SurvivorTreasureChest.h"
#include "Progression/SurvivorExperienceComponent.h"
#include "UI/SurvivorChestRewardWidget.h"
#include "UI/SurvivorDamageNumberWidget.h"
#include "UI/SurvivorHudWidget.h"
#include "UI/SurvivorLevelUpWidget.h"
#include "UI/SurvivorLoadingSettings.h"
#include "UI/SurvivorLoadingWidget.h"
#include "UI/SurvivorOptionsWidget.h"
#include "UI/SurvivorPauseInfoWidget.h"
#include "UI/SurvivorResultWidget.h"
#include "Stats/SurvivorHealthComponent.h"
#include "Stats/SurvivorStatComponent.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "Weapons/SurvivorSkillDatabase.h"
#include "UObject/Package.h"
#include "Weapons/SurvivorWeaponSettings.h"

#define LOCTEXT_NAMESPACE "SurvivorPlayerController"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorPC, Log, All);

ASurvivorPlayerController::ASurvivorPlayerController()
{
	HudClass = USurvivorHudWidget::StaticClass();
	OptionsClass = USurvivorOptionsWidget::StaticClass();
	PauseInfoClass = USurvivorPauseInfoWidget::StaticClass();
	LoadingClass = USurvivorLoadingWidget::StaticClass();
	LevelUpClass = USurvivorLevelUpWidget::StaticClass();
	DamageNumberClass = USurvivorDamageNumberWidget::StaticClass();
	ResultClass = USurvivorResultWidget::StaticClass();
	ChestRewardClass = USurvivorChestRewardWidget::StaticClass();
}

void ASurvivorPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	// 저장된 볼륨/품질 적용
	if (USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get())
	{
		Settings->ApplyRuntimeSettings();
	}

	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;

	UClass* HudWidgetClass = HudClass ? HudClass.Get() : USurvivorHudWidget::StaticClass();
	Hud = CreateWidget<USurvivorHudWidget>(this, HudWidgetClass);
	if (Hud)
	{
		Hud->OnOptionsRequested.AddUniqueDynamic(this, &ASurvivorPlayerController::OpenOptions);
		Hud->AddToViewport(0);
		RefreshHudExperienceSource();
	}

	// 데미지 숫자 (HUD 위, 팝업 아래)
	UClass* DamageNumberWidgetClass = DamageNumberClass ? DamageNumberClass.Get() : USurvivorDamageNumberWidget::StaticClass();
	DamageNumbers = CreateWidget<USurvivorDamageNumberWidget>(this, DamageNumberWidgetClass);
	if (DamageNumbers)
	{
		DamageNumbers->AddToViewport(1);
	}

	BindGameplayComponents();

	// 맵은 열렸지만 주변 지형 타일이 아직 올라오는 중이므로 로딩 화면부터 보여준다
	BeginLoadingScreen();
}

// ---------------------------------------------------------------------------------------------------------------------
// 로딩 화면
// ---------------------------------------------------------------------------------------------------------------------

void ASurvivorPlayerController::BeginLoadingScreen()
{
	UClass* LoadingWidgetClass = LoadingClass ? LoadingClass.Get() : USurvivorLoadingWidget::StaticClass();
	LoadingScreen = CreateWidget<USurvivorLoadingWidget>(this, LoadingWidgetClass);
	if (!LoadingScreen)
	{
		UE_LOG(LogSurvivorPC, Error, TEXT("Failed to create the loading screen widget."));
		return;
	}

	LoadingScreen->ApplyScreenForMap(GetWorld()->GetOutermost()->GetName());
	LoadingScreen->SetStatusText(LOCTEXT("LoadingTerrain", "지형을 불러오는 중"));
	LoadingScreen->SetProgress(0.1f, true); // 타이틀 로딩 화면이 멈춰 있던 값에서 이어서
	LoadingScreen->SetProgress(0.3f);       // 맵 자체는 이미 열렸다
	LoadingScreen->AddToViewport(200);

	bLoadingScreenActive = true;
	LoadingElapsed = 0.f;
	LoadingReadyTime = 0.f;

	// 로딩 중에는 HUD를 숨기고 게임 입력을 막는다 (UI 전용 입력 모드 = 뷰포트가 게임 입력을 무시)
	if (Hud)
	{
		Hud->SetVisibility(ESlateVisibility::Collapsed);
	}
	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = false;
}

void ASurvivorPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bLoadingScreenActive)
	{
		UpdateLoadingScreen(DeltaSeconds);
	}

	// 일시정지 중에도 컨트롤러는 틱한다 (선택 창을 고르고 나면 다음 보상을 이어서)
	TryShowRewardSelection();

	// 다시 하기: 로딩 화면이 한 번 그려진 뒤 맵을 연다
	if (bRetryPending)
	{
		RetryCountdown -= DeltaSeconds;
		if (RetryCountdown <= 0.f)
		{
			bRetryPending = false;
			OpenRetryMap();
		}
	}
}

void ASurvivorPlayerController::UpdateLoadingScreen(float DeltaSeconds)
{
	const USurvivorLoadingSettings* Settings = USurvivorLoadingSettings::Get();
	UWorld* CurrentWorld = GetWorld();
	LoadingElapsed += DeltaSeconds;

	// 시작 무기 후보를 미리 뽑아 FX 를 불러 둔다 (아래 3) 에서 기다린다)
	PrepareStartingChoices();

	// 1) 레벨 스트리밍: 지금 보이도록 요청된 레벨(월드 컴포지션 타일 등)이 모두 보이는지
	int32 NumRequested = 0;
	int32 NumReady = 0;
	bool bStreamingDone = true;
	if (Settings->bWaitForLevelStreaming && CurrentWorld)
	{
		for (const ULevelStreaming* StreamingLevel : CurrentWorld->GetStreamingLevels())
		{
			// 패키지가 없어서 못 불러온 레벨은 기다려도 소용없으므로 뺀다
			const ULevelStreaming::ECurrentState StreamingState = StreamingLevel ? StreamingLevel->GetCurrentState() : ULevelStreaming::ECurrentState::Removed;
			if (StreamingState == ULevelStreaming::ECurrentState::Removed || StreamingState == ULevelStreaming::ECurrentState::FailedToLoad)
			{
				continue;
			}

			const bool bWantVisible = StreamingLevel->ShouldBeVisible();
			if (!bWantVisible && !StreamingLevel->ShouldBeLoaded())
			{
				continue;
			}

			++NumRequested;
			if (bWantVisible ? StreamingLevel->IsLevelVisible() : StreamingLevel->IsLevelLoaded())
			{
				++NumReady;
			}
		}
		bStreamingDone = NumReady >= NumRequested && !CurrentWorld->IsVisibilityRequestPending();
	}

	// 2) 캐릭터가 바닥을 찾아 내려섰는지 (ASurvivorCharacter 는 바닥이 생길 때까지 공중에서 기다린다)
	const APawn* ControlledPawn = GetPawn();
	bool bPawnReady = ControlledPawn != nullptr;
	if (const ASurvivorCharacter* SurvivorCharacter = Cast<ASurvivorCharacter>(ControlledPawn))
	{
		bPawnReady = !SurvivorCharacter->IsWaitingForGround();
	}

	// 진행도: 맵 열림 30% + 스트리밍 55% + 착지 10% + 마무리 5% (위젯이 뒤로 가지 않게 막는다)
	float StreamingRatio = 0.f;
	if (NumRequested > 0)
	{
		StreamingRatio = static_cast<float>(NumReady) / static_cast<float>(NumRequested);
	}
	else if (bPawnReady)
	{
		StreamingRatio = 1.f;
	}
	// 3) 게임 에셋 (비동기): 몬스터 (스포너가 미리 부르는 것. 덜 불렀으면 첫 스폰이 그 자리에서 다 기다린다) +
	//    무기 (보상 카드 아이콘, 가진 무기와 시작 무기 후보의 FX/사운드). 다 불러 둬야 시작 무기를 고른 뒤 멈추지 않는다
	const ASurvivorMonsterSpawner* Spawner = ASurvivorMonsterSpawner::Find(this);
	const bool bMonsterAssetsReady = !Settings->bWaitForGameAssets || !Spawner || !Spawner->IsPreloadingAssets();
	const USurvivorWeaponComponent* LoadingWeapons = BoundWeapons.Get();
	const bool bWeaponAssetsReady = !Settings->bWaitForGameAssets || !LoadingWeapons || !LoadingWeapons->IsLoadingAssets();

	const bool bReady = bStreamingDone && bPawnReady && bMonsterAssetsReady && bWeaponAssetsReady;
	const float SettleRatio = bReady ? FMath::Clamp(LoadingReadyTime / FMath::Max(Settings->SettleTime, KINDA_SMALL_NUMBER), 0.f, 1.f) : 0.f;

	if (LoadingScreen)
	{
		LoadingScreen->SetProgress(0.3f + 0.55f * StreamingRatio + (bPawnReady ? 0.1f : 0.f) + 0.05f * SettleRatio);
		if (!bStreamingDone)
		{
			LoadingScreen->SetStatusText(LOCTEXT("LoadingTerrain", "지형을 불러오는 중"));
		}
		else if (!bPawnReady)
		{
			LoadingScreen->SetStatusText(LOCTEXT("FindingGround", "시작 지점을 찾는 중"));
		}
		else if (!bMonsterAssetsReady)
		{
			LoadingScreen->SetStatusText(LOCTEXT("LoadingMonsters", "몬스터를 준비하는 중"));
		}
		else if (!bWeaponAssetsReady)
		{
			LoadingScreen->SetStatusText(LOCTEXT("LoadingWeapons", "무기를 준비하는 중"));
		}
		else
		{
			LoadingScreen->SetStatusText(LOCTEXT("AlmostReady", "곧 시작합니다"));
		}
	}

	// 준비된 상태가 SettleTime 동안 이어지고, 최소 표시 시간도 지났으면 닫는다
	LoadingReadyTime = bReady ? LoadingReadyTime + DeltaSeconds : 0.f;
	if (bReady && LoadingReadyTime >= Settings->SettleTime && LoadingElapsed >= Settings->MinimumDisplayTime)
	{
		FinishLoadingScreen(false);
		return;
	}

	if (LoadingElapsed >= Settings->MaxWaitTime)
	{
		UE_LOG(LogSurvivorPC, Warning, TEXT("Loading screen timed out after %.0f s (streaming %d / %d visible, pawn %s, monster assets %s, weapon assets %s). Closing it anyway."),
			LoadingElapsed, NumReady, NumRequested, bPawnReady ? TEXT("ready") : TEXT("still waiting for ground"),
			bMonsterAssetsReady ? TEXT("ready") : TEXT("still loading"), bWeaponAssetsReady ? TEXT("ready") : TEXT("still loading"));
		FinishLoadingScreen(true);
	}
}

void ASurvivorPlayerController::PrepareStartingChoices()
{
	USurvivorWeaponComponent* Weapons = BoundWeapons.Get();
	if (bStartingChoicesPrepared || !Weapons || !Weapons->HasBegunPlay())
	{
		return; // 무기 컴포넌트 BeginPlay(시작 무기 지급) 뒤에
	}
	bStartingChoicesPrepared = true;

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	if (!Weapons->HasAttackWeapon() && Settings->bOfferStartingWeaponChoice)
	{
		PreparedStartingChoices = Weapons->GenerateRewardChoices(Settings->StartingWeaponChoiceCount, true);
		Weapons->PreloadRewardAssets(PreparedStartingChoices);
	}
}

void ASurvivorPlayerController::FinishLoadingScreen(bool bTimedOut)
{
	bLoadingScreenActive = false;

	if (LoadingScreen)
	{
		LoadingScreen->FadeOutAndRemove(USurvivorLoadingSettings::Get()->FadeOutTime);
	}

	if (Hud)
	{
		Hud->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}

	// 옵션 팝업이 열려 있지 않으면 게임 입력으로
	if (!IsOptionsOpen())
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}

	if (!bTimedOut)
	{
		UE_LOG(LogSurvivorPC, Log, TEXT("Loading finished in %.1f s."), LoadingElapsed);
	}

	// 버틴 시간 기준점 (월드 게임 시간: 보상 선택/옵션으로 멈춘 시간은 빠진다)
	if (RunStartTime < 0.f && GetWorld())
	{
		RunStartTime = GetWorld()->GetTimeSeconds();
		if (Hud)
		{
			Hud->SetRunStartTime(RunStartTime);
		}
	}

	// 무기 없이 시작하는 캐릭터는 시작 무기부터 고른다
	const USurvivorWeaponComponent* Weapons = BoundWeapons.Get();
	if (Weapons && !Weapons->HasAttackWeapon() && USurvivorWeaponSettings::Get()->bOfferStartingWeaponChoice)
	{
		bStartingWeaponPending = true;
	}
}

void ASurvivorPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	RefreshHudExperienceSource();
	BindGameplayComponents();
}

void ASurvivorPlayerController::OnUnPossess()
{
	Super::OnUnPossess();
	RefreshHudExperienceSource();
	BindGameplayComponents();
}

void ASurvivorPlayerController::RefreshHudExperienceSource()
{
	if (Hud)
	{
		APawn* ControlledPawn = GetPawn();
		Hud->SetExperienceSource(ControlledPawn ? ControlledPawn->FindComponentByClass<USurvivorExperienceComponent>() : nullptr);
		Hud->SetWeaponSource(ControlledPawn ? ControlledPawn->FindComponentByClass<USurvivorWeaponComponent>() : nullptr);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// 레벨업 보상
// ---------------------------------------------------------------------------------------------------------------------

void ASurvivorPlayerController::BindGameplayComponents()
{
	APawn* ControlledPawn = GetPawn();
	USurvivorExperienceComponent* Experience = ControlledPawn ? ControlledPawn->FindComponentByClass<USurvivorExperienceComponent>() : nullptr;
	USurvivorWeaponComponent* Weapons = ControlledPawn ? ControlledPawn->FindComponentByClass<USurvivorWeaponComponent>() : nullptr;
	USurvivorHealthComponent* HealthComponent = ControlledPawn ? ControlledPawn->FindComponentByClass<USurvivorHealthComponent>() : nullptr;
	if (BoundExperience.Get() == Experience && BoundWeapons.Get() == Weapons && BoundHealth.Get() == HealthComponent)
	{
		return;
	}

	UnbindGameplayComponents();

	BoundExperience = Experience;
	BoundWeapons = Weapons;
	if (Experience)
	{
		Experience->OnLevelUp.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleLevelUp);
	}
	if (Weapons)
	{
		DamageDealtHandle = Weapons->OnDamageDealt.AddUObject(this, &ASurvivorPlayerController::HandleDamageDealt);
	}
	BoundHealth = HealthComponent;
	if (HealthComponent)
	{
		HealthComponent->OnDamageTaken.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleDamageTaken);
		HealthComponent->OnDeath.AddUniqueDynamic(this, &ASurvivorPlayerController::HandlePlayerDeath);
	}
}

void ASurvivorPlayerController::UnbindGameplayComponents()
{
	if (USurvivorExperienceComponent* OldExperience = BoundExperience.Get())
	{
		OldExperience->OnLevelUp.RemoveDynamic(this, &ASurvivorPlayerController::HandleLevelUp);
	}
	if (USurvivorWeaponComponent* OldWeapons = BoundWeapons.Get())
	{
		OldWeapons->OnDamageDealt.Remove(DamageDealtHandle);
	}
	if (USurvivorHealthComponent* OldHealth = BoundHealth.Get())
	{
		OldHealth->OnDamageTaken.RemoveDynamic(this, &ASurvivorPlayerController::HandleDamageTaken);
		OldHealth->OnDeath.RemoveDynamic(this, &ASurvivorPlayerController::HandlePlayerDeath);
	}
	DamageDealtHandle.Reset();
	BoundExperience.Reset();
	BoundWeapons.Reset();
	BoundHealth.Reset();
}

void ASurvivorPlayerController::HandleLevelUp(int32 NewLevel)
{
	QueueLevelUpRewards(1);
}

void ASurvivorPlayerController::QueueLevelUpRewards(int32 Count)
{
	PendingLevelUpRewards += FMath::Max(Count, 0);
}

void ASurvivorPlayerController::HandleDamageDealt(const FVector& WorldLocation, float Damage, bool bCritical)
{
	if (DamageNumbers)
	{
		DamageNumbers->AddNumber(WorldLocation, Damage, bCritical);
	}
}

bool ASurvivorPlayerController::IsRewardSelectionOpen() const
{
	return LevelUpPopup && LevelUpPopup->IsInViewport();
}

void ASurvivorPlayerController::TryShowRewardSelection()
{
	if (!IsLocalController() || IsRewardSelectionOpen() || IsChestRewardOpen() || bLoadingScreenActive || IsOptionsOpen() || !BoundWeapons.IsValid() || IsRunOver())
	{
		return;
	}

	if (bStartingWeaponPending)
	{
		ShowRewardSelection(true);
	}
	else if (PendingLevelUpRewards > 0)
	{
		ShowRewardSelection(false);
	}
}

void ASurvivorPlayerController::ShowRewardSelection(bool bStartingWeapon)
{
	USurvivorWeaponComponent* Weapons = BoundWeapons.Get();
	if (!Weapons)
	{
		return;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	if (bStartingWeapon && PreparedStartingChoices.Num() > 0)
	{
		// 로딩 화면에서 미리 뽑아 FX 를 불러 둔 후보
		CurrentChoices = MoveTemp(PreparedStartingChoices);
		PreparedStartingChoices.Reset();
	}
	else
	{
		CurrentChoices = Weapons->GenerateRewardChoices(bStartingWeapon ? Settings->StartingWeaponChoiceCount : Settings->ChoiceCount, bStartingWeapon);
	}
	if (CurrentChoices.Num() == 0)
	{
		if (bStartingWeapon)
		{
			// 고를 무기가 없음 (데이터 없음). 레벨업 보상으로 넘어간다
			UE_LOG(LogSurvivorPC, Warning, TEXT("No starting weapons to offer (weapon data missing?)."));
			bStartingWeaponPending = false;
			return;
		}
		// 슬롯이 다 찼고 전부 최대 레벨: 회복
		CurrentChoices.Add(USurvivorWeaponComponent::MakeHealChoice());
	}

	if (!LevelUpPopup)
	{
		UClass* LevelUpWidgetClass = LevelUpClass ? LevelUpClass.Get() : USurvivorLevelUpWidget::StaticClass();
		LevelUpPopup = CreateWidget<USurvivorLevelUpWidget>(this, LevelUpWidgetClass);
		if (!LevelUpPopup)
		{
			UE_LOG(LogSurvivorPC, Error, TEXT("Failed to create the level-up widget."));
			return;
		}
		LevelUpPopup->OnChoiceSelected.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleRewardSelected);
		LevelUpPopup->OnOptionsRequested.AddUniqueDynamic(this, &ASurvivorPlayerController::OpenOptions);
		LevelUpPopup->OnRerollRequested.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleRerollRequested);
		LevelUpPopup->OnBanishRequested.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleBanishRequested);
	}

	bShowingStartingChoice = bStartingWeapon;

	if (!RefreshRewardPopup(false))
	{
		// 카드를 못 만드는 위젯 (레이아웃이 다른 블루프린트 등): 멈춰 버리지 않도록 첫 번째 보상을 바로 받는다
		UE_LOG(LogSurvivorPC, Error, TEXT("Level-up widget could not show the choices. Taking the first reward automatically."));
		CloseRewardSelection();
		HandleRewardSelected(0);
		return;
	}

	if (!LevelUpPopup->IsInViewport())
	{
		LevelUpPopup->AddToViewport(50);
	}

	// 고르는 동안 게임 정지
	SetPause(true);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(LevelUpPopup->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

bool ASurvivorPlayerController::RefreshRewardPopup(bool bKeepHighlight)
{
	USurvivorWeaponComponent* Weapons = BoundWeapons.Get();
	if (!Weapons || !LevelUpPopup)
	{
		return false;
	}

	// 다시 뽑기/제외: 설정 횟수가 0 이면 버튼을 숨긴다 (-1)
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	FSurvivorLevelUpActions Actions;
	Actions.RerollsLeft = Settings->RerollCount > 0 ? Weapons->GetRerollsLeft() : INDEX_NONE;
	Actions.BanishesLeft = Settings->BanishCount > 0 ? Weapons->GetBanishesLeft() : INDEX_NONE;

	TArray<FSurvivorRewardDisplay> Displays;
	for (const FSurvivorRewardChoice& Choice : CurrentChoices)
	{
		Displays.Add(Weapons->DescribeChoice(Choice));
		Actions.Banishable.Add(Weapons->IsBanishable(Choice));
	}

	const FText Title = bShowingStartingChoice ? LOCTEXT("StartingWeaponTitle", "시작 무기 선택") : LOCTEXT("LevelUpTitle", "레벨 업!");
	FText Subtitle = FText::Format(LOCTEXT("RewardSubtitle", "하나를 고르세요 (클릭 또는 1~{0})  ·  Esc: 가진 무기/능력치 보기"), FText::AsNumber(CurrentChoices.Num()));
	if (!bShowingStartingChoice && PendingLevelUpRewards > 1)
	{
		Subtitle = FText::Format(LOCTEXT("RewardSubtitleRemaining", "{0}  ·  남은 보상 {1}개"), Subtitle, FText::AsNumber(PendingLevelUpRewards));
	}
	const bool bShown = LevelUpPopup->ShowChoices(Title, Subtitle, Displays, Actions, bKeepHighlight);

	// 고르는 동안 새 무기 후보의 FX/사운드를 비동기로 불러 둔다 (카드 아이콘을 그린 뒤에: 에디터에서는 동기 로딩이 비동기 로딩을 다 기다린다)
	Weapons->PreloadRewardAssets(CurrentChoices);
	return bShown;
}

void ASurvivorPlayerController::HandleRerollRequested()
{
	USurvivorWeaponComponent* Weapons = BoundWeapons.Get();
	if (!Weapons || CurrentChoices.Num() == 0 || Weapons->GetRerollsLeft() <= 0)
	{
		return;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const int32 Count = bShowingStartingChoice ? Settings->StartingWeaponChoiceCount : Settings->ChoiceCount;

	// 지금 카드와 다른 것으로 뽑고, 후보가 모자라면 지금 카드와 겹쳐도 채운다
	TSet<FName> ShownIds;
	for (const FSurvivorRewardChoice& Choice : CurrentChoices)
	{
		ShownIds.Add(Choice.Id);
	}
	TArray<FSurvivorRewardChoice> NewChoices = Weapons->GenerateRewardChoices(Count, bShowingStartingChoice, &ShownIds);
	if (NewChoices.Num() < Count)
	{
		TSet<FName> PickedIds;
		for (const FSurvivorRewardChoice& Choice : NewChoices)
		{
			PickedIds.Add(Choice.Id);
		}
		for (const FSurvivorRewardChoice& Extra : Weapons->GenerateRewardChoices(Count, bShowingStartingChoice, &PickedIds))
		{
			if (NewChoices.Num() >= Count)
			{
				break;
			}
			NewChoices.Add(Extra);
		}
	}
	if (NewChoices.Num() == 0)
	{
		return; // 받을 게 회복뿐: 횟수를 쓰지 않는다
	}
	if (!Weapons->ConsumeReroll())
	{
		return;
	}

	CurrentChoices = NewChoices;
	RefreshRewardPopup(true);
}

void ASurvivorPlayerController::HandleBanishRequested(int32 ChoiceIndex)
{
	USurvivorWeaponComponent* Weapons = BoundWeapons.Get();
	if (!Weapons || !CurrentChoices.IsValidIndex(ChoiceIndex))
	{
		return;
	}
	if (!Weapons->Banish(CurrentChoices[ChoiceIndex]))
	{
		return;
	}

	// 그 자리에만 새 카드 (다른 카드와 겹치지 않게. 제외한 것은 후보에서 이미 빠졌다)
	TSet<FName> OtherIds;
	for (int32 Index = 0; Index < CurrentChoices.Num(); ++Index)
	{
		if (Index != ChoiceIndex)
		{
			OtherIds.Add(CurrentChoices[Index].Id);
		}
	}
	const TArray<FSurvivorRewardChoice> Replacement = Weapons->GenerateRewardChoices(1, bShowingStartingChoice, &OtherIds);
	if (Replacement.Num() > 0)
	{
		CurrentChoices[ChoiceIndex] = Replacement[0];
	}
	else
	{
		// 더 뽑을 게 없음: 회복 카드 (이미 있으면 카드를 하나 줄인다)
		const bool bHasHeal = CurrentChoices.ContainsByPredicate([](const FSurvivorRewardChoice& Choice) { return Choice.Type == ESurvivorRewardType::Heal; });
		if (!bShowingStartingChoice && !bHasHeal)
		{
			CurrentChoices[ChoiceIndex] = USurvivorWeaponComponent::MakeHealChoice();
		}
		else
		{
			CurrentChoices.RemoveAt(ChoiceIndex);
		}
	}

	if (CurrentChoices.Num() == 0)
	{
		// 시작 무기 후보를 모두 제외함: 시작 무기 없이 레벨업 보상으로 넘어간다
		UE_LOG(LogSurvivorPC, Warning, TEXT("No starting weapons left to offer after banishing."));
		bStartingWeaponPending = false;
		if (PendingLevelUpRewards > 0)
		{
			ShowRewardSelection(false);
		}
		else
		{
			CloseRewardSelection();
		}
		return;
	}

	RefreshRewardPopup(true);
}

void ASurvivorPlayerController::HandleRewardSelected(int32 ChoiceIndex)
{
	if (!CurrentChoices.IsValidIndex(ChoiceIndex))
	{
		return;
	}

	if (USurvivorWeaponComponent* Weapons = BoundWeapons.Get())
	{
		const FSurvivorRewardChoice& Choice = CurrentChoices[ChoiceIndex];
		if (!Weapons->ApplyReward(Choice))
		{
			UE_LOG(LogSurvivorPC, Warning, TEXT("Reward %s could not be applied."), *Choice.Id.ToString());
		}
	}

	if (bShowingStartingChoice)
	{
		bStartingWeaponPending = false;
	}
	else
	{
		PendingLevelUpRewards = FMath::Max(PendingLevelUpRewards - 1, 0);
	}
	CurrentChoices.Reset();

	// 더 고를 게 있으면 창을 닫지 않고 바로 다음 선택지
	if (bStartingWeaponPending || PendingLevelUpRewards > 0)
	{
		ShowRewardSelection(bStartingWeaponPending);
	}
	else
	{
		CloseRewardSelection();
	}
}

void ASurvivorPlayerController::CloseRewardSelection()
{
	if (LevelUpPopup && LevelUpPopup->IsInViewport())
	{
		LevelUpPopup->RemoveFromParent();
	}
	bShowingStartingChoice = false;

	// 고르지 않은 후보의 FX 는 놓는다 (고른 무기는 가진 무기로 남는다)
	if (USurvivorWeaponComponent* Weapons = BoundWeapons.Get())
	{
		Weapons->PreloadRewardAssets(TArray<FSurvivorRewardChoice>());
	}

	if (!IsOptionsOpen())
	{
		SetPause(false);
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
}

bool ASurvivorPlayerController::IsChestRewardOpen() const
{
	return ChestRewardPopup && ChestRewardPopup->IsInViewport();
}

bool ASurvivorPlayerController::OpenTreasureChest(ASurvivorTreasureChest* Chest)
{
	USurvivorWeaponComponent* Weapons = BoundWeapons.Get();
	if (!IsLocalController() || !Weapons || IsRunOver() || IsChestRewardOpen())
	{
		return false;
	}

	if (!ChestRewardPopup)
	{
		UClass* ChestWidgetClass = ChestRewardClass ? ChestRewardClass.Get() : USurvivorChestRewardWidget::StaticClass();
		ChestRewardPopup = CreateWidget<USurvivorChestRewardWidget>(this, ChestWidgetClass);
		if (!ChestRewardPopup)
		{
			UE_LOG(LogSurvivorPC, Error, TEXT("Failed to create the treasure chest widget."));
			return false;
		}
		ChestRewardPopup->OnConfirmed.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleChestRewardConfirmed);
		ChestRewardPopup->OnOptionsRequested.AddUniqueDynamic(this, &ASurvivorPlayerController::OpenOptions);
	}

	// 무작위 강화를 바로 받고, 받은 것을 보여 준다
	const int32 Count = USurvivorPickupSettings::Get()->ChestRewardCount;
	const TArray<FSurvivorRewardDisplay> Rewards = Weapons->ApplyRandomUpgrades(Count);
	const FText Title = LOCTEXT("ChestTitle", "보물 상자!");
	const FText Subtitle = FText::Format(LOCTEXT("ChestSubtitle", "강화 {0}개를 얻었습니다"), FText::AsNumber(Rewards.Num()));
	if (!ChestRewardPopup->ShowRewards(Title, Subtitle, Rewards))
	{
		UE_LOG(LogSurvivorPC, Error, TEXT("Treasure chest widget could not show the rewards (they were applied)."));
		return false;
	}
	OpenedChest = Chest;

	if (!ChestRewardPopup->IsInViewport())
	{
		ChestRewardPopup->AddToViewport(55);
	}

	SetPause(true);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(ChestRewardPopup->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
	return true;
}

void ASurvivorPlayerController::HandleChestRewardConfirmed()
{
	if (IsChestRewardOpen())
	{
		ChestRewardPopup->RemoveFromParent();
	}
	if (ASurvivorTreasureChest* Chest = OpenedChest.Get())
	{
		Chest->FinishOpen();
	}
	OpenedChest.Reset();

	// 밀린 레벨업 보상이 있으면 멈춘 채로 그 창부터
	TryShowRewardSelection();
	if (IsRewardSelectionOpen() || IsOptionsOpen())
	{
		return;
	}

	SetPause(false);
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}

void ASurvivorPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// DefaultInput.ini: Options = Escape, Gamepad_Special_Right
	InputComponent->BindAction("Options", IE_Pressed, this, &ASurvivorPlayerController::HandleOptionsInput);
}

void ASurvivorPlayerController::HandleOptionsInput()
{
	// 팝업이 열려 있는 동안에는 UI 전용 입력이라 여기로 오지 않고, 팝업이 Esc를 직접 처리한다
	if (IsOptionsOpen())
	{
		CloseOptions();
	}
	else
	{
		OpenOptions();
	}
}

bool ASurvivorPlayerController::IsOptionsOpen() const
{
	return OptionsPopup && OptionsPopup->IsInViewport();
}

void ASurvivorPlayerController::OpenOptions()
{
	// 레벨업 보상 창이 떠 있으면 그 위에 연다 (닫으면 보상 창으로 돌아간다)
	if (!IsLocalController() || IsOptionsOpen() || bLoadingScreenActive || IsRunOver())
	{
		return;
	}

	if (!OptionsPopup)
	{
		UClass* OptionsWidgetClass = OptionsClass ? OptionsClass.Get() : USurvivorOptionsWidget::StaticClass();
		OptionsPopup = CreateWidget<USurvivorOptionsWidget>(this, OptionsWidgetClass);
		if (!OptionsPopup)
		{
			UE_LOG(LogSurvivorPC, Error, TEXT("Failed to create the options widget."));
			return;
		}

		OptionsPopup->SetMode(ESurvivorOptionsMode::InGamePopup);
		OptionsPopup->OnBackRequested.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleOptionsBack);
		OptionsPopup->OnReturnToTitleRequested.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleReturnToTitle);
	}

	OptionsPopup->AddToViewport(100);

	// 양옆 정보: 가진 무기/패시브 (누르면 상세 수치), 능력치
	if (!PauseInfo)
	{
		UClass* PauseInfoWidgetClass = PauseInfoClass ? PauseInfoClass.Get() : USurvivorPauseInfoWidget::StaticClass();
		PauseInfo = CreateWidget<USurvivorPauseInfoWidget>(this, PauseInfoWidgetClass);
	}
	if (PauseInfo)
	{
		APawn* ControlledPawn = GetPawn();
		PauseInfo->Refresh(BoundWeapons.Get(),
			ControlledPawn ? ControlledPawn->FindComponentByClass<USurvivorStatComponent>() : nullptr,
			BoundHealth.Get());
		OptionsPopup->SetSideContent(PauseInfo);
	}

	// 게임 일시정지 (BGM은 일시정지 중에도 계속 재생됨)
	SetPause(true);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(OptionsPopup->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void ASurvivorPlayerController::CloseOptions()
{
	if (!IsOptionsOpen())
	{
		return;
	}

	OptionsPopup->RemoveFromParent();

	if (USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get())
	{
		Settings->SaveSettings();
	}

	// 레벨업 보상 / 보물 상자 창 위에서 열었으면 그 창으로 돌아간다 (계속 일시정지)
	UUserWidget* UnderlyingPopup = IsRewardSelectionOpen() ? static_cast<UUserWidget*>(LevelUpPopup)
		: (IsChestRewardOpen() ? static_cast<UUserWidget*>(ChestRewardPopup) : nullptr);
	if (UnderlyingPopup)
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(UnderlyingPopup->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		bShowMouseCursor = true;
		return;
	}

	SetPause(false);
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}

void ASurvivorPlayerController::HandleOptionsBack()
{
	CloseOptions();
}

// ---------------------------------------------------------------------------------------------------------------------
// 피격 / 사망 / 결과 화면
// ---------------------------------------------------------------------------------------------------------------------

void ASurvivorPlayerController::HandleDamageTaken(USurvivorHealthComponent* HealthComponent, float Damage, bool bDodged, AActor* DamageInstigator)
{
	APawn* ControlledPawn = GetPawn();
	if (!DamageNumbers || !ControlledPawn)
	{
		return;
	}

	float PawnRadius = 0.f;
	float PawnHalfHeight = 0.f;
	ControlledPawn->GetSimpleCollisionCylinder(PawnRadius, PawnHalfHeight);
	DamageNumbers->AddPlayerDamage(ControlledPawn->GetActorLocation() + FVector(0.f, 0.f, PawnHalfHeight * 0.6f), Damage, bDodged);
}

float ASurvivorPlayerController::GetSurvivalTime() const
{
	if (FinalSurvivalTime >= 0.f)
	{
		return FinalSurvivalTime;
	}
	const UWorld* World = GetWorld();
	return (RunStartTime >= 0.f && World) ? FMath::Max(World->GetTimeSeconds() - RunStartTime, 0.f) : 0.f;
}

void ASurvivorPlayerController::HandlePlayerDeath(USurvivorHealthComponent* HealthComponent, AActor* Killer)
{
	if (IsRunOver())
	{
		return;
	}

	FinalSurvivalTime = GetSurvivalTime();
	bPlayerDead = true;
	PendingLevelUpRewards = 0;
	bStartingWeaponPending = false;

	if (Hud)
	{
		Hud->FreezeRunTime(FinalSurvivalTime);
	}

	UE_LOG(LogSurvivorPC, Log, TEXT("Player died after %.1f s. Result screen in %.1f s."), FinalSurvivalTime, ResultDelay);

	// 쓰러지는 모습을 잠깐 보여준 뒤 결과 화면 (게임 시간 기준 타이머)
	if (ResultDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(ResultTimerHandle, this, &ASurvivorPlayerController::ShowResultScreen, ResultDelay, false);
	}
	else
	{
		ShowResultScreen();
	}
}

void ASurvivorPlayerController::HandleStageCleared()
{
	if (IsRunOver())
	{
		return;
	}

	FinalSurvivalTime = GetSurvivalTime();
	bStageCleared = true;
	PendingLevelUpRewards = 0;
	bStartingWeaponPending = false;

	// 결과 화면이 뜨기 전에 남은 투사체/장판에 쓰러지지 않게
	if (USurvivorHealthComponent* Health = BoundHealth.Get())
	{
		Health->SetInvulnerable(true);
	}

	if (Hud)
	{
		Hud->FreezeRunTime(FinalSurvivalTime);
	}

	UE_LOG(LogSurvivorPC, Log, TEXT("Stage cleared after %.1f s. Result screen in %.1f s."), FinalSurvivalTime, ResultDelay);

	if (ResultDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(ResultTimerHandle, this, &ASurvivorPlayerController::ShowResultScreen, ResultDelay, false);
	}
	else
	{
		ShowResultScreen();
	}
}

void ASurvivorPlayerController::ShowResultScreen()
{
	if (!IsLocalController())
	{
		return;
	}

	// 혹시 열려 있는 창은 닫는다
	if (IsRewardSelectionOpen())
	{
		LevelUpPopup->RemoveFromParent();
	}
	if (IsChestRewardOpen())
	{
		ChestRewardPopup->RemoveFromParent();
	}
	if (IsOptionsOpen())
	{
		OptionsPopup->RemoveFromParent();
	}

	// 결과
	FSurvivorRunSummary Summary;
	Summary.SurvivalTime = GetSurvivalTime();
	Summary.bCleared = bStageCleared;
	if (const USurvivorExperienceComponent* Experience = BoundExperience.Get())
	{
		Summary.Level = Experience->GetPlayerLevel();
	}
	if (const USurvivorWeaponComponent* Weapons = BoundWeapons.Get())
	{
		Summary.Kills = Weapons->GetKillCount();
		Summary.DamageDealt = Weapons->GetTotalDamageDealt();

		// 무기 = 공격 무기, 패시브 = 패시브 + 버프/오라/회복 스킬 (HUD 와 같은 칸 순서)
		const USurvivorWeaponSettings* WeaponSettings = USurvivorWeaponSettings::Get();
		auto AddItems = [WeaponSettings](const TArray<FSurvivorSlotItem>& SlotItems, TArray<FSurvivorResultItem>& OutItems)
		{
			for (const FSurvivorSlotItem& SlotItem : SlotItems)
			{
				FSurvivorResultItem& Item = OutItems.AddDefaulted_GetRef();
				Item.Icon = SlotItem.Icon;
				Item.Name = SlotItem.Name;
				Item.Level = SlotItem.Level;
				Item.bMaxLevel = SlotItem.bMaxLevel;
				Item.Color = WeaponSettings->GetWeaponTypeColor(SlotItem.WeaponType);
			}
		};
		AddItems(Weapons->GetSlotItems(ESurvivorRewardType::Weapon), Summary.Weapons);
		AddItems(Weapons->GetSlotItems(ESurvivorRewardType::Passive), Summary.Passives);

		// 무기별 누적 피해 (피해 큰 순). 초당 피해는 무기를 얻은 때부터 판이 끝난 때(쓰러짐/클리어)까지로 나눈다
		const float RunEndTime = RunStartTime >= 0.f ? RunStartTime + Summary.SurvivalTime : -1.f;
		for (const FSurvivorDamageMeterEntry& Entry : Weapons->GetTotalDamageByWeapon(RunEndTime))
		{
			FSurvivorResultItem& Item = Summary.WeaponDamage.AddDefaulted_GetRef();
			Item.Icon = Entry.Icon;
			Item.Name = Entry.Name;
			Item.Level = Entry.Level;
			Item.bMaxLevel = Entry.bMaxLevel;
			Item.Color = WeaponSettings->GetWeaponTypeColor(Entry.WeaponType);
			Item.Damage = Entry.Damage;
			Item.DamagePerSecond = Entry.DamagePerSecond;
		}
	}

	if (!ResultScreen)
	{
		UClass* ResultWidgetClass = ResultClass ? ResultClass.Get() : USurvivorResultWidget::StaticClass();
		ResultScreen = CreateWidget<USurvivorResultWidget>(this, ResultWidgetClass);
		if (!ResultScreen)
		{
			UE_LOG(LogSurvivorPC, Error, TEXT("Failed to create the result widget. Returning to title."));
			HandleReturnToTitle();
			return;
		}
		ResultScreen->OnRetryRequested.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleRetryRequested);
		ResultScreen->OnTitleRequested.AddUniqueDynamic(this, &ASurvivorPlayerController::HandleReturnToTitle);
	}

	ResultScreen->ShowSummary(Summary);
	if (!ResultScreen->IsInViewport())
	{
		ResultScreen->AddToViewport(60);
	}

	SetPause(true);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(ResultScreen->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void ASurvivorPlayerController::HandleRetryRequested()
{
	if (bRetryPending)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 지금 맵 (PIE 접두사 제거) + 같은 게임 모드로 다시 연다
	RetryMapName = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	RetryOptions.Reset();
	if (const AGameModeBase* GameMode = World->GetAuthGameMode())
	{
		RetryOptions = FString::Printf(TEXT("game=%s"), *GameMode->GetClass()->GetPathName());
	}

	if (ResultScreen)
	{
		ResultScreen->RemoveFromParent();
	}

	// 로딩 화면을 먼저 그린다 (타이틀에서 게임을 시작할 때와 같음)
	UClass* LoadingWidgetClass = LoadingClass ? LoadingClass.Get() : USurvivorLoadingWidget::StaticClass();
	LoadingScreen = CreateWidget<USurvivorLoadingWidget>(this, LoadingWidgetClass); // UPROPERTY 로 잡아 둬서 맵이 바뀔 때까지 남는다
	if (LoadingScreen)
	{
		LoadingScreen->ApplyScreenForMap(RetryMapName);
		LoadingScreen->SetProgress(0.1f, true);
		LoadingScreen->AddToViewport(1000);
	}
	bShowMouseCursor = false;

	UE_LOG(LogSurvivorPC, Log, TEXT("Retry: reopening %s (%s)"), *RetryMapName, *RetryOptions);
	bRetryPending = true;
	RetryCountdown = FMath::Max(USurvivorLoadingSettings::Get()->TitleTransitionDelay, 0.05f);
}

void ASurvivorPlayerController::OpenRetryMap()
{
	if (USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get())
	{
		Settings->SaveSettings();
	}
	SetPause(false);
	UGameplayStatics::OpenLevel(this, FName(*RetryMapName), true, RetryOptions);
}

void ASurvivorPlayerController::HandleReturnToTitle()
{
	if (USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get())
	{
		Settings->SaveSettings();
	}
	SetPause(false);

	// 타이틀 = 프로젝트 기본 맵 (DefaultEngine.ini GameDefaultMap, 게임 모드는 TitleGameMode)
	const FString TitleMap = UGameMapsSettings::GetGameDefaultMap();
	UE_LOG(LogSurvivorPC, Log, TEXT("Returning to title: %s"), *TitleMap);
	UGameplayStatics::OpenLevel(this, FName(*TitleMap));
}

#undef LOCTEXT_NAMESPACE
