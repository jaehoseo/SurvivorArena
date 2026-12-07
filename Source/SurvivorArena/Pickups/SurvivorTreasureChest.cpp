// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorTreasureChest.h"

#include "CollisionQueryParams.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/SurvivorPlayerController.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Pickups/SurvivorPickupSettings.h"
#include "Sound/SoundBase.h"
#include "Stats/SurvivorHealthComponent.h"
#include "Weapons/SurvivorSkillField.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorChest, Log, All);

namespace SurvivorTreasureChestPrivate
{
	/** 사라지는 데 걸리는 시간 */
	const float VanishTime = 0.4f;

	/** 조명 맥박 주기 (초) */
	const float LightPulsePeriod = 1.2f;

	/** 튀어나올 때 크기: 0 → 1.2 (앞 65%, 빠르게 시작해 느려짐) → 1 (뒤 35%) */
	float AppearScale(float Alpha)
	{
		const float Overshoot = 1.2f;
		const float Split = 0.65f;
		if (Alpha < Split)
		{
			return FMath::InterpEaseOut(0.f, Overshoot, Alpha / Split, 2.f);
		}
		return FMath::Lerp(Overshoot, 1.f, FMath::SmoothStep(0.f, 1.f, (Alpha - Split) / (1.f - Split)));
	}

	ASurvivorPlayerController* GetLocalPlayerController(const UWorld* World)
	{
		return World ? Cast<ASurvivorPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	/** Survivor.Chest.Spawn: 플레이어 앞 5m 에 보물 상자 (보스를 잡은 것처럼) */
	void HandleSpawnCommand(const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Player = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (!Player)
		{
			UE_LOG(LogSurvivorChest, Warning, TEXT("Survivor.Chest.Spawn: 게임 중인 플레이어 캐릭터가 없습니다."));
			return;
		}
		ASurvivorTreasureChest::SpawnAt(World, Player->GetActorLocation() + Player->GetActorForwardVector() * 500.f);
	}

	static FAutoConsoleCommandWithWorldAndArgs SpawnCommand(
		TEXT("Survivor.Chest.Spawn"),
		TEXT("보물 상자를 플레이어 앞 5m 에 놓는다 (테스트용, 보스를 잡았을 때와 같다)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleSpawnCommand));
}

ASurvivorTreasureChest::ASurvivorTreasureChest()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	MeshPivot = CreateDefaultSubobject<USceneComponent>(TEXT("MeshPivot"));
	MeshPivot->SetupAttachment(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(MeshPivot);
	Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->bReceivesDecals = false;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 160.f));
	Light->SetCastShadows(false);
	Light->SetIntensity(0.f);
}

ASurvivorTreasureChest* ASurvivorTreasureChest::SpawnAt(UWorld* World, const FVector& Location)
{
	if (!World)
	{
		return nullptr;
	}

	// 보스 캡슐 가운데 아래의 땅 (지형/건물)
	FVector GroundLocation = Location;
	FHitResult Hit;
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SurvivorChestGround), false);
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.f, 0.f, 50.f), Location - FVector(0.f, 0.f, 3000.f),
		FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams))
	{
		GroundLocation = Hit.ImpactPoint;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASurvivorTreasureChest* Chest = World->SpawnActor<ASurvivorTreasureChest>(StaticClass(), FTransform(GroundLocation), SpawnParams);
	UE_LOG(LogSurvivorChest, Log, TEXT("Treasure chest %s at %s."), Chest ? TEXT("spawned") : TEXT("failed to spawn"), *GroundLocation.ToString());
	return Chest;
}

void ASurvivorTreasureChest::BeginPlay()
{
	Super::BeginPlay();

	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	if (UStaticMesh* ChestMesh = Cast<UStaticMesh>(Settings->ChestMesh.TryLoad()))
	{
		Mesh->SetStaticMesh(ChestMesh);
	}
	else
	{
		UE_LOG(LogSurvivorChest, Warning, TEXT("Treasure chest mesh not found: %s"), *Settings->ChestMesh.ToString());
	}

	Light->SetLightColor(Settings->ChestLightColor);
	Light->SetAttenuationRadius(Settings->ChestLightRadius);

	// 보스가 쓰러지는 동안은 숨겨 둔다. 튀어나올 때 끊기지 않게 이펙트/소리를 미리 불러 둔다
	MeshPivot->SetRelativeScale3D(FVector(0.01f));
	MeshPivot->SetVisibility(false, true);
	for (const TArray<FSurvivorChestEffect>* Effects : { &Settings->ChestIdleEffects, &Settings->ChestAppearEffects, &Settings->ChestOpenEffects })
	{
		for (const FSurvivorChestEffect& Effect : *Effects)
		{
			Effect.Effect.TryLoad();
		}
	}
	for (const FSoftObjectPath* Sound : { &Settings->ChestAppearSound, &Settings->ChestOpenSound, &Settings->ChestRewardRevealSound, &Settings->ChestRewardCompleteSound })
	{
		if (Sound->IsValid())
		{
			Sound->TryLoad();
		}
	}

	State = EChestState::Waiting;
	StateTime = 0.f;
}

void ASurvivorTreasureChest::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetPlayerInvulnerable(false);
	Super::EndPlay(EndPlayReason);
}

void ASurvivorTreasureChest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	using namespace SurvivorTreasureChestPrivate;
	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	StateTime += DeltaSeconds;

	switch (State)
	{
	case EChestState::Waiting:
		if (StateTime >= Settings->ChestAppearDelay)
		{
			StartAppear();
		}
		break;

	case EChestState::Appearing:
	{
		// 땅에서 솟으며 커졌다가 제 크기로, 조명도 같이 밝아진다
		const float Alpha = FMath::Clamp(StateTime / FMath::Max(Settings->ChestAppearTime, 0.05f), 0.f, 1.f);
		UpdateIdleMotion(DeltaSeconds, Alpha, Alpha);
		MeshPivot->SetRelativeScale3D(FVector(FMath::Max(AppearScale(Alpha) * Settings->ChestMeshScale, 0.01f)));
		if (Alpha >= 1.f)
		{
			State = EChestState::Idle;
			StateTime = 0.f;
		}
		break;
	}

	case EChestState::Idle:
	{
		UpdateIdleMotion(DeltaSeconds, 1.f, 1.f);

		// 플레이어가 닿으면 연다 (빨려 오지 않는다)
		const APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
		APawn* Player = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (Player)
		{
			const USurvivorHealthComponent* Health = Player->FindComponentByClass<USurvivorHealthComponent>();
			const FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
			if (!(Health && Health->IsDead()) && ToPlayer.SizeSquared2D() <= FMath::Square(Settings->ChestContactRadius) && FMath::Abs(ToPlayer.Z) <= 400.f)
			{
				StartOpen(Player);
			}
		}
		break;
	}

	case EChestState::Opening:
	{
		// 크게 한 번 부풀며 빠르게 돈다
		const float Duration = Settings->ChestOpenDelay;
		const float Alpha = Duration > 0.f ? FMath::Clamp(StateTime / Duration, 0.f, 1.f) : 1.f;
		SpinYaw += Settings->ChestSpinSpeed * 6.f * DeltaSeconds;
		UpdateIdleMotion(DeltaSeconds, 1.f, 1.f + Alpha);
		MeshPivot->SetRelativeScale3D(FVector(Settings->ChestMeshScale * (1.f + 0.25f * FMath::Sin(Alpha * PI))));
		if (Alpha >= 1.f)
		{
			State = EChestState::Rewarding;
			StateTime = 0.f;

			// 게임 정지 + 무작위 강화 + 보상 창 ([확인] 하면 FinishOpen)
			ASurvivorPlayerController* PlayerController = GetLocalPlayerController(GetWorld());
			if (!PlayerController || !PlayerController->OpenTreasureChest(this))
			{
				FinishOpen();
			}
		}
		break;
	}

	case EChestState::Rewarding:
		break;

	case EChestState::Vanishing:
	{
		const float Alpha = FMath::Clamp(StateTime / VanishTime, 0.f, 1.f);
		SpinYaw += Settings->ChestSpinSpeed * 8.f * DeltaSeconds;
		UpdateIdleMotion(DeltaSeconds, 1.f, 1.f - Alpha);
		MeshPivot->SetRelativeScale3D(FVector(FMath::Max(Settings->ChestMeshScale * (1.f - Alpha), 0.01f)));
		if (Alpha >= 1.f)
		{
			Destroy();
		}
		break;
	}
	}
}

void ASurvivorTreasureChest::StartAppear()
{
	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	State = EChestState::Appearing;
	StateTime = 0.f;
	MeshPivot->SetVisibility(true, true);

	SpawnEffects(Settings->ChestAppearEffects);
	PlaySound(Settings->ChestAppearSound);

	// 놓여 있는 동안 도는 이펙트 (빛기둥/반짝이/빛무리)
	for (const FSurvivorChestEffect& Effect : Settings->ChestIdleEffects)
	{
		UFXSystemAsset* System = SurvivorFxUtil::Load(Effect.Effect);
		if (!System)
		{
			continue;
		}
		UFXSystemComponent* Component = SurvivorFxUtil::SpawnAttached(System, Root, NAME_None, Effect.Offset, FRotator::ZeroRotator,
			FVector(Effect.Scale), EAttachLocation::KeepRelativeOffset, false);
		if (Component)
		{
			IdleEffects.Add(Component);
		}
	}
}

void ASurvivorTreasureChest::UpdateIdleMotion(float DeltaSeconds, float HeightScale, float LightScale)
{
	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	MotionTime += DeltaSeconds;
	SpinYaw = FMath::Fmod(SpinYaw + Settings->ChestSpinSpeed * DeltaSeconds, 360.f);

	// 제자리에서 돌며 위아래로
	const float Bob = Settings->ChestBobHeight * FMath::Sin(MotionTime * 2.f * PI / FMath::Max(Settings->ChestBobPeriod, 0.1f));
	MeshPivot->SetRelativeLocationAndRotation(FVector(0.f, 0.f, (Settings->ChestHoverHeight + Bob) * HeightScale), FRotator(0.f, SpinYaw, 0.f));

	// 맥박처럼 밝아지는 조명
	const float Pulse = 1.f + Settings->ChestLightPulse * FMath::Sin(MotionTime * 2.f * PI / SurvivorTreasureChestPrivate::LightPulsePeriod);
	Light->SetIntensity(FMath::Max(Settings->ChestLightIntensity * Pulse * LightScale, 0.f));

	// 한 번 재생하고 끝나는 이펙트는 다시 켠다 (사라지는 중에는 그대로 둔다)
	if (State != EChestState::Vanishing)
	{
		for (UFXSystemComponent* Effect : IdleEffects)
		{
			if (Effect && !Effect->IsActive())
			{
				Effect->Activate(true);
			}
		}
	}
}

void ASurvivorTreasureChest::StartOpen(APawn* Player)
{
	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	State = EChestState::Opening;
	StateTime = 0.f;

	SpawnEffects(Settings->ChestOpenEffects);
	PlaySound(Settings->ChestOpenSound);

	// 여는 연출 동안 맞지 않게
	if (USurvivorHealthComponent* Health = Player ? Player->FindComponentByClass<USurvivorHealthComponent>() : nullptr)
	{
		if (!Health->IsInvulnerable())
		{
			Health->SetInvulnerable(true);
			InvulnerableHealth = Health;
		}
	}
}

void ASurvivorTreasureChest::FinishOpen()
{
	if (State == EChestState::Vanishing)
	{
		return;
	}

	SetPlayerInvulnerable(false);
	State = EChestState::Vanishing;
	StateTime = 0.f;
	for (UFXSystemComponent* Effect : IdleEffects)
	{
		if (Effect)
		{
			Effect->Deactivate();
		}
	}
}

void ASurvivorTreasureChest::SetPlayerInvulnerable(bool bInvulnerable)
{
	if (bInvulnerable)
	{
		return; // 켜는 것은 StartOpen 에서 (원래 무적이 아니었을 때만)
	}

	// 우리가 켠 무적만 끈다. 그 사이 판이 끝났으면 (스테이지 클리어 무적) 그대로 둔다
	if (USurvivorHealthComponent* Health = InvulnerableHealth.Get())
	{
		const ASurvivorPlayerController* PlayerController = SurvivorTreasureChestPrivate::GetLocalPlayerController(GetWorld());
		if (!(PlayerController && PlayerController->IsRunOver()))
		{
			Health->SetInvulnerable(false);
		}
	}
	InvulnerableHealth.Reset();
}

void ASurvivorTreasureChest::SpawnEffects(const TArray<FSurvivorChestEffect>& Effects)
{
	UWorld* World = GetWorld();
	for (const FSurvivorChestEffect& Effect : Effects)
	{
		if (UFXSystemAsset* System = SurvivorFxUtil::Load(Effect.Effect))
		{
			SurvivorFxUtil::SpawnAtLocation(World, System, GetActorLocation() + Effect.Offset, FRotator::ZeroRotator, FVector(Effect.Scale));
		}
	}
}

void ASurvivorTreasureChest::PlaySound(const FSoftObjectPath& SoundPath) const
{
	if (USoundBase* Sound = SoundPath.IsValid() ? Cast<USoundBase>(SoundPath.TryLoad()) : nullptr)
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}
