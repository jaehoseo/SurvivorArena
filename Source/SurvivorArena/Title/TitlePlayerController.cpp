// Fill out your copyright notice in the Description page of Project Settings.

#include "TitlePlayerController.h"

#include "Engine/Engine.h"
#include "Art/SurvivorArtStyle.h"
#include "Engine/World.h"
#include "Game/SurvivorCharacterSelection.h"
#include "Game/SurvivorGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "Options/SurvivorGameUserSettings.h"
#include "TimerManager.h"
#include "UI/SurvivorCharacterSelectWidget.h"
#include "UI/SurvivorLoadingSettings.h"
#include "UI/SurvivorLoadingWidget.h"
#include "UI/SurvivorOptionsWidget.h"
#include "UI/TitleMenuWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogTitle, Log, All);

ATitlePlayerController::ATitlePlayerController()
{
	TitleMenuClass = UTitleMenuWidget::StaticClass();
	OptionsClass = USurvivorOptionsWidget::StaticClass();
	CharacterSelectClass = USurvivorCharacterSelectWidget::StaticClass();
	LoadingClass = USurvivorLoadingWidget::StaticClass();
	GameMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Art/LowPoly/Maps/ForestClearing.ForestClearing")));
	GameModeForGameMap = ASurvivorGameMode::StaticClass();
	bShowMouseCursor = true;
}

void ATitlePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	// 저장된 볼륨/품질 적용 (게임 실행 후 처음 만나는 화면)
	if (USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get())
	{
		Settings->ApplyRuntimeSettings();
	}

	UClass* MenuClass = TitleMenuClass.Get();
	if (!MenuClass)
	{
		MenuClass = UTitleMenuWidget::StaticClass();
	}

	TitleMenu = CreateWidget<UTitleMenuWidget>(this, MenuClass);
	if (!TitleMenu)
	{
		UE_LOG(LogTitle, Error, TEXT("Failed to create the title menu widget."));
		return;
	}

	TitleMenu->OnStartGameRequested.AddUniqueDynamic(this, &ATitlePlayerController::HandleStartGame);
	TitleMenu->OnOptionsRequested.AddUniqueDynamic(this, &ATitlePlayerController::HandleOpenOptions);
	TitleMenu->OnQuitRequested.AddUniqueDynamic(this, &ATitlePlayerController::HandleQuitGame);
	TitleMenu->AddToViewport();

	FocusTitleMenu();
}

void ATitlePlayerController::FocusTitleMenu()
{
	// UI 전용 입력: 마우스 커서 표시, 키보드/게임패드 포커스는 '게임 시작' 버튼부터
	FInputModeUIOnly InputMode;
	if (TitleMenu)
	{
		InputMode.SetWidgetToFocus(TitleMenu->GetInitialFocusWidget());
	}
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

bool ATitlePlayerController::CheckGameMap() const
{
	const FString MapPackageName = GameMap.GetLongPackageName();
	if (GameMap.IsNull() || !FPackageName::DoesPackageExist(MapPackageName))
	{
		UE_LOG(LogTitle, Warning, TEXT("Start Game pressed, but the game map '%s' does not exist in this project."), *MapPackageName);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Yellow,
				FString::Printf(TEXT("게임 맵이 프로젝트에 없습니다: %s (Tools/ArtImport 의 맵 생성 스크립트를 실행하세요)"), *MapPackageName));
		}
		return false;
	}
	return true;
}

void ATitlePlayerController::HandleStartGame()
{
	if (bStartingGame)
	{
		return; // 이미 맵을 여는 중
	}

	// 아트 스타일은 타이틀 옵션에서 바뀔 수 있다: 스타일이 바꾼 기본값(게임 맵 등)을 다시 가져온다
	if (const ATitlePlayerController* Defaults = GetClass()->GetDefaultObject<ATitlePlayerController>())
	{
		GameMap = Defaults->GameMap;
		GameModeForGameMap = Defaults->GameModeForGameMap;
	}
	if (!CheckGameMap())
	{
		return; // 맵이 없음
	}

	const ESurvivorArtStyle CurrentStyle = USurvivorArtStyleSubsystem::GetAppliedStyle();
	if (CharacterSelectScreen && CharacterSelectStyle != CurrentStyle)
	{
		CharacterSelectScreen->RemoveFromParent();
		CharacterSelectScreen = nullptr;
	}

	if (!CharacterSelectScreen)
	{
		CharacterSelectStyle = CurrentStyle;
		UClass* SelectWidgetClass = CharacterSelectClass ? CharacterSelectClass.Get() : USurvivorCharacterSelectWidget::StaticClass();
		CharacterSelectScreen = CreateWidget<USurvivorCharacterSelectWidget>(this, SelectWidgetClass);
		if (!CharacterSelectScreen)
		{
			// 선택 화면을 못 만들면 기본 캐릭터로 바로 시작
			UE_LOG(LogTitle, Error, TEXT("Failed to create the character select widget. Starting with the default character."));
			StartLoadingGameMap();
			return;
		}

		CharacterSelectScreen->OnCharacterConfirmed.AddUniqueDynamic(this, &ATitlePlayerController::HandleCharacterConfirmed);
		CharacterSelectScreen->OnBackRequested.AddUniqueDynamic(this, &ATitlePlayerController::HandleCharacterSelectBack);

		// 지난번에 고른 캐릭터를 미리 골라 둔다
		if (const USurvivorCharacterSelection* Selection = USurvivorCharacterSelection::Get(this))
		{
			CharacterSelectScreen->SetSelectedCharacter(Selection->HasSelection() ? Selection->GetSelectedCharacterId() : Selection->GetLastCharacterId());
		}
	}

	if (CharacterSelectScreen->IsInViewport())
	{
		return;
	}

	// 캐릭터 선택은 별도 화면: 타이틀 메뉴를 숨긴다
	if (TitleMenu)
	{
		TitleMenuVisibility = TitleMenu->GetVisibility();
		TitleMenu->SetVisibility(ESlateVisibility::Collapsed);
	}
	CharacterSelectScreen->AddToViewport(10);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(CharacterSelectScreen->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void ATitlePlayerController::HandleCharacterConfirmed(FName CharacterId)
{
	if (bStartingGame)
	{
		return;
	}

	if (USurvivorCharacterSelection* Selection = USurvivorCharacterSelection::Get(this))
	{
		Selection->SelectCharacter(CharacterId);
	}
	UE_LOG(LogTitle, Log, TEXT("Character selected: %s"), *CharacterId.ToString());

	StartLoadingGameMap();
}

void ATitlePlayerController::HandleCharacterSelectBack()
{
	if (bStartingGame)
	{
		return;
	}

	if (CharacterSelectScreen)
	{
		CharacterSelectScreen->RemoveFromParent();
	}
	if (TitleMenu)
	{
		TitleMenu->SetVisibility(TitleMenuVisibility);
	}
	FocusTitleMenu();
}

void ATitlePlayerController::StartLoadingGameMap()
{
	if (bStartingGame || !CheckGameMap())
	{
		return;
	}

	const FString MapPackageName = GameMap.GetLongPackageName();
	FString Options;
	if (!GameModeForGameMap.IsNull())
	{
		Options = FString::Printf(TEXT("game=%s"), *GameModeForGameMap.ToSoftObjectPath().ToString());
	}

	UE_LOG(LogTitle, Log, TEXT("Opening game map %s (%s)"), *MapPackageName, *Options);

	bStartingGame = true;
	PendingMapOptions = Options;

	// 1) 로딩 화면을 먼저 띄운다 (메뉴/옵션/캐릭터 선택은 숨김, 입력 막음)
	if (TitleMenu)
	{
		TitleMenu->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (OptionsScreen)
	{
		OptionsScreen->RemoveFromParent();
	}
	if (CharacterSelectScreen)
	{
		CharacterSelectScreen->RemoveFromParent();
	}

	UClass* LoadingWidgetClass = LoadingClass ? LoadingClass.Get() : USurvivorLoadingWidget::StaticClass();
	LoadingScreen = CreateWidget<USurvivorLoadingWidget>(this, LoadingWidgetClass);
	if (LoadingScreen)
	{
		LoadingScreen->ApplyScreenForMap(MapPackageName);
		LoadingScreen->SetProgress(0.1f); // 맵을 여는 동안 멈춰 보일 값 (인게임 로딩 화면이 여기서 이어 받는다)
		LoadingScreen->AddToViewport(1000);
	}

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = false;

	// 2) 로딩 화면이 화면에 그려질 시간을 준 뒤 맵을 연다.
	//    맵을 여는 동안(동기 로드)은 화면이 마지막 프레임에서 멈추므로 로딩 화면이 계속 보인다.
	const float Delay = USurvivorLoadingSettings::Get()->TitleTransitionDelay;
	if (Delay > 0.f)
	{
		GetWorldTimerManager().SetTimer(OpenMapTimerHandle, this, &ATitlePlayerController::OpenGameMap, Delay, false);
	}
	else
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &ATitlePlayerController::OpenGameMap);
	}
}

void ATitlePlayerController::OpenGameMap()
{
	if (LoadingScreen)
	{
		LoadingScreen->SetProgress(0.1f, true);
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, GameMap, true, PendingMapOptions);
}

void ATitlePlayerController::HandleOpenOptions()
{
	if (!OptionsScreen)
	{
		UClass* OptionsWidgetClass = OptionsClass ? OptionsClass.Get() : USurvivorOptionsWidget::StaticClass();
		OptionsScreen = CreateWidget<USurvivorOptionsWidget>(this, OptionsWidgetClass);
		if (!OptionsScreen)
		{
			UE_LOG(LogTitle, Error, TEXT("Failed to create the options widget."));
			return;
		}

		OptionsScreen->SetMode(ESurvivorOptionsMode::TitleScreen);
		OptionsScreen->OnBackRequested.AddUniqueDynamic(this, &ATitlePlayerController::HandleCloseOptions);
	}

	if (OptionsScreen->IsInViewport())
	{
		return;
	}

	// 옵션은 별도 화면: 타이틀 메뉴를 숨기고 옵션 화면을 띄운다
	if (TitleMenu)
	{
		TitleMenuVisibility = TitleMenu->GetVisibility();
		TitleMenu->SetVisibility(ESlateVisibility::Collapsed);
	}
	OptionsScreen->AddToViewport(10);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(OptionsScreen->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void ATitlePlayerController::HandleCloseOptions()
{
	if (OptionsScreen)
	{
		OptionsScreen->RemoveFromParent();
	}

	if (USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get())
	{
		Settings->SaveSettings();
	}

	if (TitleMenu)
	{
		TitleMenu->SetVisibility(TitleMenuVisibility);
	}
	FocusTitleMenu();
}

void ATitlePlayerController::HandleQuitGame()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}
