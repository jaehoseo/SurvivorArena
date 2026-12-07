// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorPickupSubsystem.h"

#include "CollisionQueryParams.h"
#include "Components/MaterialBillboardComponent.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Pickups/SurvivorPickupSettings.h"
#include "Progression/SurvivorExperienceComponent.h"
#include "Sound/SoundBase.h"
#include "Stats/SurvivorHealthComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorPickup, Log, All);

namespace SurvivorPickupPrivate
{
	/** 로컬 플레이어가 조종하는 폰 */
	APawn* FindLocalPlayerPawn(const UWorld* World)
	{
		const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? PlayerController->GetPawn() : nullptr;
	}

	/** Survivor.Pickup.Drop <Exp|Magnet|Food> [경험치]: 플레이어 앞 4m 에 떨어뜨린다 */
	void HandleDropCommand(const TArray<FString>& Args, UWorld* World)
	{
		USurvivorPickupSubsystem* Pickups = World ? World->GetSubsystem<USurvivorPickupSubsystem>() : nullptr;
		const APawn* Player = FindLocalPlayerPawn(World);
		if (!Pickups || !Player)
		{
			UE_LOG(LogSurvivorPickup, Warning, TEXT("Survivor.Pickup.Drop: 게임 중인 플레이어 캐릭터가 없습니다."));
			return;
		}

		const FString Kind = Args.Num() > 0 ? Args[0] : FString(TEXT("Exp"));
		const FVector Location = Player->GetActorLocation() + Player->GetActorForwardVector() * 400.f;
		if (Kind.Equals(TEXT("Magnet"), ESearchCase::IgnoreCase))
		{
			Pickups->SpawnItem(ESurvivorPickupType::Magnet, Location);
		}
		else if (Kind.Equals(TEXT("Food"), ESearchCase::IgnoreCase))
		{
			Pickups->SpawnItem(ESurvivorPickupType::Food, Location);
		}
		else
		{
			Pickups->SpawnExperience(Location, Args.Num() > 1 ? FMath::Max(FCString::Atoi(*Args[1]), 1) : 1);
		}
		UE_LOG(LogSurvivorPickup, Display, TEXT("Survivor.Pickup.Drop %s -> 아이템 %d개"), *Kind, Pickups->GetNumPickups());
	}

	void HandleMagnetCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (USurvivorPickupSubsystem* Pickups = World ? World->GetSubsystem<USurvivorPickupSubsystem>() : nullptr)
		{
			Pickups->AttractAllExperience();
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs DropCommand(
		TEXT("Survivor.Pickup.Drop"),
		TEXT("아이템을 플레이어 앞에 떨어뜨린다 (테스트용). 예: Survivor.Pickup.Drop Exp 30 / Survivor.Pickup.Drop Magnet / Survivor.Pickup.Drop Food"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleDropCommand));

	static FAutoConsoleCommandWithWorldAndArgs MagnetCommand(
		TEXT("Survivor.Pickup.Magnet"),
		TEXT("맵의 모든 경험치 보석을 끌어온다 (테스트용, 자석과 같다)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleMagnetCommand));
}

bool USurvivorPickupSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USurvivorPickupSubsystem::Deinitialize()
{
	Pickups.Reset();
	SpriteMaterials.Reset();
	LoadedSounds.Reset();
	Super::Deinitialize();
}

bool USurvivorPickupSubsystem::IsTickable() const
{
	return Pickups.Num() > 0;
}

TStatId USurvivorPickupSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USurvivorPickupSubsystem, STATGROUP_Tickables);
}

void USurvivorPickupSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	APawn* Player = SurvivorPickupPrivate::FindLocalPlayerPawn(World);
	const USurvivorHealthComponent* Health = Player ? Player->FindComponentByClass<USurvivorHealthComponent>() : nullptr;
	const bool bCanCollect = Player && !(Health && Health->IsDead());
	const FVector PlayerLocation = Player ? Player->GetActorLocation() : FVector::ZeroVector;

	const float AttractRadiusSquared = FMath::Square(Settings->AttractRadius);
	const float CollectRadiusSquared = FMath::Square(Settings->CollectRadius);
	const float BobSpeed = 2.f * PI / FMath::Max(Settings->ItemBobPeriod, 0.1f);
	const float Now = World->GetTimeSeconds();

	// 거꾸로 돌면서 빼낸다 (줍는 중에 새 아이템이 뒤에 붙어도 이번 틱에는 건너뛴다)
	for (int32 Index = Pickups.Num() - 1; Index >= 0; --Index)
	{
		ASurvivorPickup* Pickup = Pickups.IsValidIndex(Index) ? Pickups[Index] : nullptr;
		if (!IsValid(Pickup))
		{
			Pickups.RemoveAtSwap(Index);
			continue;
		}

		FVector Location = Pickup->GetActorLocation();
		bool bMoved = false;

		if (bCanCollect)
		{
			FVector ToPlayer = PlayerLocation - Location;
			if (!Pickup->bAttracting && ToPlayer.SizeSquared2D() <= AttractRadiusSquared && FMath::Abs(ToPlayer.Z) <= Settings->MaxHeightDifference)
			{
				StartAttract(*Pickup);
			}

			if (Pickup->bAttracting)
			{
				// 플레이어 (캡슐 가운데) 쪽으로 곧장. 처음엔 반대쪽으로 튀었다가 점점 빨라진다
				Pickup->AttractSpeed = FMath::Min(Pickup->AttractSpeed + Settings->AttractAcceleration * DeltaTime, Settings->MaxAttractSpeed);
				const float Distance = ToPlayer.Size();
				if (Distance > KINDA_SMALL_NUMBER)
				{
					Location += ToPlayer / Distance * FMath::Min(Pickup->AttractSpeed * DeltaTime, Distance);
				}
				bMoved = true;
				ToPlayer = PlayerLocation - Location;
			}

			if (ToPlayer.SizeSquared2D() <= CollectRadiusSquared && FMath::Abs(ToPlayer.Z) <= Settings->MaxHeightDifference)
			{
				Pickups.RemoveAtSwap(Index);
				Collect(*Pickup, *Player);
				continue;
			}
		}

		// 자석/음식은 제자리에서 위아래로 떠다닌다
		if (!Pickup->bAttracting && Pickup->PickupType != ESurvivorPickupType::Experience && Settings->ItemBobHeight > 0.f)
		{
			Location = Pickup->RestLocation + FVector(0.f, 0.f, Settings->ItemBobHeight * FMath::Sin(Now * BobSpeed + Pickup->BobPhase));
			bMoved = true;
		}

		if (bMoved)
		{
			Pickup->SetActorLocation(Location);
		}
	}
}

void USurvivorPickupSubsystem::DropMonsterLoot(const FVector& Location, int32 ExpAmount)
{
	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	if (ExpAmount > 0)
	{
		SpawnExperience(Location, ExpAmount);
	}
	// 0.001 = 0.1%. 자석과 음식은 따로 뽑는다
	if (FMath::FRand() < Settings->MagnetDropChance)
	{
		SpawnItem(ESurvivorPickupType::Magnet, Location);
	}
	if (FMath::FRand() < Settings->FoodDropChance)
	{
		SpawnItem(ESurvivorPickupType::Food, Location);
	}
}

ASurvivorPickup* USurvivorPickupSubsystem::SpawnExperience(const FVector& Location, int32 Amount)
{
	if (Amount <= 0)
	{
		return nullptr;
	}

	// 보석이 MaxExpGems 개를 넘으면 새로 늘리지 않는다 (빨려 오는 중인 보석은 건드리지 않는다):
	//  1) 떨어진 자리 근처(ExpGemMergeRadius)에 보석이 있으면 거기에 더한다
	//  2) 없으면 플레이어에게서 가장 먼 보석을 거둬 그 경험치까지 여기에 새 보석으로.
	//     (예전에는 맵 어디든 가장 가까운 보석에 더해서, 지나온 곳에 남겨 둔 보석이 한도를 채우면
	//      새로 잡은 몬스터의 경험치가 멀리 있는 보석에 붙어 아무리 잡아도 보석이 안 떨어지는 것처럼 보였다)
	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	const APawn* Player = SurvivorPickupPrivate::FindLocalPlayerPawn(GetWorld());
	const FVector FarthestFrom = Player ? Player->GetActorLocation() : Location;

	int32 NumGems = 0;
	ASurvivorPickup* Nearest = nullptr;
	float NearestDistanceSquared = MAX_flt;
	ASurvivorPickup* Farthest = nullptr;
	float FarthestDistanceSquared = -1.f;
	for (ASurvivorPickup* Pickup : Pickups)
	{
		if (!IsValid(Pickup) || Pickup->PickupType != ESurvivorPickupType::Experience)
		{
			continue;
		}
		++NumGems;
		if (Pickup->bAttracting)
		{
			continue;
		}
		const FVector GemLocation = Pickup->GetActorLocation();
		const float DistanceSquared = FVector::DistSquared2D(GemLocation, Location);
		if (DistanceSquared < NearestDistanceSquared)
		{
			NearestDistanceSquared = DistanceSquared;
			Nearest = Pickup;
		}
		const float FromPlayerSquared = FVector::DistSquared2D(GemLocation, FarthestFrom);
		if (FromPlayerSquared > FarthestDistanceSquared)
		{
			FarthestDistanceSquared = FromPlayerSquared;
			Farthest = Pickup;
		}
	}

	if (NumGems >= Settings->MaxExpGems)
	{
		if (Nearest && NearestDistanceSquared <= FMath::Square(Settings->ExpGemMergeRadius))
		{
			Nearest->ExpAmount += Amount;
			ApplyVisual(*Nearest);
			return Nearest;
		}
		if (Farthest)
		{
			Amount += Farthest->ExpAmount;
			Pickups.RemoveSingleSwap(Farthest);
			Farthest->Destroy();
		}
	}
	return SpawnPickup(ESurvivorPickupType::Experience, Location, Amount);
}

ASurvivorPickup* USurvivorPickupSubsystem::SpawnItem(ESurvivorPickupType Type, const FVector& Location)
{
	return Type == ESurvivorPickupType::Experience ? SpawnExperience(Location, 1) : SpawnPickup(Type, Location, 0);
}

ASurvivorPickup* USurvivorPickupSubsystem::SpawnPickup(ESurvivorPickupType Type, const FVector& Location, int32 ExpAmount)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();

	// 몬스터 자리에서 조금 흩어 놓는다
	const float ScatterAngle = FMath::FRandRange(0.f, 2.f * PI);
	const float ScatterDistance = Settings->DropScatter * FMath::Sqrt(FMath::FRand());
	FVector DropLocation = Location + FVector(FMath::Cos(ScatterAngle), FMath::Sin(ScatterAngle), 0.f) * ScatterDistance;

	// 아래 땅 (지형/건물). 못 찾으면 그 높이 그대로
	float GroundZ = DropLocation.Z;
	FHitResult Hit;
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SurvivorPickupGround), false);
	if (World->LineTraceSingleByObjectType(Hit, DropLocation + FVector(0.f, 0.f, 50.f), DropLocation - FVector(0.f, 0.f, 2000.f),
		FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams))
	{
		GroundZ = Hit.ImpactPoint.Z;
	}
	DropLocation.Z = GroundZ;

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASurvivorPickup* Pickup = World->SpawnActor<ASurvivorPickup>(ASurvivorPickup::StaticClass(), FTransform(DropLocation), SpawnParams);
	if (!Pickup)
	{
		return nullptr;
	}

	Pickup->PickupType = Type;
	Pickup->ExpAmount = ExpAmount;
	Pickup->GroundZ = GroundZ;
	Pickup->RestLocation = DropLocation;
	Pickup->BobPhase = FMath::FRandRange(0.f, 2.f * PI);
	ApplyVisual(*Pickup);
	Pickups.Add(Pickup);
	return Pickup;
}

void USurvivorPickupSubsystem::ApplyVisual(ASurvivorPickup& Pickup)
{
	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();

	FSoftObjectPath TexturePath;
	float Size = 50.f;
	switch (Pickup.PickupType)
	{
	case ESurvivorPickupType::Experience:
		if (const FSurvivorExpGemTier* Tier = Settings->FindExpGemTier(Pickup.ExpAmount))
		{
			TexturePath = Tier->Texture;
			Size = Tier->Size;
		}
		break;
	case ESurvivorPickupType::Magnet:
		TexturePath = Settings->MagnetTexture;
		Size = Settings->MagnetSize;
		break;
	case ESurvivorPickupType::Food:
		TexturePath = Settings->FoodTexture;
		Size = Settings->FoodSize;
		break;
	}

	// 판의 크기는 가운데에서 가장자리까지 (반 변)
	TArray<FMaterialSpriteElement> Elements;
	FMaterialSpriteElement& Element = Elements.AddDefaulted_GetRef();
	Element.Material = GetSpriteMaterial(TexturePath);
	Element.bSizeIsInScreenSpace = false;
	Element.BaseSizeX = Size * 0.5f;
	Element.BaseSizeY = Size * 0.5f;
	Pickup.Billboard->SetElements(Elements);

	// 그림 아래쪽이 땅에서 GroundClearance 만큼 뜨게
	Pickup.RestLocation.Z = Pickup.GroundZ + Settings->GroundClearance + Size * 0.5f;
	if (!Pickup.bAttracting)
	{
		Pickup.SetActorLocation(Pickup.RestLocation);
	}
}

void USurvivorPickupSubsystem::StartAttract(ASurvivorPickup& Pickup) const
{
	Pickup.bAttracting = true;
	Pickup.AttractSpeed = -USurvivorPickupSettings::Get()->AttractKickSpeed;
}

void USurvivorPickupSubsystem::AttractAllExperience()
{
	int32 NumAttracted = 0;
	for (ASurvivorPickup* Pickup : Pickups)
	{
		if (IsValid(Pickup) && Pickup->PickupType == ESurvivorPickupType::Experience && !Pickup->bAttracting)
		{
			StartAttract(*Pickup);
			++NumAttracted;
		}
	}
	UE_LOG(LogSurvivorPickup, Log, TEXT("Magnet: %d experience gems attracted."), NumAttracted);
}

void USurvivorPickupSubsystem::Collect(ASurvivorPickup& Pickup, APawn& Player)
{
	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	switch (Pickup.PickupType)
	{
	case ESurvivorPickupType::Experience:
		if (USurvivorExperienceComponent* Experience = Player.FindComponentByClass<USurvivorExperienceComponent>())
		{
			Experience->AddExp(Pickup.ExpAmount);
		}
		// 한꺼번에 먹을 때 소리가 겹치지 않게
		if (const UWorld* World = GetWorld())
		{
			const float Now = World->GetTimeSeconds();
			if (Now - LastExpSoundTime >= Settings->MinExpPickupSoundInterval)
			{
				LastExpSoundTime = Now;
				PlayPickupSound(Settings->ExpPickupSound, Settings->ExpPickupSoundVolume);
			}
		}
		break;

	case ESurvivorPickupType::Magnet:
		AttractAllExperience();
		PlayPickupSound(Settings->MagnetPickupSound, 1.f);
		break;

	case ESurvivorPickupType::Food:
		if (USurvivorHealthComponent* Health = Player.FindComponentByClass<USurvivorHealthComponent>())
		{
			Health->Heal(Settings->FoodHealAmount);
		}
		PlayPickupSound(Settings->FoodPickupSound, 1.f);
		break;
	}

	Pickup.Destroy();
}

UMaterialInterface* USurvivorPickupSubsystem::GetSpriteMaterial(const FSoftObjectPath& TexturePath)
{
	const FName Key(*TexturePath.ToString());
	if (UMaterialInstanceDynamic** Found = SpriteMaterials.Find(Key))
	{
		return *Found;
	}

	const USurvivorPickupSettings* Settings = USurvivorPickupSettings::Get();
	UMaterialInterface* BaseMaterial = Cast<UMaterialInterface>(Settings->SpriteMaterial.TryLoad());
	UTexture* Texture = TexturePath.IsValid() ? Cast<UTexture>(TexturePath.TryLoad()) : nullptr;
	if (!BaseMaterial || !Texture)
	{
		UE_LOG(LogSurvivorPickup, Warning, TEXT("Pickup sprite not found: material '%s', texture '%s'."),
			*Settings->SpriteMaterial.ToString(), *TexturePath.ToString());
	}

	UMaterialInstanceDynamic* Material = BaseMaterial ? UMaterialInstanceDynamic::Create(BaseMaterial, this) : nullptr;
	if (Material && Texture)
	{
		UTexture* DefaultTexture = nullptr;
		if (!BaseMaterial->GetTextureParameterValue(FMaterialParameterInfo(Settings->SpriteTextureParameter), DefaultTexture))
		{
			UE_LOG(LogSurvivorPickup, Warning, TEXT("Pickup material '%s' has no texture parameter '%s' (Survivor Pickups > SpriteTextureParameter)."),
				*BaseMaterial->GetPathName(), *Settings->SpriteTextureParameter.ToString());
		}
		Material->SetTextureParameterValue(Settings->SpriteTextureParameter, Texture);
	}
	SpriteMaterials.Add(Key, Material);
	return Material;
}

USoundBase* USurvivorPickupSubsystem::LoadSound(const FSoftObjectPath& SoundPath)
{
	if (!SoundPath.IsValid())
	{
		return nullptr;
	}
	const FName Key(*SoundPath.ToString());
	if (USoundBase** Found = LoadedSounds.Find(Key))
	{
		return *Found;
	}
	USoundBase* Sound = Cast<USoundBase>(SoundPath.TryLoad());
	LoadedSounds.Add(Key, Sound);
	return Sound;
}

void USurvivorPickupSubsystem::PlayPickupSound(const FSoftObjectPath& SoundPath, float Volume)
{
	if (USoundBase* Sound = LoadSound(SoundPath))
	{
		UGameplayStatics::PlaySound2D(this, Sound, Volume);
	}
}
