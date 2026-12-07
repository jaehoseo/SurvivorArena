// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorMonsterSpawner.h"

#include "Audio/SurvivorBgmSubsystem.h"
#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/SurvivorPlayerController.h"
#include "Pickups/SurvivorTreasureChest.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMesh.h"
#include "LandscapeProxy.h"
#include "Monster/SurvivorBossSanctuary.h"
#include "Monster/SurvivorMonster.h"
#include "Monster/SurvivorMonsterSettings.h"
#include "Sound/SoundBase.h"
#include "Stats/SurvivorHealthComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorSpawn, Log, All);

namespace SurvivorSpawnPrivate
{
	TAutoConsoleVariable<int32> CVarSpawnDebug(
		TEXT("Survivor.Spawn.Debug"),
		0,
		TEXT("1 이면 몬스터 스폰 지점을 몇 초 동안 화면에 표시 (초록 캡슐 = 스폰, 빨간 점 = 탈락한 후보)"));

	const float DebugDrawSeconds = 3.f;

	/** 스폰 지점을 하나도 못 찾은 웨이브가 이만큼 이어지면 경고 */
	const int32 EmptyWaveWarningCount = 3;

	/** 보스 자리를 못 찾았을 때 다시 해 보는 간격 (초) */
	const float BossRetryInterval = 1.f;

	/** 보스 자리 찾기 시도 수 = 몬스터 한 마리 시도 수 × 이 값 */
	const int32 BossAttemptMultiplier = 4;

	ASurvivorMonsterSpawner* FindSpawnerOrLog(UWorld* World)
	{
		ASurvivorMonsterSpawner* Spawner = ASurvivorMonsterSpawner::Find(World);
		if (!Spawner)
		{
			UE_LOG(LogSurvivorSpawn, Warning, TEXT("몬스터 스포너가 없습니다. (SurvivorGameMode 로 게임을 시작한 상태에서만 사용할 수 있습니다)"));
		}
		return Spawner;
	}

	void HandleWaveCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (ASurvivorMonsterSpawner* Spawner = FindSpawnerOrLog(World))
		{
			const int32 Count = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : Spawner->GetCurrentDifficulty().MonstersPerWave;
			const FName MonsterId = Args.Num() > 1 ? FName(*Args[1]) : NAME_None;
			const int32 Spawned = Spawner->SpawnMonsters(FMath::Max(Count, 0), MonsterId);
			UE_LOG(LogSurvivorSpawn, Display, TEXT("%d / %d 마리 스폰. %s"), Spawned, Count, *Spawner->GetStatusString());
		}
	}

	void HandleToggleCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (ASurvivorMonsterSpawner* Spawner = FindSpawnerOrLog(World))
		{
			const bool bEnable = Args.Num() > 0 ? (FCString::Atoi(*Args[0]) != 0) : !Spawner->IsSpawningEnabled();
			Spawner->SetSpawningEnabled(bEnable);
			UE_LOG(LogSurvivorSpawn, Display, TEXT("%s"), *Spawner->GetStatusString());
		}
	}

	void HandleClearCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (ASurvivorMonsterSpawner* Spawner = FindSpawnerOrLog(World))
		{
			const int32 Removed = Spawner->GetAliveCount();
			Spawner->ClearMonsters();
			UE_LOG(LogSurvivorSpawn, Display, TEXT("몬스터 %d 마리 제거."), Removed);
		}
	}

	void HandleStatusCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (ASurvivorMonsterSpawner* Spawner = FindSpawnerOrLog(World))
		{
			UE_LOG(LogSurvivorSpawn, Display, TEXT("%s"), *Spawner->GetStatusString());
		}
	}

	void HandleBossCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (ASurvivorMonsterSpawner* Spawner = FindSpawnerOrLog(World))
		{
			const bool bSpawned = Spawner->SpawnNextBossNow();
			UE_LOG(LogSurvivorSpawn, Display, TEXT("%s"), bSpawned ? TEXT("보스를 불렀습니다.") : TEXT("부를 보스가 없거나 (이미 있거나 일정이 끝남) 나올 자리를 못 찾았습니다."));
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs BossCommand(
		TEXT("Survivor.Boss"),
		TEXT("다음 보스를 지금 부르기 (테스트용)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleBossCommand));

	static FAutoConsoleCommandWithWorldAndArgs WaveCommand(
		TEXT("Survivor.Spawn.Wave"),
		TEXT("몬스터를 지금 스폰. 예: Survivor.Spawn.Wave  /  Survivor.Spawn.Wave 30  /  Survivor.Spawn.Wave 5 Grunt"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleWaveCommand));

	static FAutoConsoleCommandWithWorldAndArgs ToggleCommand(
		TEXT("Survivor.Spawn.Toggle"),
		TEXT("주기적 몬스터 스폰 켜기/끄기. 예: Survivor.Spawn.Toggle  /  Survivor.Spawn.Toggle 0"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleToggleCommand));

	static FAutoConsoleCommandWithWorldAndArgs ClearCommand(
		TEXT("Survivor.Spawn.Clear"),
		TEXT("살아 있는 몬스터를 모두 제거"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleClearCommand));

	static FAutoConsoleCommandWithWorldAndArgs StatusCommand(
		TEXT("Survivor.Spawn.Status"),
		TEXT("몬스터 스폰 상태 출력"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleStatusCommand));
}

// ---------------------------------------------------------------------------
// FSurvivorSpawnRejectStats

FString FSurvivorSpawnRejectStats::ToString() const
{
	return FString::Printf(TEXT("바닥 없음 %d, 경사 %d, 지형 아님 %d, 높이 차 %d, 물 %d, 공간 없음 %d"),
		NoGround, Steep, NotLandscape, HeightDiff, Underwater, Blocked);
}

// ---------------------------------------------------------------------------
// ASurvivorMonsterSpawner

ASurvivorMonsterSpawner::ASurvivorMonsterSpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	// 일시정지 중에는 Tick 이 돌지 않으므로 웨이브 시간도 멈춘다 (bTickEvenWhenPaused = false)

	MonsterClass = ASurvivorMonster::StaticClass();
}

ASurvivorMonsterSpawner* ASurvivorMonsterSpawner::Find(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ASurvivorMonsterSpawner> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void ASurvivorMonsterSpawner::BeginPlay()
{
	Super::BeginPlay();

	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	bSpawningEnabled = Settings->bSpawnEnabled;
	TimeUntilNextWave = Settings->FirstWaveDelay;
	CurrentDifficulty = Settings->EvaluateDifficulty(0.f);
	for (const FSurvivorBossWave& Wave : Settings->BossWaves)
	{
		const FSurvivorMonsterDefinition* BossDefinition = Settings->FindMonster(Wave.MonsterId);
		if (!BossDefinition || BossDefinition->Mesh.IsNull())
		{
			UE_LOG(LogSurvivorSpawn, Warning, TEXT("Boss wave at %.1f min uses unknown monster '%s'."), Wave.Minute, *Wave.MonsterId.ToString());
		}
	}
	for (int32 Index = 1; Index < Settings->BossWaves.Num(); ++Index)
	{
		if (Settings->BossWaves[Index].Minute < Settings->BossWaves[Index - 1].Minute)
		{
			UE_LOG(LogSurvivorSpawn, Warning, TEXT("BossWaves should be sorted by Minute (entry %d at %.1f min comes after %.1f min). They are called in list order."),
				Index, Settings->BossWaves[Index].Minute, Settings->BossWaves[Index - 1].Minute);
		}
	}
	CurrentBoss.Reset();
	CurrentBossWave = -1;
	NextBossWave = 0;
	NextBossAttemptTime = 0.f;
	bStageCleared = false;

	// 몬스터 캡슐 충돌 프로필 (DefaultEngine.ini). 없으면 기본 Pawn 프로필로 대신한다.
	CollisionProfile = Settings->MonsterCollisionProfile;
	FCollisionResponseTemplate ProfileTemplate;
	if (CollisionProfile.IsNone() || !UCollisionProfile::Get()->GetProfileTemplate(CollisionProfile, ProfileTemplate))
	{
		UE_LOG(LogSurvivorSpawn, Warning, TEXT("Collision profile '%s' is not defined (Project Settings > Collision). Monsters use '%s' instead."),
			*CollisionProfile.ToString(), *UCollisionProfile::Pawn_ProfileName.ToString());
		CollisionProfile = UCollisionProfile::Pawn_ProfileName;
	}

	SpawnableIndices.Reset();
	TotalSpawnWeight = 0.f;
	for (int32 Index = 0; Index < Settings->Monsters.Num(); ++Index)
	{
		const FSurvivorMonsterDefinition& Definition = Settings->Monsters[Index];
		if (Definition.CanSpawn())
		{
			SpawnableIndices.Add(Index);
			TotalSpawnWeight += Definition.SpawnWeight;
		}
	}

	if (SpawnableIndices.Num() == 0)
	{
		UE_LOG(LogSurvivorSpawn, Warning, TEXT("No spawnable monsters. Add monsters in Project Settings > Game > Survivor Monsters (DefaultGame.ini [/Script/SurvivorArena.SurvivorMonsterSettings])."));
	}
	if (Settings->MaxSpawnDistance < Settings->MinSpawnDistance)
	{
		UE_LOG(LogSurvivorSpawn, Warning, TEXT("MaxSpawnDistance (%.0f) is smaller than MinSpawnDistance (%.0f)."), Settings->MaxSpawnDistance, Settings->MinSpawnDistance);
	}
	if (Settings->DespawnDistance > 0.f && Settings->DespawnDistance <= Settings->MaxSpawnDistance)
	{
		UE_LOG(LogSurvivorSpawn, Warning, TEXT("DespawnDistance (%.0f) should be larger than MaxSpawnDistance (%.0f), or new monsters may be removed right away."),
			Settings->DespawnDistance, Settings->MaxSpawnDistance);
	}

	PreloadMonsterAssets();

	UE_LOG(LogSurvivorSpawn, Log, TEXT("Monster spawner ready: %d monster types, %d every %.1f s at start (difficulty curve %s), %.0f-%.0f cm from the player, max alive %d, %d boss waves."),
		SpawnableIndices.Num(), CurrentDifficulty.MonstersPerWave, CurrentDifficulty.SpawnInterval, Settings->bUseDifficultyCurve ? TEXT("on") : TEXT("off"),
		Settings->MinSpawnDistance, Settings->MaxSpawnDistance, CurrentDifficulty.MaxAliveMonsters, Settings->BossWaves.Num());
}

void ASurvivorMonsterSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PreloadHandle.IsValid())
	{
		PreloadHandle->ReleaseHandle();
		PreloadHandle.Reset();
	}

	Super::EndPlay(EndPlayReason);
}

void ASurvivorMonsterSpawner::PreloadMonsterAssets()
{
	// 첫 웨이브에서 끊기지 않도록 메시/머티리얼/애니메이션을 미리 비동기로 불러둔다
	TArray<FSoftObjectPath> AssetPaths;
	for (const FSurvivorMonsterDefinition& Definition : USurvivorMonsterSettings::Get()->Monsters)
	{
		Definition.GetAssetPaths(AssetPaths);
	}

	if (AssetPaths.Num() > 0)
	{
		PreloadHandle = StreamableManager.RequestAsyncLoad(AssetPaths, FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
	}
}

void ASurvivorMonsterSpawner::WaitForPreload()
{
	if (PreloadHandle.IsValid() && !PreloadHandle->HasLoadCompleted())
	{
		PreloadHandle->WaitUntilComplete();
	}
}

APawn* ASurvivorMonsterSpawner::GetPlayerPawn() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

bool ASurvivorMonsterSpawner::IsPlayerReady(const APawn* PlayerPawn) const
{
	if (!PlayerPawn)
	{
		return false;
	}

	// 로딩 화면이 떠 있는 동안에는 플레이어가 움직일 수 없으므로 스폰하지 않는다
	if (const ASurvivorPlayerController* PlayerController = Cast<ASurvivorPlayerController>(PlayerPawn->GetController()))
	{
		if (PlayerController->IsLoadingScreenActive())
		{
			return false;
		}
	}

	// 쓰러진 뒤에는 더 스폰하지 않는다
	if (const USurvivorHealthComponent* PlayerHealth = PlayerPawn->FindComponentByClass<USurvivorHealthComponent>())
	{
		if (PlayerHealth->IsDead())
		{
			return false;
		}
	}

	// 플레이어 캐릭터는 지형 타일이 올라와 바닥을 찾을 때까지 이동이 꺼져 있다 (ASurvivorCharacter)
	if (const ACharacter* PlayerCharacter = Cast<ACharacter>(PlayerPawn))
	{
		const UCharacterMovementComponent* Movement = PlayerCharacter->GetCharacterMovement();
		return Movement && Movement->MovementMode != MOVE_None;
	}
	return true;
}

void ASurvivorMonsterSpawner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();

	if (!IsPlayerReady(GetPlayerPawn()))
	{
		bPlayerWasReady = false;
		return;
	}

	if (!bPlayerWasReady)
	{
		bPlayerWasReady = true;
		TimeUntilNextWave = Settings->FirstWaveDelay;
	}

	if (bStageCleared)
	{
		return;
	}

	CurrentDifficulty = Settings->EvaluateDifficulty(GetRunTime());
	TickBoss(GetPlayerPawn());

	if (!bSpawningEnabled)
	{
		return;
	}

	TimeUntilNextWave -= DeltaSeconds;
	if (TimeUntilNextWave > 0.f)
	{
		return;
	}

	const float Interval = FMath::Max(CurrentDifficulty.SpawnInterval, 0.1f);
	TimeUntilNextWave += Interval;
	if (TimeUntilNextWave <= 0.f)
	{
		TimeUntilNextWave = Interval; // 긴 프레임 멈춤 뒤에 웨이브가 몰아서 나오지 않도록
	}

	SpawnWave();
}

int32 ASurvivorMonsterSpawner::SpawnWave()
{
	return SpawnMonsters(CurrentDifficulty.MonstersPerWave);
}

float ASurvivorMonsterSpawner::GetRunTime() const
{
	const APawn* PlayerPawn = GetPlayerPawn();
	if (const ASurvivorPlayerController* PlayerController = PlayerPawn ? Cast<ASurvivorPlayerController>(PlayerPawn->GetController()) : nullptr)
	{
		return PlayerController->GetSurvivalTime();
	}
	return 0.f;
}

int32 ASurvivorMonsterSpawner::SpawnMonsters(int32 Count, FName MonsterId)
{
	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	APawn* PlayerPawn = GetPlayerPawn();
	if (Count <= 0 || !PlayerPawn || !MonsterClass)
	{
		return 0;
	}

	const FSurvivorMonsterDefinition* FixedDefinition = nullptr;
	if (!MonsterId.IsNone())
	{
		FixedDefinition = Settings->FindMonster(MonsterId);
		if (!FixedDefinition || FixedDefinition->Mesh.IsNull())
		{
			UE_LOG(LogSurvivorSpawn, Warning, TEXT("Unknown monster id '%s'."), *MonsterId.ToString());
			return 0;
		}
	}
	else if (SpawnableIndices.Num() == 0 || TotalSpawnWeight <= 0.f)
	{
		return 0;
	}

	PruneDeadMonsters();

	int32 NumToSpawn = Count;
	if (CurrentDifficulty.MaxAliveMonsters > 0)
	{
		NumToSpawn = FMath::Min(NumToSpawn, CurrentDifficulty.MaxAliveMonsters - AliveMonsters.Num());
	}
	if (NumToSpawn <= 0)
	{
		UE_LOG(LogSurvivorSpawn, Verbose, TEXT("Max alive monsters reached (%d)."), AliveMonsters.Num());
		return 0;
	}

	WaitForPreload();

	// 지금 시간의 난이도 배율
	FSurvivorMonsterScale Scale;
	Scale.Health = CurrentDifficulty.HealthScale;
	Scale.Damage = CurrentDifficulty.DamageScale;
	Scale.MoveSpeed = CurrentDifficulty.MoveSpeedScale;
	Scale.Exp = CurrentDifficulty.ExpScale;

	// 한 마리씩 따로 무작위 지점을 고른다. 지점이 검사에 걸리면 다른 지점을 다시 고른다.
	FSurvivorSpawnRejectStats Stats;
	const int32 MaxAttempts = FMath::Max(Settings->MaxAttemptsPerMonster, 1);
	int32 NumSpawned = 0;

	for (int32 MonsterIndex = 0; MonsterIndex < NumToSpawn; ++MonsterIndex)
	{
		const FSurvivorMonsterDefinition* Definition = FixedDefinition ? FixedDefinition : PickRandomDefinition();
		if (!Definition)
		{
			break;
		}

		for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
		{
			FVector SpawnLocation;
			if (FindSpawnLocation(*Definition, PlayerPawn, Settings->MinSpawnDistance, Settings->MaxSpawnDistance, Settings->bRequireLandscapeGround, SpawnLocation, Stats))
			{
				if (ASurvivorMonster* Monster = SpawnMonsterAt(*Definition, SpawnLocation, PlayerPawn, Scale))
				{
					AliveMonsters.Add(Monster);
					++NumSpawned;
				}
				break;
			}
		}
	}

	UE_LOG(LogSurvivorSpawn, Verbose, TEXT("Spawned %d / %d (alive %d). Rejected candidates: %s"),
		NumSpawned, NumToSpawn, AliveMonsters.Num(), *Stats.ToString());

	// 계속 하나도 못 찾으면 원인을 알 수 있게 한 번 경고
	if (NumSpawned == 0)
	{
		++ConsecutiveEmptyWaves;
		if (!bWarnedEmptyWaves && ConsecutiveEmptyWaves >= SurvivorSpawnPrivate::EmptyWaveWarningCount)
		{
			bWarnedEmptyWaves = true;
			UE_LOG(LogSurvivorSpawn, Warning, TEXT("Could not find a monster spawn location %d times in a row near %s. Rejected: %s. Check Project Settings > Game > Survivor Monsters > Location (or use 'Survivor.Spawn.Debug 1')."),
				ConsecutiveEmptyWaves, *PlayerPawn->GetActorLocation().ToString(), *Stats.ToString());
		}
	}
	else
	{
		ConsecutiveEmptyWaves = 0;
	}

	return NumSpawned;
}

const FSurvivorMonsterDefinition* ASurvivorMonsterSpawner::PickRandomDefinition() const
{
	const TArray<FSurvivorMonsterDefinition>& Definitions = USurvivorMonsterSettings::Get()->Monsters;

	// 지금 나올 수 있는 종류만 (SpawnStartMinute 시간 + SpawnAfterBossWaves 보스 단계. NextBossWave = 지금까지 나온 보스 수)
	const float Minutes = GetRunTime() / 60.f;
	const auto IsAvailable = [Minutes, this](const FSurvivorMonsterDefinition& Definition)
	{
		return Definition.SpawnStartMinute <= Minutes && Definition.SpawnAfterBossWaves <= NextBossWave;
	};
	float AvailableWeight = 0.f;
	for (const int32 Index : SpawnableIndices)
	{
		if (Definitions.IsValidIndex(Index) && IsAvailable(Definitions[Index]))
		{
			AvailableWeight += Definitions[Index].SpawnWeight;
		}
	}
	if (AvailableWeight <= 0.f)
	{
		return nullptr;
	}

	float Roll = FMath::FRandRange(0.f, AvailableWeight);
	const FSurvivorMonsterDefinition* Picked = nullptr;
	for (const int32 Index : SpawnableIndices)
	{
		if (!Definitions.IsValidIndex(Index) || !IsAvailable(Definitions[Index]))
		{
			continue; // 플레이 중에 설정이 바뀌었거나 아직 나올 때가 아님
		}
		Picked = &Definitions[Index];
		Roll -= Picked->SpawnWeight;
		if (Roll <= 0.f)
		{
			break;
		}
	}
	return Picked;
}

bool ASurvivorMonsterSpawner::FindSpawnLocation(const FSurvivorMonsterDefinition& Definition, const APawn* PlayerPawn, float MinDistance, float MaxDistance,
	bool bRequireLandscape, FVector& OutLocation, FSurvivorSpawnRejectStats& Stats) const
{
	const UWorld* CurrentWorld = GetWorld();
	if (!CurrentWorld || !PlayerPawn)
	{
		return false;
	}

	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();

	// 1) 플레이어 기준 고리(Min~Max) 안의 무작위 지점
	const float RingMin = FMath::Max(MinDistance, 0.f);
	const float RingMax = FMath::Max(MaxDistance, RingMin);
	const float Distance = Settings->bUniformByArea
		? FMath::Sqrt(FMath::FRandRange(RingMin * RingMin, RingMax * RingMax))
		: FMath::FRandRange(RingMin, RingMax);
	const float Angle = FMath::FRandRange(0.f, 2.f * PI);

	const FVector PlayerLocation = PlayerPawn->GetActorLocation();
	const float CandidateX = PlayerLocation.X + Distance * FMath::Cos(Angle);
	const float CandidateY = PlayerLocation.Y + Distance * FMath::Sin(Angle);
	return TestSpawnPoint(Definition, PlayerPawn, CandidateX, CandidateY, bRequireLandscape, OutLocation, Stats);
}

bool ASurvivorMonsterSpawner::TestSpawnPoint(const FSurvivorMonsterDefinition& Definition, const APawn* PlayerPawn, float CandidateX, float CandidateY,
	bool bRequireLandscape, FVector& OutLocation, FSurvivorSpawnRejectStats& Stats, float* OutGroundZ) const
{
	const UWorld* CurrentWorld = GetWorld();
	if (!CurrentWorld || !PlayerPawn)
	{
		return false;
	}

	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	const bool bDebugDraw = SurvivorSpawnPrivate::CVarSpawnDebug.GetValueOnGameThread() != 0;
	const float PlayerFeetZ = PlayerPawn->GetActorLocation().Z - PlayerPawn->GetSimpleCollisionHalfHeight();

	auto Reject = [&](int32& Counter, float MarkerZ)
	{
		++Counter;
		if (bDebugDraw)
		{
			DrawDebugSphere(CurrentWorld, FVector(CandidateX, CandidateY, MarkerZ), 20.f, 6, FColor::Red, false, SurvivorSpawnPrivate::DebugDrawSeconds);
		}
		return false;
	};

	// 2) 위에서 아래로 바닥 찾기 (몬스터 캡슐과 같은 충돌 프로필 → 몬스터가 설 수 있는 바닥)
	const float HeightRange = FMath::Max(Settings->MaxHeightDifference, 100.f);
	const FVector TraceStart(CandidateX, CandidateY, PlayerFeetZ + HeightRange + Definition.GetCapsuleHalfHeight() * 2.f);
	const FVector TraceEnd(CandidateX, CandidateY, PlayerFeetZ - HeightRange);

	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(SurvivorMonsterSpawnGround), false, PlayerPawn);
	FHitResult GroundHit;
	if (!CurrentWorld->LineTraceSingleByProfile(GroundHit, TraceStart, TraceEnd, CollisionProfile, TraceParams) || GroundHit.bStartPenetrating)
	{
		return Reject(Stats.NoGround, PlayerFeetZ);
	}

	const float GroundZ = GroundHit.ImpactPoint.Z;
	if (GroundHit.ImpactNormal.Z < Settings->MinGroundNormalZ)
	{
		return Reject(Stats.Steep, GroundZ);
	}
	if (FMath::Abs(GroundZ - PlayerFeetZ) > Settings->MaxHeightDifference)
	{
		return Reject(Stats.HeightDiff, GroundZ);
	}
	if (bRequireLandscape)
	{
		const AActor* GroundActor = GroundHit.GetActor();
		if (!GroundActor || !GroundActor->IsA<ALandscapeProxy>())
		{
			return Reject(Stats.NotLandscape, GroundZ);
		}
	}

	// 3) 물 아래인지: 바닥까지 겹침만 모아서 물 표면 프로필이 있는지 본다
	if (Settings->WaterCollisionProfiles.Num() > 0)
	{
		TArray<FHitResult> Touches;
		const FCollisionResponseParams OverlapEverything(ECR_Overlap);
		FCollisionQueryParams WaterParams(SCENE_QUERY_STAT(SurvivorMonsterSpawnWater), false, PlayerPawn);
		CurrentWorld->LineTraceMultiByChannel(Touches, TraceStart, GroundHit.ImpactPoint, ECC_Pawn, WaterParams, OverlapEverything);
		for (const FHitResult& Touch : Touches)
		{
			const UPrimitiveComponent* TouchedComponent = Touch.GetComponent();
			if (TouchedComponent && Settings->WaterCollisionProfiles.Contains(TouchedComponent->GetCollisionProfileName()))
			{
				return Reject(Stats.Underwater, GroundZ);
			}
		}
	}

	// 4) 캡슐이 들어갈 자리가 있는지. 경사에 걸리지 않게 살짝 띄운다.
	//    - 몬스터 프로필: 다른 몬스터, 플레이어, 장애물 등 몬스터를 막는 것
	//    - Pawn 채널: 플레이어를 막는 것 (프로필을 바꿔도 플레이어가 못 들어가는 곳에서는 나오지 않도록)
	const float Radius = Definition.CapsuleRadius;
	const float HalfHeight = Definition.GetCapsuleHalfHeight();
	const FVector Candidate(CandidateX, CandidateY, GroundZ + HalfHeight + FMath::Max(10.f, Radius * 0.5f));
	const FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	const FCollisionQueryParams OverlapParams(SCENE_QUERY_STAT(SurvivorMonsterSpawnRoom), false);
	if (CurrentWorld->OverlapBlockingTestByProfile(Candidate, FQuat::Identity, CollisionProfile, CapsuleShape, OverlapParams)
		|| CurrentWorld->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_Pawn, CapsuleShape, OverlapParams))
	{
		return Reject(Stats.Blocked, GroundZ);
	}

	if (bDebugDraw)
	{
		DrawDebugCapsule(CurrentWorld, Candidate, HalfHeight, Radius, FQuat::Identity, FColor::Green, false, SurvivorSpawnPrivate::DebugDrawSeconds);
	}

	OutLocation = Candidate;
	if (OutGroundZ)
	{
		*OutGroundZ = GroundZ;
	}
	return true;
}

ASurvivorMonster* ASurvivorMonsterSpawner::SpawnMonsterAt(const FSurvivorMonsterDefinition& Definition, const FVector& Location, APawn* PlayerPawn,
	const FSurvivorMonsterScale& Scale)
{
	UWorld* CurrentWorld = GetWorld();
	if (!CurrentWorld)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; // 위치는 FindSpawnLocation 에서 이미 검사함

	// 처음부터 플레이어 쪽을 바라보게
	const FVector ToPlayer = PlayerPawn ? PlayerPawn->GetActorLocation() - Location : FVector::ForwardVector;
	const FRotator SpawnRotation(0.f, ToPlayer.Rotation().Yaw, 0.f);

	ASurvivorMonster* Monster = CurrentWorld->SpawnActor<ASurvivorMonster>(MonsterClass, Location, SpawnRotation, SpawnParams);
	if (!Monster)
	{
		return nullptr;
	}

	Monster->ApplyDefinition(Definition, CollisionProfile, Scale);
	Monster->SetChaseTarget(PlayerPawn);
	Monster->SetDespawnDistance(USurvivorMonsterSettings::Get()->DespawnDistance);
	return Monster;
}

// ---------------------------------------------------------------------------
// 보스

ASurvivorMonster* ASurvivorMonsterSpawner::GetCurrentBoss() const
{
	ASurvivorMonster* Boss = CurrentBoss.Get();
	return (Boss && !Boss->IsPendingKillPending() && Boss->IsAlive()) ? Boss : nullptr;
}

FText ASurvivorMonsterSpawner::GetCurrentBossName() const
{
	const TArray<FSurvivorBossWave>& Waves = USurvivorMonsterSettings::Get()->BossWaves;
	if (!Waves.IsValidIndex(CurrentBossWave))
	{
		return FText::GetEmpty();
	}
	const FSurvivorBossWave& Wave = Waves[CurrentBossWave];
	return Wave.DisplayName.IsEmpty() ? FText::FromName(Wave.MonsterId) : Wave.DisplayName;
}

float ASurvivorMonsterSpawner::GetNextBossTime() const
{
	const TArray<FSurvivorBossWave>& Waves = USurvivorMonsterSettings::Get()->BossWaves;
	if (bStageCleared || !Waves.IsValidIndex(NextBossWave))
	{
		return -1.f;
	}
	return Waves[NextBossWave].Minute * 60.f;
}

bool ASurvivorMonsterSpawner::SpawnNextBossNow()
{
	if (bStageCleared || CurrentBossWave >= 0)
	{
		return false;
	}
	APawn* PlayerPawn = GetPlayerPawn();
	if (!IsPlayerReady(PlayerPawn))
	{
		return false;
	}
	return SpawnBoss(NextBossWave, PlayerPawn);
}

void ASurvivorMonsterSpawner::TickBoss(APawn* PlayerPawn)
{
	const TArray<FSurvivorBossWave>& Waves = USurvivorMonsterSettings::Get()->BossWaves;

	// 1) 지금 보스: 쓰러졌는지 확인. 살아 있는 동안은 다음 보스를 미룬다
	if (CurrentBossWave >= 0)
	{
		ASurvivorMonster* Boss = CurrentBoss.Get();
		if (Boss && !Boss->IsPendingKillPending())
		{
			if (!Boss->IsAlive())
			{
				const int32 DefeatedWave = CurrentBossWave;
				const FVector BossLocation = Boss->GetActorLocation();
				CurrentBossWave = -1;
				CurrentBoss.Reset();
				HandleBossDefeated(DefeatedWave, BossLocation);
			}
			return;
		}

		// 죽지 않았는데 없어졌다 (맵 밖으로 떨어짐 등) → 같은 보스를 다시 부른다
		UE_LOG(LogSurvivorSpawn, Warning, TEXT("Boss '%s' was removed without being defeated. Calling it again."), *GetCurrentBossName().ToString());
		NextBossWave = CurrentBossWave;
		CurrentBossWave = -1;
		CurrentBoss.Reset();
		NextBossAttemptTime = 0.f;
		USurvivorBgmSubsystem* Bgm = USurvivorBgmSubsystem::Get(this);
		if (Bgm)
		{
			Bgm->PlayStageBgm();
		}
		return;
	}

	// 2) 다음 보스 시각이 됐으면 부른다 (주기적 스폰을 꺼 두면 보스도 나오지 않는다. Survivor.Boss 로는 부를 수 있다)
	if (!bSpawningEnabled || !PlayerPawn || !Waves.IsValidIndex(NextBossWave))
	{
		return;
	}
	const float Now = GetRunTime();
	const float BossTime = Waves[NextBossWave].Minute * 60.f;

	// 보스 시각 SanctuaryLeadTime 초 전: 멀리 성소를 세우고 깨운다 (빛기둥 + HUD 방향 표시)
	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	if (Settings->bUseBossSanctuary && !Sanctuary.IsValid() && Now >= BossTime - Settings->SanctuaryLeadTime && Now >= NextSanctuaryAttemptTime)
	{
		if (!PlaceSanctuary(NextBossWave, PlayerPawn))
		{
			NextSanctuaryAttemptTime = Now + SurvivorSpawnPrivate::BossRetryInterval;
		}
	}

	if (Now < BossTime || Now < NextBossAttemptTime)
	{
		return;
	}
	if (!SpawnBoss(NextBossWave, PlayerPawn))
	{
		NextBossAttemptTime = Now + SurvivorSpawnPrivate::BossRetryInterval;
	}
}

bool ASurvivorMonsterSpawner::GetBossMarker(FVector& OutLocation, bool& bOutIsBoss) const
{
	if (const ASurvivorMonster* Boss = GetCurrentBoss())
	{
		OutLocation = Boss->GetActorLocation();
		bOutIsBoss = true;
		return true;
	}
	const ASurvivorBossSanctuary* Active = Sanctuary.Get();
	if (Active && Active->IsAwake())
	{
		OutLocation = Active->GetActorLocation();
		bOutIsBoss = false;
		return true;
	}
	return false;
}

bool ASurvivorMonsterSpawner::PlaceSanctuary(int32 WaveIndex, APawn* PlayerPawn)
{
	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	UWorld* CurrentWorld = GetWorld();
	if (!CurrentWorld || !PlayerPawn || !Settings->BossWaves.IsValidIndex(WaveIndex))
	{
		return false;
	}

	const FVector PlayerLocation = PlayerPawn->GetActorLocation();
	const float MinDistance = FMath::Min(Settings->SanctuaryMinDistance, Settings->SanctuaryMaxDistance);
	const float MaxDistance = FMath::Max(Settings->SanctuaryMinDistance, Settings->SanctuaryMaxDistance);
	const float FarLimit = Settings->SanctuaryRelocateDistance > 0.f ? Settings->SanctuaryRelocateDistance : MaxDistance * 2.f;

	// 1) 맵에 배치한 성소 중 거리가 맞는 것 (가운데 거리에 가까운 것)
	ASurvivorBossSanctuary* Chosen = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<ASurvivorBossSanctuary> It(CurrentWorld); It; ++It)
	{
		ASurvivorBossSanctuary* Candidate = *It;
		if (!IsValid(Candidate) || Candidate->IsSpawnedBySpawner() || Candidate->IsActorBeingDestroyed())
		{
			continue;
		}
		const float Distance = FVector::Dist2D(Candidate->GetActorLocation(), PlayerLocation);
		if (Distance < MinDistance * 0.5f || Distance > FarLimit)
		{
			continue;
		}
		const float Score = FMath::Abs(Distance - (MinDistance + MaxDistance) * 0.5f);
		if (Score < BestScore)
		{
			BestScore = Score;
			Chosen = Candidate;
		}
	}

	// 2) 없으면 새로 세운다: 성소 메시와 보스 캡슐 중 큰 쪽이 들어갈 평평한 자리
	if (!Chosen)
	{
		const FSurvivorMonsterDefinition* BossDefinition = Settings->FindMonster(Settings->BossWaves[WaveIndex].MonsterId);
		FSurvivorMonsterDefinition RoomCheck = BossDefinition ? *BossDefinition : FSurvivorMonsterDefinition();
		if (const UStaticMesh* Mesh = Settings->SanctuaryMesh.LoadSynchronous())
		{
			const FVector Extent = Mesh->GetBounds().BoxExtent * FMath::Max(Settings->SanctuaryMeshScale, 0.01f);
			RoomCheck.CapsuleRadius = FMath::Max(RoomCheck.CapsuleRadius, FMath::Max(Extent.X, Extent.Y));
		}
		RoomCheck.CapsuleHalfHeight = FMath::Max(RoomCheck.CapsuleHalfHeight, RoomCheck.CapsuleRadius);

		struct FRingTry
		{
			float MinDistance;
			float MaxDistance;
			bool bRequireLandscape;
		};
		const FRingTry Tries[] =
		{
			{ MinDistance, MaxDistance, Settings->bRequireLandscapeGround },
			{ MinDistance, MaxDistance, false },
			{ FMath::Min(Settings->BossSpawnMaxDistance, MinDistance), MaxDistance, false },
		};

		const int32 MaxAttempts = FMath::Max(Settings->MaxAttemptsPerMonster, 1) * SurvivorSpawnPrivate::BossAttemptMultiplier;
		FSurvivorSpawnRejectStats Stats;
		FVector RoomCenter;
		bool bFound = false;
		for (const FRingTry& Try : Tries)
		{
			for (int32 Attempt = 0; Attempt < MaxAttempts && !bFound; ++Attempt)
			{
				bFound = FindSpawnLocation(RoomCheck, PlayerPawn, Try.MinDistance, Try.MaxDistance, Try.bRequireLandscape, RoomCenter, Stats);
			}
			if (bFound)
			{
				break;
			}
		}
		if (!bFound)
		{
			UE_LOG(LogSurvivorSpawn, Warning, TEXT("Could not find a location for the boss sanctuary. Retrying. Rejected: %s"), *Stats.ToString());
			return false;
		}

		// 캡슐 중심 → 바닥 (TestSpawnPoint 가 띄운 만큼 내린다)
		const float GroundZ = RoomCenter.Z - RoomCheck.CapsuleHalfHeight - FMath::Max(10.f, RoomCheck.CapsuleRadius * 0.5f);
		const FVector Ground(RoomCenter.X, RoomCenter.Y, GroundZ);
		const FRotator Facing(0.f, (PlayerLocation - Ground).Rotation().Yaw, 0.f);

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Chosen = CurrentWorld->SpawnActor<ASurvivorBossSanctuary>(ASurvivorBossSanctuary::StaticClass(), Ground, Facing, SpawnParams);
		if (!Chosen)
		{
			return false;
		}
		Chosen->MarkSpawnedBySpawner();
	}

	Sanctuary = Chosen;
	Chosen->BeginAwakening();
	UE_LOG(LogSurvivorSpawn, Log, TEXT("Boss sanctuary %s at %.0f cm from the player (%s)."), *Chosen->GetName(),
		FVector::Dist2D(Chosen->GetActorLocation(), PlayerLocation), Chosen->IsSpawnedBySpawner() ? TEXT("spawned") : TEXT("placed in the level"));
	return true;
}

bool ASurvivorMonsterSpawner::FindBossLocationAtSanctuary(const FSurvivorMonsterDefinition& Definition, const APawn* PlayerPawn, FVector& OutLocation,
	FVector& OutFeet, FSurvivorSpawnRejectStats& Stats) const
{
	const ASurvivorBossSanctuary* Active = Sanctuary.Get();
	if (!Active || !PlayerPawn)
	{
		return false;
	}

	// 성소의 플레이어 쪽부터, 좌우로 돌려 가며, 조금씩 멀리
	const FVector Center = Active->GetActorLocation();
	FVector ToPlayer = (PlayerPawn->GetActorLocation() - Center).GetSafeNormal2D();
	if (ToPlayer.IsNearlyZero())
	{
		ToPlayer = Active->GetActorForwardVector().GetSafeNormal2D();
	}
	const float BaseDistance = Active->GetFootprintRadius() + Definition.CapsuleRadius + USurvivorMonsterSettings::Get()->SanctuaryBossGap;
	const float Angles[] = { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f, 135.f, -135.f, 180.f };
	const float DistanceScales[] = { 1.f, 1.5f, 2.f };
	for (const float DistanceScale : DistanceScales)
	{
		for (const float Angle : Angles)
		{
			const FVector Point = Center + ToPlayer.RotateAngleAxis(Angle, FVector::UpVector) * BaseDistance * DistanceScale;
			float GroundZ = 0.f;
			if (TestSpawnPoint(Definition, PlayerPawn, Point.X, Point.Y, false, OutLocation, Stats, &GroundZ))
			{
				OutFeet = FVector(OutLocation.X, OutLocation.Y, GroundZ);
				return true;
			}
		}
	}
	return false;
}

void ASurvivorMonsterSpawner::DismissSanctuary()
{
	if (ASurvivorBossSanctuary* Active = Sanctuary.Get())
	{
		Active->Dismiss();
	}
	Sanctuary.Reset();
	NextSanctuaryAttemptTime = 0.f;
}

bool ASurvivorMonsterSpawner::SpawnBoss(int32 WaveIndex, APawn* PlayerPawn)
{
	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	if (!Settings->BossWaves.IsValidIndex(WaveIndex) || !PlayerPawn || !MonsterClass)
	{
		return false;
	}

	const FSurvivorBossWave& Wave = Settings->BossWaves[WaveIndex];
	const FSurvivorMonsterDefinition* Definition = Settings->FindMonster(Wave.MonsterId);
	if (!Definition || Definition->Mesh.IsNull())
	{
		// 잘못된 보스는 건너뛴다 (BeginPlay 에서 경고함)
		NextBossWave = WaveIndex + 1;
		return false;
	}

	WaitForPreload();

	FSurvivorSpawnRejectStats Stats;
	FVector SpawnLocation;
	FVector SanctuaryFeet = FVector::ZeroVector;
	bool bFound = false;
	bool bFromSanctuary = false;

	// 성소 앞: 성소가 없으면 지금 세우고, 플레이어가 너무 멀리 가 있으면 플레이어 근처로 다시 세운다
	if (Settings->bUseBossSanctuary)
	{
		const ASurvivorBossSanctuary* Active = Sanctuary.Get();
		if (Active && Settings->SanctuaryRelocateDistance > 0.f
			&& FVector::Dist2D(Active->GetActorLocation(), PlayerPawn->GetActorLocation()) > Settings->SanctuaryRelocateDistance)
		{
			DismissSanctuary();
			Active = nullptr;
		}
		if (!Active)
		{
			PlaceSanctuary(WaveIndex, PlayerPawn);
		}
		bFound = bFromSanctuary = FindBossLocationAtSanctuary(*Definition, PlayerPawn, SpawnLocation, SanctuaryFeet, Stats);
	}

	// 성소를 안 쓰거나 성소 앞에 자리가 없으면: 보스 고리(BossSpawnMin~Max) → 지형 조건 없이 → 일반 몬스터 고리
	struct FRingTry
	{
		float MinDistance;
		float MaxDistance;
		bool bRequireLandscape;
	};
	const FRingTry Tries[] =
	{
		{ Settings->BossSpawnMinDistance, Settings->BossSpawnMaxDistance, Settings->bRequireLandscapeGround },
		{ Settings->BossSpawnMinDistance, Settings->BossSpawnMaxDistance, false },
		{ Settings->MinSpawnDistance, Settings->MaxSpawnDistance, false },
	};

	const int32 MaxAttempts = FMath::Max(Settings->MaxAttemptsPerMonster, 1) * SurvivorSpawnPrivate::BossAttemptMultiplier;
	for (const FRingTry& Try : Tries)
	{
		if (bFound)
		{
			break;
		}
		for (int32 Attempt = 0; Attempt < MaxAttempts && !bFound; ++Attempt)
		{
			bFound = FindSpawnLocation(*Definition, PlayerPawn, Try.MinDistance, Try.MaxDistance, Try.bRequireLandscape, SpawnLocation, Stats);
		}
	}
	if (!bFound)
	{
		UE_LOG(LogSurvivorSpawn, Warning, TEXT("Could not find a location for boss '%s'. Retrying. Rejected: %s"), *Wave.MonsterId.ToString(), *Stats.ToString());
		return false;
	}

	// 보스 배율은 BossWaves 의 값 (시간 난이도 배율은 쓰지 않는다)
	FSurvivorMonsterScale Scale;
	Scale.Health = Wave.HealthScale;
	Scale.Damage = Wave.DamageScale;
	Scale.MoveSpeed = 1.f;
	Scale.Exp = Wave.ExpScale;

	ASurvivorMonster* Boss = SpawnMonsterAt(*Definition, SpawnLocation, PlayerPawn, Scale);
	if (!Boss)
	{
		return false;
	}
	Boss->SetBoss(true);

	CurrentBoss = Boss;
	CurrentBossWave = WaveIndex;
	NextBossWave = WaveIndex + 1;
	NextBossAttemptTime = 0.f;

	// 성소: 보스 발밑에 소환 FX (성소 앞에 자리가 없어 다른 곳에 나왔으면 성소는 그냥 끈다)
	if (ASurvivorBossSanctuary* Active = Sanctuary.Get())
	{
		if (bFromSanctuary)
		{
			Active->NotifyBossSummoned(SanctuaryFeet);
		}
		else
		{
			DismissSanctuary();
		}
	}

	// 보스 BGM + 등장 소리
	if (USurvivorBgmSubsystem* Bgm = USurvivorBgmSubsystem::Get(this))
	{
		if (Wave.bEndsStage)
		{
			Bgm->PlayFinalBossBgm();
		}
		else
		{
			Bgm->PlayStageBossBgm();
		}
	}
	if (USoundBase* SpawnSound = Wave.SpawnSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(this, SpawnSound);
	}

	UE_LOG(LogSurvivorSpawn, Log, TEXT("Boss '%s' (%s) spawned at %.0f s, %.0f cm from the player%s, health %.0f."),
		*GetCurrentBossName().ToString(), *Wave.MonsterId.ToString(), GetRunTime(),
		FVector::Dist2D(SpawnLocation, PlayerPawn->GetActorLocation()), bFromSanctuary ? TEXT(" (sanctuary)") : TEXT(""), Boss->GetMaxHealth());
	return true;
}

void ASurvivorMonsterSpawner::HandleBossDefeated(int32 WaveIndex, const FVector& BossLocation)
{
	const TArray<FSurvivorBossWave>& Waves = USurvivorMonsterSettings::Get()->BossWaves;
	const bool bEndsStage = Waves.IsValidIndex(WaveIndex) && Waves[WaveIndex].bEndsStage;

	UE_LOG(LogSurvivorSpawn, Log, TEXT("Boss wave %d defeated at %.0f s%s."), WaveIndex, GetRunTime(), bEndsStage ? TEXT(" - stage cleared") : TEXT(""));
	DismissSanctuary();

	if (USurvivorBgmSubsystem* Bgm = USurvivorBgmSubsystem::Get(this))
	{
		Bgm->PlayStageBgm();
	}
	if (!bEndsStage)
	{
		// 보물 상자 (죽는 모션 뒤 그 자리에 튀어나온다). 마지막 보스는 스테이지 클리어가 보상이라 없다
		ASurvivorTreasureChest::SpawnAt(GetWorld(), BossLocation);
		return;
	}

	// 스테이지 클리어: 더 스폰하지 않고 남은 몬스터를 치운 뒤 결과 화면
	bStageCleared = true;
	bSpawningEnabled = false;
	ClearMonsters();

	APawn* PlayerPawn = GetPlayerPawn();
	if (ASurvivorPlayerController* PlayerController = PlayerPawn ? Cast<ASurvivorPlayerController>(PlayerPawn->GetController()) : nullptr)
	{
		PlayerController->HandleStageCleared();
	}
}

void ASurvivorMonsterSpawner::PruneDeadMonsters()
{
	AliveMonsters.RemoveAll([](const TWeakObjectPtr<ASurvivorMonster>& Monster)
	{
		// 죽는 애니메이션 중인 몬스터도 빼서 그 자리를 바로 채울 수 있게 한다
		return !Monster.IsValid() || Monster->IsPendingKillPending() || !Monster->IsAlive();
	});
}

void ASurvivorMonsterSpawner::SetSpawningEnabled(bool bEnabled)
{
	if (bEnabled && !bSpawningEnabled)
	{
		// 다시 켜면 첫 웨이브 대기부터
		TimeUntilNextWave = USurvivorMonsterSettings::Get()->FirstWaveDelay;
	}
	bSpawningEnabled = bEnabled;
}

void ASurvivorMonsterSpawner::ClearMonsters()
{
	for (const TWeakObjectPtr<ASurvivorMonster>& Monster : AliveMonsters)
	{
		if (Monster.IsValid())
		{
			Monster->Destroy();
		}
	}
	AliveMonsters.Reset();
}

int32 ASurvivorMonsterSpawner::GetAliveCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<ASurvivorMonster>& Monster : AliveMonsters)
	{
		if (Monster.IsValid() && !Monster->IsPendingKillPending() && Monster->IsAlive())
		{
			++Count;
		}
	}
	return Count;
}

FString ASurvivorMonsterSpawner::GetStatusString() const
{
	const FString MaxText = CurrentDifficulty.MaxAliveMonsters > 0 ? FString::FromInt(CurrentDifficulty.MaxAliveMonsters) : FString(TEXT("제한 없음"));

	FString StateText;
	if (bStageCleared)
	{
		StateText = TEXT("멈춤 (스테이지 클리어)");
	}
	else if (!bSpawningEnabled)
	{
		StateText = TEXT("꺼짐");
	}
	else if (!bPlayerWasReady)
	{
		StateText = TEXT("켜짐 (로딩/착지 대기 중)");
	}
	else
	{
		StateText = FString::Printf(TEXT("켜짐 (다음 웨이브까지 %.1f초)"), FMath::Max(TimeUntilNextWave, 0.f));
	}

	FString BossText;
	if (const ASurvivorMonster* Boss = GetCurrentBoss())
	{
		BossText = FString::Printf(TEXT("보스 %s 체력 %.0f / %.0f"), *GetCurrentBossName().ToString(), Boss->GetHealth(), Boss->GetMaxHealth());
	}
	else if (GetNextBossTime() >= 0.f)
	{
		BossText = FString::Printf(TEXT("다음 보스 %.0f초"), GetNextBossTime());
		const ASurvivorBossSanctuary* Active = Sanctuary.Get();
		const APawn* PlayerPawn = GetPlayerPawn();
		if (Active && PlayerPawn)
		{
			BossText += FString::Printf(TEXT(" (성소 %.0fm)"), FVector::Dist2D(Active->GetActorLocation(), PlayerPawn->GetActorLocation()) / 100.f);
		}
	}
	else
	{
		BossText = TEXT("남은 보스 없음");
	}

	return FString::Printf(TEXT("몬스터 스폰 %s, 살아 있는 몬스터 %d / %s, 시간 %.0f초 (%d마리/%.1f초, 체력 x%.2f, 피해 x%.2f, 속도 x%.2f, 경험치 x%.2f), 출현 단계 %d (나온 보스 수), %s"),
		*StateText, GetAliveCount(), *MaxText, GetRunTime(),
		CurrentDifficulty.MonstersPerWave, CurrentDifficulty.SpawnInterval, CurrentDifficulty.HealthScale, CurrentDifficulty.DamageScale,
		CurrentDifficulty.MoveSpeedScale, CurrentDifficulty.ExpScale, NextBossWave, *BossText);
}
