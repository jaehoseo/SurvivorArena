// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorCameraOcclusionComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

namespace SurvivorCameraOcclusionPrivate
{
	// 플레이어 MPC 파라미터 (스스로 뚫는 나무/풀 머티리얼이 읽는다. PlayerParameterCollection 을 정했을 때만)
	const FName PlayerPositionName(TEXT("PlayerPosition"));
	const FName AbsolutePlayerPositionName(TEXT("AbsolutePlayerPosition"));
	const FName FoliageDissolveDistanceName(TEXT("FoliageDissolveDistance"));
	const FName CharacterDissolveDistanceName(TEXT("CharacterDissolveDistance"));

	// OccluderMaterial (M_Occluder, Tools/Common/import_common_art.py) 파라미터
	const FName AlbedoName(TEXT("Albedo"));
	const FName NormalName(TEXT("Normal"));
	const FName OpacityName(TEXT("Opacity"));
	const FName TintName(TEXT("Tint"));
	const FName RoughnessName(TEXT("Roughness"));

	/** 무늬가 아닌 자리 표시 텍스처 (엔진 기본 텍스처: 흰색/검정/기본 노멀 ...) */
	bool IsPlaceholderTexture(const UTexture* Texture)
	{
		const FString Path = Texture ? Texture->GetPathName() : FString();
		return Path.IsEmpty() || Path.StartsWith(TEXT("/Engine/"));
	}

	/** "Albedo G" → " G", "Albedo B (a=opacity)" → " B", "Albedo" / "Albedo (a=opacity)" → "" (같은 층의 Normal / Albedo Color 를 찾을 때) */
	FString GetLayerSuffix(const FString& ParameterName, const FString& Prefix)
	{
		FString Rest = ParameterName.Mid(Prefix.Len());
		int32 ParenIndex = INDEX_NONE;
		if (Rest.FindChar(TEXT('('), ParenIndex))
		{
			Rest.LeftInline(ParenIndex);
		}
		Rest.TrimEndInline();
		return Rest;
	}

	/**
	 * 같은 단계 안에서 고르는 순서: 이름이 Prefix + Suffix (요청한 층) → 층 순서 기본(Prefix 그대로) > R > G > B > 그 밖.
	 * (버텍스 페인트: 기본 층이 주 무늬, G/B 는 덧칠하는 층)
	 */
	int32 ScoreParameterName(const FString& Name, const FString& Prefix, const FString& Suffix)
	{
		const FString Layer = GetLayerSuffix(Name, Prefix);
		if (!Suffix.IsEmpty() && Layer.Equals(Suffix, ESearchCase::IgnoreCase))
		{
			return 10;
		}
		const FString Letter = Layer.TrimStart();
		if (Letter.IsEmpty())
		{
			return 5;
		}
		if (Letter.Equals(TEXT("R"), ESearchCase::IgnoreCase))
		{
			return 4;
		}
		if (Letter.Equals(TEXT("G"), ESearchCase::IgnoreCase))
		{
			return 3;
		}
		if (Letter.Equals(TEXT("B"), ESearchCase::IgnoreCase))
		{
			return 2;
		}
		return 1;
	}

	/**
	 * Material 에서 이름이 Prefix 로 시작하는 2D 텍스처 파라미터 값 (자리 표시 텍스처는 건너뜀). 고르는 순서:
	 * 1) 머티리얼 인스턴스가 직접 바꾼 값 (자기부터 부모 쪽으로) → 2) 그 밖의 파라미터 (기본값 포함).
	 * 같은 단계 안에서는 ScoreParameterName 이 큰 것. OutName = 고른 파라미터 이름.
	 * 층이 있는 이름 예: Albedo / Albedo (a=opacity) / Albedo G / Albedo B / Normal / Normal G ...
	 * (버텍스 페인트 머티리얼은 실제 무늬가 G/B 층에 있고 기본 층은 흰색 기본값일 수 있다). 텍스처 배열은 못 쓴다
	 */
	UTexture* FindTextureParameter(const UMaterialInterface* Material, const FString& Prefix, const FString& Suffix, FString* OutName = nullptr)
	{
		UTexture* Best = nullptr;
		int32 BestScore = 0;
		FString BestName;
		auto Consider = [&](const FString& Name, UTexture* Texture)
		{
			if (!Name.StartsWith(Prefix, ESearchCase::IgnoreCase) || !Cast<UTexture2D>(Texture) || IsPlaceholderTexture(Texture))
			{
				return;
			}
			const int32 Score = ScoreParameterName(Name, Prefix, Suffix);
			if (Score > BestScore)
			{
				Best = Texture;
				BestScore = Score;
				BestName = Name;
			}
		};

		// 1) 인스턴스가 바꾼 값
		for (const UMaterialInterface* Current = Material; Current;)
		{
			const UMaterialInstance* Instance = Cast<UMaterialInstance>(Current);
			if (!Instance)
			{
				break;
			}
			for (const FTextureParameterValue& Value : Instance->TextureParameterValues)
			{
				Consider(Value.ParameterInfo.Name.ToString(), Value.ParameterValue);
			}
			if (Best)
			{
				break;
			}
			Current = Instance->Parent;
		}

		// 2) 모든 파라미터 (부모 머티리얼의 기본값 포함)
		if (!Best)
		{
			TArray<FMaterialParameterInfo> Infos;
			TArray<FGuid> Ids;
			Material->GetAllTextureParameterInfo(Infos, Ids);
			for (const FMaterialParameterInfo& Info : Infos)
			{
				UTexture* Texture = nullptr;
				if (Material->GetTextureParameterValue(Info, Texture))
				{
					Consider(Info.Name.ToString(), Texture);
				}
			}
		}

		if (OutName)
		{
			*OutName = BestName;
		}
		return Best;
	}
}

USurvivorCameraOcclusionComponent::USurvivorCameraOcclusionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// 카메라가 이번 프레임 위치로 갱신된 다음 (UWorld::Tick 의 UpdateCameraManager 뒤)
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

	OccluderMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Art/Common/Materials/M_Occluder.M_Occluder")));
	// 원래 머티리얼에서 무늬/노멀 텍스처 파라미터를 찾을 이름 (앞부분, 앞에 있는 것부터): 로우폴리(BaseColor), Paragon 등
	AlbedoParameterPrefixes = { TEXT("Albedo"), TEXT("BaseColor"), TEXT("Base Color"), TEXT("Diffuse"), TEXT("Color") };
	NormalParameterPrefixes = { TEXT("Normal") };
}

void USurvivorCameraOcclusionComponent::BeginPlay()
{
	Super::BeginPlay();

	LoadedCollection = PlayerParameterCollection.LoadSynchronous();
	LoadedOccluderMaterial = OccluderMaterial.LoadSynchronous();

	SelfDitheringBaseMaterials.Reset();
	for (const TSoftObjectPtr<UMaterialInterface>& SoftMaterial : SelfDitheringMaterials)
	{
		UMaterialInterface* Material = SoftMaterial.LoadSynchronous();
		if (UMaterial* BaseMaterial = Material ? Material->GetMaterial() : nullptr)
		{
			SelfDitheringBaseMaterials.AddUnique(BaseMaterial);
		}
	}

	// 스스로 뚫는 머티리얼이 쓰는 거리 (시작할 때 한 번)
	UWorld* World = GetWorld();
	UMaterialParameterCollectionInstance* CollectionInstance = (World && LoadedCollection) ? World->GetParameterCollectionInstance(LoadedCollection) : nullptr;
	if (CollectionInstance)
	{
		CollectionInstance->SetScalarParameterValue(SurvivorCameraOcclusionPrivate::FoliageDissolveDistanceName, FoliageDissolveDistance);
		CollectionInstance->SetScalarParameterValue(SurvivorCameraOcclusionPrivate::CharacterDissolveDistanceName, CharacterDissolveDistance);
	}
}

void USurvivorCameraOcclusionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreAll();
	Super::EndPlay(EndPlayReason);
}

void USurvivorCameraOcclusionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	for (FSurvivorFadedOccluder& Occluder : Occluders)
	{
		Occluder.bOccluding = false;
	}

	FVector CameraLocation;
	FVector PlayerLocation;
	if (GetViewPoints(CameraLocation, PlayerLocation))
	{
		UpdateParameterCollection(CameraLocation, PlayerLocation);
		if (bFadeOccluders && LoadedOccluderMaterial)
		{
			FindOccluders(CameraLocation, PlayerLocation);
		}
	}

	UpdateFades(DeltaTime);
}

bool USurvivorCameraOcclusionComponent::GetViewPoints(FVector& OutCameraLocation, FVector& OutPlayerLocation) const
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const APlayerController* PlayerController = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;
	if (!PlayerController || !PlayerController->IsLocalController() || !PlayerController->PlayerCameraManager)
	{
		return false;
	}

	OutCameraLocation = PlayerController->PlayerCameraManager->GetCameraLocation();
	OutPlayerLocation = OwnerPawn->GetActorLocation();
	return true;
}

void USurvivorCameraOcclusionComponent::UpdateParameterCollection(const FVector& CameraLocation, const FVector& PlayerLocation) const
{
	using namespace SurvivorCameraOcclusionPrivate;

	UWorld* World = GetWorld();
	UMaterialParameterCollectionInstance* CollectionInstance = (World && LoadedCollection) ? World->GetParameterCollectionInstance(LoadedCollection) : nullptr;
	if (!CollectionInstance)
	{
		return;
	}

	CollectionInstance->SetVectorParameterValue(AbsolutePlayerPositionName, FLinearColor(PlayerLocation));

	// 카메라 기준 플레이어 위치 + a = -1/거리² (머티리얼이 카메라→플레이어 선분 위의 가장 가까운 점을 구할 때 쓴다)
	const FVector CameraToPlayer = PlayerLocation - CameraLocation;
	const float DistanceSquared = FVector::DotProduct(CameraToPlayer, CameraToPlayer);
	CollectionInstance->SetVectorParameterValue(PlayerPositionName,
		FLinearColor(CameraToPlayer.X, CameraToPlayer.Y, CameraToPlayer.Z, FMath::IsNearlyZero(DistanceSquared) ? 0.f : -1.f / DistanceSquared));
}

void USurvivorCameraOcclusionComponent::FindOccluders(const FVector& CameraLocation, const FVector& PlayerLocation)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SurvivorCameraOcclusion), false, GetOwner());

	// 오브젝트 타입 스윕은 막히는 것과 상관없이 걸린 것을 모두 돌려준다
	// 플레이어 몸 앞에서 멈춘다: 플레이어가 닿아 있는 벽(옆이나 앞)은 카메라와 플레이어 사이에 있지 않은데도
	// 스윕 끝의 구에 걸려 집 전체가 흐려지던 문제
	const float Clearance = GetOwner()->GetSimpleCollisionRadius() + ProbeRadius + PlayerClearance;
	const FVector CameraToPlayer = PlayerLocation - CameraLocation;
	const float Distance = CameraToPlayer.Size();
	if (Distance <= Clearance)
	{
		return;
	}
	const FVector SweepEnd = PlayerLocation - CameraToPlayer / Distance * Clearance;

	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, CameraLocation, SweepEnd, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(ProbeRadius), QueryParams);

	for (const FHitResult& Hit : Hits)
	{
		UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Hit.GetComponent());
		if (!Mesh || Mesh->IsA<UInstancedStaticMeshComponent>() || !Mesh->IsVisible() || Mesh->bHiddenInGame
			|| Cast<APawn>(Mesh->GetOwner()) || IgnoredMeshes.Contains(Mesh))
		{
			continue;
		}

		FSurvivorFadedOccluder* Occluder = Occluders.FindByPredicate([Mesh](const FSurvivorFadedOccluder& Item)
		{
			return Item.Component.Get() == Mesh;
		});
		if (!Occluder)
		{
			FSurvivorFadedOccluder NewOccluder;
			if (!InitOccluder(NewOccluder, Mesh))
			{
				IgnoredMeshes.Add(Mesh); // 모든 칸이 스스로 뚫는 머티리얼
				continue;
			}
			Occluder = &Occluders[Occluders.Add(NewOccluder)];
		}
		Occluder->bOccluding = true;
	}
}

bool USurvivorCameraOcclusionComponent::InitOccluder(FSurvivorFadedOccluder& Occluder, UStaticMeshComponent* Mesh)
{
	using namespace SurvivorCameraOcclusionPrivate;

	const int32 NumMaterials = Mesh->GetNumMaterials();
	Occluder.Component = Mesh;
	Occluder.OriginalMaterials.SetNumZeroed(NumMaterials);
	Occluder.FadeMaterials.SetNumZeroed(NumMaterials);

	bool bAnyFade = false;
	for (int32 MaterialIndex = 0; MaterialIndex < NumMaterials; ++MaterialIndex)
	{
		UMaterialInterface* Original = Mesh->GetMaterial(MaterialIndex);
		Occluder.OriginalMaterials[MaterialIndex] = Original;
		if (!Original || IsSelfDithering(Original))
		{
			continue;
		}

		UMaterialInstanceDynamic* FadeMaterial = UMaterialInstanceDynamic::Create(LoadedOccluderMaterial, this);
		if (!FadeMaterial)
		{
			continue;
		}
		// 무늬 (버텍스 페인트면 실제로 쓰인 층) + 같은 층의 노멀/색
		FString AlbedoParameter;
		FString AlbedoPrefix;
		UTexture* Albedo = nullptr;
		for (const FString& Prefix : AlbedoParameterPrefixes)
		{
			Albedo = FindTextureParameter(Original, Prefix, FString(), &AlbedoParameter);
			if (Albedo)
			{
				AlbedoPrefix = Prefix;
				break;
			}
		}
		const FString LayerSuffix = Albedo ? GetLayerSuffix(AlbedoParameter, AlbedoPrefix) : FString();
		if (Albedo)
		{
			FadeMaterial->SetTextureParameterValue(AlbedoName, Albedo);
		}
		for (const FString& Prefix : NormalParameterPrefixes)
		{
			if (UTexture* Normal = FindTextureParameter(Original, Prefix, LayerSuffix))
			{
				FadeMaterial->SetTextureParameterValue(NormalName, Normal);
				break;
			}
		}

		// 원래 머티리얼의 색 곱하기 파라미터 ("<무늬 이름> Color<층>" 또는 Tint)
		FLinearColor Tint = Albedo ? OccluderTint : OccluderTint * OccluderFallbackColor;
		FLinearColor AlbedoColor;
		if (Albedo && (Original->GetVectorParameterValue(FMaterialParameterInfo(FName(*(AlbedoPrefix + TEXT(" Color") + LayerSuffix))), AlbedoColor)
			|| Original->GetVectorParameterValue(FMaterialParameterInfo(TintName), AlbedoColor)))
		{
			Tint *= AlbedoColor;
		}
		Tint.A = 1.f;
		FadeMaterial->SetVectorParameterValue(TintName, Tint);
		FadeMaterial->SetScalarParameterValue(RoughnessName, OccluderRoughness);
		FadeMaterial->SetScalarParameterValue(OpacityName, 1.f);

		Occluder.FadeMaterials[MaterialIndex] = FadeMaterial;
		bAnyFade = true;
	}
	return bAnyFade;
}

bool USurvivorCameraOcclusionComponent::IsSelfDithering(const UMaterialInterface* Material) const
{
	const UMaterial* BaseMaterial = Material ? Material->GetMaterial() : nullptr;
	for (const UMaterial* SelfDithering : SelfDitheringBaseMaterials)
	{
		if (SelfDithering && SelfDithering == BaseMaterial)
		{
			return true;
		}
	}
	return false;
}

void USurvivorCameraOcclusionComponent::UpdateFades(float DeltaTime)
{
	const float Step = FadeTime > KINDA_SMALL_NUMBER ? DeltaTime / FadeTime : 1.f;
	for (int32 Index = Occluders.Num() - 1; Index >= 0; --Index)
	{
		FSurvivorFadedOccluder& Occluder = Occluders[Index];
		if (!Occluder.Component.IsValid())
		{
			Occluders.RemoveAtSwap(Index); // 스트리밍 레벨이 내려가 메시가 없어졌다
			continue;
		}

		Occluder.Fade = FMath::Clamp(Occluder.Fade + (Occluder.bOccluding ? Step : -Step), 0.f, 1.f);
		if (!Occluder.bOccluding && Occluder.Fade <= 0.f)
		{
			Restore(Occluder);
			Occluders.RemoveAtSwap(Index);
			continue;
		}
		ApplyFade(Occluder);
	}
}

void USurvivorCameraOcclusionComponent::ApplyFade(FSurvivorFadedOccluder& Occluder)
{
	UStaticMeshComponent* Mesh = Occluder.Component.Get();
	if (!Mesh || (Occluder.bApplied && Occluder.AppliedFade == Occluder.Fade))
	{
		return;
	}

	// 원래 머티리얼(불투명)에서 반투명으로 바뀌는 순간이 튀지 않게 불투명도 1 에서 시작한다
	const float Opacity = FMath::Lerp(1.f, OccluderOpacity, Occluder.Fade);
	for (int32 MaterialIndex = 0; MaterialIndex < Occluder.FadeMaterials.Num(); ++MaterialIndex)
	{
		UMaterialInstanceDynamic* FadeMaterial = Occluder.FadeMaterials[MaterialIndex];
		if (!FadeMaterial)
		{
			continue;
		}
		FadeMaterial->SetScalarParameterValue(SurvivorCameraOcclusionPrivate::OpacityName, Opacity);
		if (!Occluder.bApplied)
		{
			Mesh->SetMaterial(MaterialIndex, FadeMaterial);
		}
	}
	Occluder.bApplied = true;
	Occluder.AppliedFade = Occluder.Fade;
}

void USurvivorCameraOcclusionComponent::Restore(FSurvivorFadedOccluder& Occluder)
{
	UStaticMeshComponent* Mesh = Occluder.Component.Get();
	if (!Mesh || !Occluder.bApplied)
	{
		return;
	}

	for (int32 MaterialIndex = 0; MaterialIndex < Occluder.FadeMaterials.Num(); ++MaterialIndex)
	{
		if (Occluder.FadeMaterials[MaterialIndex] && Occluder.OriginalMaterials.IsValidIndex(MaterialIndex))
		{
			Mesh->SetMaterial(MaterialIndex, Occluder.OriginalMaterials[MaterialIndex]);
		}
	}
	Occluder.bApplied = false;
}

void USurvivorCameraOcclusionComponent::RestoreAll()
{
	for (FSurvivorFadedOccluder& Occluder : Occluders)
	{
		Restore(Occluder);
	}
	Occluders.Reset();
	IgnoredMeshes.Reset();
}
