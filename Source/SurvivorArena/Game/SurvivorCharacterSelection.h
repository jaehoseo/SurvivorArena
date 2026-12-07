// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SurvivorCharacterSelection.generated.h"

/**
 * 타이틀의 캐릭터 선택 화면에서 고른 캐릭터를 게임 맵까지 들고 간다 (게임 인스턴스는 맵을 열어도 그대로다).
 * - ASurvivorCharacter 가 스폰될 때 이 값을 읽어 모델/스탯/시작 무기를 정한다. 고른 적이 없으면 ini 의 CharacterId
 * - 마지막으로 고른 캐릭터는 GameUserSettings.ini 에 저장돼 다음 실행 때 선택 화면에서 미리 골라져 있다
 */
UCLASS(Config = GameUserSettings)
class SURVIVORARENA_API USurvivorCharacterSelection : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static USurvivorCharacterSelection* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 이번 판에 쓸 캐릭터 (아직 안 골랐으면 None) */
	FName GetSelectedCharacterId() const { return SelectedCharacterId; }
	bool HasSelection() const { return !SelectedCharacterId.IsNone(); }

	/** 고른 캐릭터를 정하고 마지막 선택으로 저장한다 */
	void SelectCharacter(FName CharacterId);

	/** 지난번에 고른 캐릭터 (선택 화면의 처음 선택). 없으면 None */
	FName GetLastCharacterId() const { return LastCharacterId; }

private:
	FName SelectedCharacterId;

	UPROPERTY(Config)
	FName LastCharacterId;
};
