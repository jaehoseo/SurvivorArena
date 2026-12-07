// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorCharacterSelection.h"

#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

USurvivorCharacterSelection* USurvivorCharacterSelection::Get(const UObject* WorldContextObject)
{
	UGameInstance* GameInstance = WorldContextObject ? UGameplayStatics::GetGameInstance(WorldContextObject) : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<USurvivorCharacterSelection>() : nullptr;
}

void USurvivorCharacterSelection::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 클래스 기본값은 실행할 때 한 번만 읽히므로 (PIE 를 여러 번 돌려도) 저장된 마지막 선택을 다시 읽는다
	LoadConfig();
}

void USurvivorCharacterSelection::SelectCharacter(FName CharacterId)
{
	SelectedCharacterId = CharacterId;
	if (!CharacterId.IsNone() && LastCharacterId != CharacterId)
	{
		LastCharacterId = CharacterId;
		SaveConfig();
	}
}
