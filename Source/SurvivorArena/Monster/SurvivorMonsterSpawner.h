// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Actor.h"
#include "Monster/SurvivorMonsterSettings.h"
#include "SurvivorMonsterSpawner.generated.h"

class APawn;
class ASurvivorBossSanctuary;
class ASurvivorMonster;
struct FSurvivorMonsterDefinition;
struct FSurvivorMonsterScale;

/** 스폰 지점 검사에서 떨어진 이유별 횟수 (로그/디버그용) */
struct FSurvivorSpawnRejectStats
{
	int32 NoGround = 0;      // 아래에 막히는 바닥이 없음 (타일 미로드, 맵 밖)
	int32 Steep = 0;         // 경사가 너무 급함
	int32 NotLandscape = 0;  // 지형이 아닌 물체 위 (지붕, 바위 등)
	int32 HeightDiff = 0;    // 플레이어와 높이 차가 너무 큼
	int32 Underwater = 0;    // 물 아래
	int32 Blocked = 0;       // 캡슐이 들어갈 자리가 없음 (다른 몬스터, 벽 등)

	int32 Total() const { return NoGround + Steep + NotLandscape + HeightDiff + Underwater + Blocked; }
	FString ToString() const;
};

/**
 * 플레이어 주변에 몬스터를 주기적으로 스폰한다. ASurvivorGameMode 가 게임 시작 시 하나 만든다.
 * 설정: [프로젝트 세팅 > 게임 > Survivor Monsters] (USurvivorMonsterSettings)
 * - 시간(로딩이 끝난 뒤 버틴 시간, ASurvivorPlayerController::GetSurvivalTime)에 따라 DifficultyCurve 로 웨이브 간격/수/최대 수와
 *   새로 나오는 몬스터의 체력/피해/속도/경험치가 오른다. 몬스터 종류는 SpawnStartMinute 가 지나고
 *   보스가 SpawnAfterBossWaves 번 등장한 뒤부터 섞여 나온다 (보스 단계별 출현).
 * - BossWaves 시각마다 보스를 하나 부른다 (앞 보스가 살아 있으면 잡을 때까지 미룬다). SanctuaryLeadTime 초 전에 멀리 성소
 *   (ASurvivorBossSanctuary)가 나타나고 보스는 그 앞에서 나온다 (bUseBossSanctuary). 보스 BGM 으로 바꾸고,
 *   보스를 잡으면 스테이지 BGM 으로 돌아오고 그 자리에 보물 상자(ASurvivorTreasureChest)가 나온다.
 *   bEndsStage 보스를 잡으면 (상자 없이) 스폰을 멈추고 몬스터를 치운 뒤 스테이지 클리어를 알린다.
 *
 * 콘솔 (PIE/게임 중 ` 키):
 *   Survivor.Spawn.Wave [수] [몬스터Id]  - 지금 바로 스폰 (기본: 웨이브 1회 분량, 무작위 몬스터)
 *   Survivor.Spawn.Toggle [0|1]          - 주기적 스폰 끄기/켜기
 *   Survivor.Spawn.Clear                 - 살아 있는 몬스터 모두 제거
 *   Survivor.Spawn.Status                - 상태 출력
 *   Survivor.Spawn.Debug 1               - 스폰 지점을 화면에 표시
 *   Survivor.Boss                        - 다음 보스를 지금 부르기 (테스트용)
 */
UCLASS(NotPlaceable, Transient)
class SURVIVORARENA_API ASurvivorMonsterSpawner : public AActor
{
	GENERATED_BODY()

public:
	ASurvivorMonsterSpawner();

	/** 현재 월드의 스포너 (없으면 nullptr) */
	static ASurvivorMonsterSpawner* Find(const UObject* WorldContextObject);

	virtual void Tick(float DeltaSeconds) override;

	/**
	 * 플레이어 주변 무작위 지점에 몬스터를 Count 마리 스폰한다 (최대 수 제한 적용).
	 * @param MonsterId None 이면 가중치로 무작위 선택
	 * @return 실제로 스폰한 수
	 */
	int32 SpawnMonsters(int32 Count, FName MonsterId = NAME_None);

	/** 웨이브 1회 분량 스폰 */
	int32 SpawnWave();

	void SetSpawningEnabled(bool bEnabled);
	bool IsSpawningEnabled() const { return bSpawningEnabled; }

	/** 살아 있는 몬스터를 모두 제거 */
	void ClearMonsters();

	int32 GetAliveCount() const;

	/** 로딩이 끝난 뒤 버틴 시간 (초, 일시정지 제외) */
	float GetRunTime() const;

	/** 지금 시각의 난이도 */
	const FSurvivorDifficultyKey& GetCurrentDifficulty() const { return CurrentDifficulty; }

	/** 살아 있는 보스 (없으면 nullptr) */
	ASurvivorMonster* GetCurrentBoss() const;
	FText GetCurrentBossName() const;

	/** 다음 보스가 나올 시각 (초, 없으면 음수) */
	float GetNextBossTime() const;

	/** 다음 보스를 지금 부른다 (테스트용). 부르면 true */
	bool SpawnNextBossNow();

	/**
	 * 화면 가장자리 방향 표시용 위치: 살아 있는 보스, 없으면 깨어난 성소. 둘 다 없으면 false.
	 * bOutIsBoss = 보스 위치
	 */
	bool GetBossMarker(FVector& OutLocation, bool& bOutIsBoss) const;

	bool IsStageCleared() const { return bStageCleared; }

	/** 몬스터 에셋(메시/머티리얼/애니메이션/공격 FX)을 아직 미리 불러오는 중인지 (로딩 화면이 기다린다. 끝나기 전에 스폰하면 그 자리에서 기다린다) */
	bool IsPreloadingAssets() const { return PreloadHandle.IsValid() && PreloadHandle->IsLoadingInProgress(); }

	/** 상태 한 줄 요약 (콘솔 출력용) */
	FString GetStatusString() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 스폰할 몬스터 클래스 (블루프린트 자식으로 바꿀 수 있음) */
	UPROPERTY(EditDefaultsOnly, Category = "Spawn")
	TSubclassOf<ASurvivorMonster> MonsterClass;

private:
	APawn* GetPlayerPawn() const;
	bool IsPlayerReady(const APawn* PlayerPawn) const;

	/** 지금 시간에 나올 수 있는 몬스터 중 가중치로 하나 */
	const FSurvivorMonsterDefinition* PickRandomDefinition() const;
	bool FindSpawnLocation(const FSurvivorMonsterDefinition& Definition, const APawn* PlayerPawn, float MinDistance, float MaxDistance,
		bool bRequireLandscape, FVector& OutLocation, FSurvivorSpawnRejectStats& Stats) const;

	/**
	 * (CandidateX, CandidateY) 가 Definition 캡슐이 설 수 있는 자리인지 (바닥/경사/높이 차/지형/물/공간).
	 * 되면 OutLocation = 캡슐 중심, OutGroundZ = 바닥 높이
	 */
	bool TestSpawnPoint(const FSurvivorMonsterDefinition& Definition, const APawn* PlayerPawn, float CandidateX, float CandidateY,
		bool bRequireLandscape, FVector& OutLocation, FSurvivorSpawnRejectStats& Stats, float* OutGroundZ = nullptr) const;
	ASurvivorMonster* SpawnMonsterAt(const FSurvivorMonsterDefinition& Definition, const FVector& Location, APawn* PlayerPawn, const FSurvivorMonsterScale& Scale);

	/** 보스 일정 확인 / 보스가 죽었는지 확인 */
	void TickBoss(APawn* PlayerPawn);
	bool SpawnBoss(int32 WaveIndex, APawn* PlayerPawn);
	/** BossLocation = 쓰러진 보스 자리 (스테이지를 끝내지 않는 보스면 보물 상자를 놓는다) */
	void HandleBossDefeated(int32 WaveIndex, const FVector& BossLocation);

	/** 보스 성소: 맵에 배치한 성소 중 거리가 맞는 것, 없으면 SanctuaryMinDistance~MaxDistance 에 새로 세우고 깨운다 */
	bool PlaceSanctuary(int32 WaveIndex, APawn* PlayerPawn);
	/** 성소의 플레이어 쪽에서 보스 자리 찾기. OutFeet = 보스 발밑 */
	bool FindBossLocationAtSanctuary(const FSurvivorMonsterDefinition& Definition, const APawn* PlayerPawn, FVector& OutLocation, FVector& OutFeet,
		FSurvivorSpawnRejectStats& Stats) const;
	/** 성소를 더 쓰지 않는다 (스포너가 세운 것은 잠시 뒤 사라짐) */
	void DismissSanctuary();

	void PreloadMonsterAssets();
	void WaitForPreload();
	void PruneDeadMonsters();

	TArray<TWeakObjectPtr<ASurvivorMonster>> AliveMonsters;

	FStreamableManager StreamableManager;
	TSharedPtr<FStreamableHandle> PreloadHandle;

	/** 스폰에 쓸 수 있는 몬스터 (설정의 Monsters 인덱스) 와 가중치 합 */
	TArray<int32> SpawnableIndices;
	float TotalSpawnWeight = 0.f;

	FName CollisionProfile;
	bool bSpawningEnabled = true;
	bool bPlayerWasReady = false;
	float TimeUntilNextWave = 0.f;

	/** 스폰 지점을 하나도 못 찾은 웨이브가 연속으로 몇 번인지 (경고용) */
	int32 ConsecutiveEmptyWaves = 0;
	bool bWarnedEmptyWaves = false;

	FSurvivorDifficultyKey CurrentDifficulty;

	// --- 보스 ---
	TWeakObjectPtr<ASurvivorMonster> CurrentBoss;
	/** 지금 보스의 BossWaves 인덱스 (-1 = 없음) */
	int32 CurrentBossWave = -1;
	/** 다음에 부를 BossWaves 인덱스 (= 지금까지 나온 보스 수. 몬스터 출현 단계 SpawnAfterBossWaves 와 비교한다) */
	int32 NextBossWave = 0;
	/** 보스 자리를 못 찾았을 때 다시 해 볼 시각 */
	float NextBossAttemptTime = 0.f;

	/** 다음(또는 지금) 보스의 성소 */
	TWeakObjectPtr<ASurvivorBossSanctuary> Sanctuary;
	/** 성소 자리를 못 찾았을 때 다시 해 볼 시각 */
	float NextSanctuaryAttemptTime = 0.f;
	bool bStageCleared = false;
};
