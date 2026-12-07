// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Art/SurvivorArtStyleTypes.h"
#include "Components/SlateWrapperTypes.h"
#include "GameFramework/PlayerController.h"
#include "TitlePlayerController.generated.h"

class AGameModeBase;
class USurvivorCharacterSelectWidget;
class USurvivorLoadingWidget;
class USurvivorOptionsWidget;
class UTitleMenuWidget;

/**
 * 타이틀 화면 플레이어 컨트롤러.
 * 타이틀 메뉴를 띄우고 버튼 이벤트(게임 시작 / 옵션 / 나가기)를 처리한다.
 * 게임 시작: 캐릭터 선택 화면(USurvivorCharacterSelectWidget)을 띄우고, [시작]을 누르면 고른 캐릭터를
 * USurvivorCharacterSelection 에 넣은 뒤 게임 맵을 연다. [뒤로]는 타이틀 메뉴로.
 * 옵션은 타이틀 메뉴를 숨기고 별도 화면(USurvivorOptionsWidget, TitleScreen 모드)으로 띄운다.
 * 맵 열기: 로딩 화면(USurvivorLoadingWidget)을 먼저 그린 뒤 맵을 연다. 맵을 여는 동안 화면이 멈추므로 로딩 화면이 그대로 보인다.
 */
UCLASS(Config = Game)
class SURVIVORARENA_API ATitlePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATitlePlayerController();

protected:
	virtual void BeginPlay() override;

	/**
	 * '게임 시작' 시 열 맵. 기본값: 로우폴리 숲속 공터 (/Game/Art/LowPoly/Maps/ForestClearing, Tools/ArtImport/lowpoly_map.py 가 만든다). 아트 스타일 파일이 바꾼다
	 * DefaultGame.ini 의 [/Script/SurvivorArena.TitlePlayerController] 섹션에서 바꿀 수 있다.
	 */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Title")
	TSoftObjectPtr<UWorld> GameMap;

	/**
	 * GameMap을 열 때 사용할 게임 모드 (URL의 ?game= 옵션으로 전달).
	 * 맵의 WorldSettings에 지정된 게임 모드보다 우선한다.
	 */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Title")
	TSoftClassPtr<AGameModeBase> GameModeForGameMap;

	/** 띄울 메뉴 위젯 클래스. UTitleMenuWidget을 부모로 한 위젯 블루프린트로 교체 가능 */
	UPROPERTY(EditDefaultsOnly, Category = "Title")
	TSubclassOf<UTitleMenuWidget> TitleMenuClass;

	/** 옵션 화면 위젯 클래스 */
	UPROPERTY(EditDefaultsOnly, Category = "Title")
	TSubclassOf<USurvivorOptionsWidget> OptionsClass;

	/** 캐릭터 선택 화면 위젯 클래스 */
	UPROPERTY(EditDefaultsOnly, Category = "Title")
	TSubclassOf<USurvivorCharacterSelectWidget> CharacterSelectClass;

	/** 게임 시작 시 띄울 로딩 화면 (인게임 로딩 화면과 같은 클래스) */
	UPROPERTY(EditDefaultsOnly, Category = "Title")
	TSubclassOf<USurvivorLoadingWidget> LoadingClass;

	UFUNCTION()
	void HandleStartGame();

	UFUNCTION()
	void HandleOpenOptions();

	UFUNCTION()
	void HandleQuitGame();

	UFUNCTION()
	void HandleCloseOptions();

	/** 캐릭터 선택 화면의 [시작] */
	UFUNCTION()
	void HandleCharacterConfirmed(FName CharacterId);

	/** 캐릭터 선택 화면의 [뒤로] */
	UFUNCTION()
	void HandleCharacterSelectBack();

private:
	/** 타이틀 메뉴에 UI 입력 포커스를 준다 */
	void FocusTitleMenu();

	/** GameMap 이 프로젝트에 있는지 (없으면 경고를 띄우고 false) */
	bool CheckGameMap() const;

	/** 로딩 화면을 띄우고 잠시 뒤 OpenGameMap */
	void StartLoadingGameMap();

	/** 로딩 화면이 그려진 뒤 실제로 맵을 연다 */
	void OpenGameMap();

	UPROPERTY(Transient)
	UTitleMenuWidget* TitleMenu = nullptr;

	UPROPERTY(Transient)
	USurvivorOptionsWidget* OptionsScreen = nullptr;

	UPROPERTY(Transient)
	USurvivorCharacterSelectWidget* CharacterSelectScreen = nullptr;

	UPROPERTY(Transient)
	USurvivorLoadingWidget* LoadingScreen = nullptr;

	/** OpenGameMap 에서 쓸 URL 옵션 (?game=...) */
	FString PendingMapOptions;

	FTimerHandle OpenMapTimerHandle;
	bool bStartingGame = false;

	ESlateVisibility TitleMenuVisibility = ESlateVisibility::SelfHitTestInvisible;

	/** CharacterSelectScreen 을 만들 때의 아트 스타일 (타이틀 옵션에서 바뀌면 다시 만든다: 초상화/아이콘이 스타일마다 다르다) */
	ESurvivorArtStyle CharacterSelectStyle = ESurvivorArtStyle::Realistic;
};
