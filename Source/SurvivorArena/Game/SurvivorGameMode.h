// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SurvivorGameMode.generated.h"

class ASurvivorMonsterSpawner;

/**
 * 인게임(서바이버) 게임 모드.
 * 맵의 PlayerStart 대신 설정된 위치에서 플레이어를 생성한다.
 * 기본값은 원점 (로우폴리/사실적 맵 모두 가운데가 시작점). 아트 스타일 파일이 맵마다 바꿀 수 있다.
 * DefaultGame.ini 의 [/Script/SurvivorArena.SurvivorGameMode] 섹션에서 바꿀 수 있다.
 * 시작하면 현재 맵의 스테이지 BGM을 틀고 (USurvivorBgmSubsystem), 몬스터 스포너를 만든다 (ASurvivorMonsterSpawner).
 */
UCLASS(Config = Game)
class SURVIVORARENA_API ASurvivorGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASurvivorGameMode();

	virtual void RestartPlayer(AController* NewPlayer) override;

protected:
	virtual void BeginPlay() override;

	/** false면 엔진 기본 동작(맵의 PlayerStart)을 사용 */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Spawn")
	bool bUseConfiguredSpawn = true;

	/** 생성 위치(지면 기준, 월드 좌표) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Spawn")
	FVector SpawnLocation = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, Config, Category = "Spawn")
	float SpawnYaw = 0.f;

	/** 지면보다 이만큼 위에서 생성. 캐릭터가 바닥을 찾으면 내려앉는다. */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Spawn")
	float SpawnHeightOffset = 150.f;

	/** 플레이어 주변에 몬스터를 스폰하는 액터 (설정: 프로젝트 세팅 > 게임 > Survivor Monsters). 비우면 몬스터를 스폰하지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "Monster")
	TSubclassOf<ASurvivorMonsterSpawner> MonsterSpawnerClass;
};
