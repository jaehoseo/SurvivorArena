// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorGameMode.h"

#include "Audio/SurvivorBgmSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Monster/SurvivorMonsterSpawner.h"
#include "SurvivorCharacter.h"
#include "SurvivorPlayerController.h"

ASurvivorGameMode::ASurvivorGameMode()
{
	DefaultPawnClass = ASurvivorCharacter::StaticClass();
	PlayerControllerClass = ASurvivorPlayerController::StaticClass();
	MonsterSpawnerClass = ASurvivorMonsterSpawner::StaticClass();
}

void ASurvivorGameMode::BeginPlay()
{
	Super::BeginPlay();

	// 현재 맵에 해당하는 스테이지의 일반 BGM 재생 (곡은 프로젝트 세팅 > 게임 > Survivor BGM)
	if (USurvivorBgmSubsystem* Bgm = USurvivorBgmSubsystem::Get(this))
	{
		Bgm->StartStage();
	}

	// 몬스터 스포너: 플레이어가 땅에 내려서면 주기적으로 주변에 몬스터를 스폰한다
	if (MonsterSpawnerClass)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<ASurvivorMonsterSpawner>(MonsterSpawnerClass, FTransform::Identity, SpawnParams);
	}
}

void ASurvivorGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!bUseConfiguredSpawn || !NewPlayer || NewPlayer->IsPendingKillPending())
	{
		Super::RestartPlayer(NewPlayer);
		return;
	}

	const FRotator SpawnRotation(0.f, SpawnYaw, 0.f);
	const FVector SpawnPoint = SpawnLocation + FVector(0.f, 0.f, SpawnHeightOffset);
	RestartPlayerAtTransform(NewPlayer, FTransform(SpawnRotation, SpawnPoint));
}
