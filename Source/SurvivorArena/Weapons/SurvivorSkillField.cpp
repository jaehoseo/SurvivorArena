// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorSkillField.h"

#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SurvivorMonster.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "Weapons/SurvivorWeaponComponent.h"
#include "Weapons/SurvivorWeaponSettings.h"

namespace SurvivorSkillFieldPrivate
{
	/** 감속은 이 간격으로 다시 건다. 장판을 벗어나면 SlowLinger 뒤 풀린다 */
	const float SlowCheckInterval = 0.2f;
	const float SlowLinger = 0.3f;

	/** 몬스터 중심(캡슐 가운데)과 장판 바닥의 높이 차이 최소 허용 (cm) */
	const float MinHeightTolerance = 300.f;

	/** 한 프레임에 밀린 틱을 이만큼까지만 처리 (프레임이 크게 튀었을 때) */
	const int32 MaxTicksPerFrame = 3;
}

UFXSystemAsset* SurvivorFxUtil::Resolve(const FSoftObjectPath& Path)
{
	return Path.IsValid() ? Cast<UFXSystemAsset>(Path.ResolveObject()) : nullptr;
}

UFXSystemAsset* SurvivorFxUtil::Load(const FSoftObjectPath& Path)
{
	return Path.IsValid() ? Cast<UFXSystemAsset>(Path.TryLoad()) : nullptr;
}

bool SurvivorFxUtil::IsLooping(UFXSystemAsset* System)
{
	if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(System))
	{
		return Niagara->IsLooping();
	}
	if (UParticleSystem* Cascade = Cast<UParticleSystem>(System))
	{
		return Cascade->IsLooping();
	}
	return false;
}

UFXSystemComponent* SurvivorFxUtil::SpawnAtLocation(const UObject* WorldContext, UFXSystemAsset* System, const FVector& Location,
	const FRotator& Rotation, const FVector& Scale, bool bAutoDestroy, bool bAutoActivate, bool bPooled)
{
	if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(System))
	{
		return UNiagaraFunctionLibrary::SpawnSystemAtLocation(WorldContext, Niagara, Location, Rotation, Scale, bAutoDestroy, bAutoActivate,
			bPooled ? ENCPoolMethod::AutoRelease : ENCPoolMethod::None, true);
	}
	if (UParticleSystem* Cascade = Cast<UParticleSystem>(System))
	{
		return UGameplayStatics::SpawnEmitterAtLocation(WorldContext, Cascade, Location, Rotation, Scale, bAutoDestroy,
			bPooled ? EPSCPoolMethod::AutoRelease : EPSCPoolMethod::None, bAutoActivate);
	}
	return nullptr;
}

UFXSystemComponent* SurvivorFxUtil::SpawnAttached(UFXSystemAsset* System, USceneComponent* AttachTo, FName Socket, const FVector& Location,
	const FRotator& Rotation, const FVector& Scale, EAttachLocation::Type LocationType, bool bAutoDestroy, bool bAutoActivate, bool bPooled)
{
	if (!AttachTo)
	{
		return nullptr;
	}

	// 소켓 뼈에 배율이 있으면(KayKit 뿌리 x100) 상대 위치/배율도 그만큼 커지므로 나눈다 (KeepWorldPosition 은 엔진이 월드 기준으로 맞춘다)
	FVector RelativeLocation = Location;
	FVector RelativeScale = Scale;
	if (!Socket.IsNone() && (LocationType == EAttachLocation::KeepRelativeOffset || LocationType == EAttachLocation::SnapToTarget))
	{
		const FVector BoneScale = GetSocketBoneScale(AttachTo, Socket);
		RelativeScale = Scale / BoneScale;
		if (LocationType == EAttachLocation::KeepRelativeOffset)
		{
			RelativeLocation = Location / BoneScale;
		}
	}

	if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(System))
	{
		return UNiagaraFunctionLibrary::SpawnSystemAttached(Niagara, AttachTo, Socket, RelativeLocation, Rotation, RelativeScale, LocationType,
			bAutoDestroy, bPooled ? ENCPoolMethod::AutoRelease : ENCPoolMethod::None, bAutoActivate, true);
	}
	if (UParticleSystem* Cascade = Cast<UParticleSystem>(System))
	{
		return UGameplayStatics::SpawnEmitterAttached(Cascade, AttachTo, Socket, RelativeLocation, Rotation, RelativeScale, LocationType,
			bAutoDestroy, bPooled ? EPSCPoolMethod::AutoRelease : EPSCPoolMethod::None, bAutoActivate);
	}
	return nullptr;
}

FVector SurvivorFxUtil::GetSocketBoneScale(const USceneComponent* Parent, FName Socket)
{
	const USkinnedMeshComponent* Skinned = Cast<USkinnedMeshComponent>(Parent);
	if (!Skinned || !Skinned->SkeletalMesh || Socket.IsNone())
	{
		return FVector::OneVector;
	}

	// 소켓 자체의 배율은 일부러 정한 값일 수 있으므로 빼고, 뼈 사슬의 기준 자세 배율만 곱한다
PRAGMA_DISABLE_DEPRECATION_WARNINGS
	const FReferenceSkeleton& RefSkeleton = Skinned->SkeletalMesh->RefSkeleton;
PRAGMA_ENABLE_DEPRECATION_WARNINGS
	const TArray<FTransform>& RefPose = RefSkeleton.GetRefBonePose();
	FVector BoneScale(1.f);
	for (int32 Index = RefSkeleton.FindBoneIndex(Skinned->GetSocketBoneName(Socket)); RefPose.IsValidIndex(Index);
		Index = RefSkeleton.GetParentIndex(Index))
	{
		BoneScale *= RefPose[Index].GetScale3D();
	}
	if (FMath::Abs(BoneScale.X) < KINDA_SMALL_NUMBER || FMath::Abs(BoneScale.Y) < KINDA_SMALL_NUMBER || FMath::Abs(BoneScale.Z) < KINDA_SMALL_NUMBER)
	{
		return FVector::OneVector;
	}
	return BoneScale;
}

void SurvivorFxUtil::ApplyParams(UFXSystemComponent* FxComponent, const TArray<FSurvivorFxParam>& Params)
{
	UNiagaraComponent* Component = Cast<UNiagaraComponent>(FxComponent);
	if (!Component)
	{
		return;
	}

	for (const FSurvivorFxParam& Param : Params)
	{
		if (Param.Name.IsEmpty())
		{
			continue;
		}

		const FName Name(*Param.Name);
		const FLinearColor& Value = Param.Value;
		if (Param.Type == TEXT("Float"))
		{
			Component->SetVariableFloat(Name, Value.R);
		}
		else if (Param.Type == TEXT("Vector2D"))
		{
			Component->SetVariableVec2(Name, FVector2D(Value.R, Value.G));
		}
		else if (Param.Type == TEXT("Vector"))
		{
			Component->SetVariableVec3(Name, FVector(Value.R, Value.G, Value.B));
		}
		else
		{
			Component->SetVariableLinearColor(Name, Value);
		}
	}
}

ASurvivorSkillField::ASurvivorSkillField()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // Init() 에서 켠다

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void ASurvivorSkillField::Init(const FSurvivorSkillFieldData& InData, const FSurvivorSkillFieldParams& Params)
{
	using namespace SurvivorSkillFieldPrivate;

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	Data = InData;
	WeaponComponent = Params.WeaponComponent;
	WeaponId = Params.WeaponId;
	Power = Params.Power;

	const float RangeScale = FMath::Max(Params.RangeScale, 0.01f);
	ScaledRange.Reset(Data.Range.Num());
	float OuterRange = 0.f;
	for (float Value : Data.Range)
	{
		ScaledRange.Add(Value * RangeScale);
		OuterRange = FMath::Max(OuterRange, Value * RangeScale);
	}
	HeightTolerance = FMath::Max(OuterRange, MinHeightTolerance);

	RemainingLife = FMath::Max(Data.LifeTimeMs / 1000.f * FMath::Max(Params.DurationScale, 0.01f), 0.1f);
	TickInterval = FMath::Max(Data.TickMs / 1000.f, 0.1f);
	DamageTimer = TickInterval; // 첫 피해는 한 틱 뒤
	SlowTimer = 0.f;
	bExpired = false;

	// 장판 FX (보통 반복 FX): 장판 크기만큼 키운다
	if (UFXSystemAsset* System = SurvivorFxUtil::Resolve(Data.FxPath))
	{
		FxComponent = SurvivorFxUtil::SpawnAttached(System, Root, NAME_None, Data.FxLocation, Data.FxRotation, FVector(1.f),
			EAttachLocation::KeepRelativeOffset, false, false);
		if (FxComponent)
		{
			FxComponent->SetRelativeScale3D(Data.FxScale * RangeScale);
			SurvivorFxUtil::ApplyParams(FxComponent, Data.FxParams);
			FxComponent->Activate(true);
		}
	}

	if (USoundBase* Sound = Cast<USoundBase>(Data.SoundPath.ResolveObject()))
	{
		SoundComponent = UGameplayStatics::SpawnSoundAttached(Sound, Root, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
			true, Settings->CastSoundVolume);
	}

	SetActorTickEnabled(true);
}

void ASurvivorSkillField::Tick(float DeltaSeconds)
{
	using namespace SurvivorSkillFieldPrivate;

	Super::Tick(DeltaSeconds);

	if (bExpired)
	{
		return;
	}

	if (Data.MoveSpeedScale < 1.f - KINDA_SMALL_NUMBER)
	{
		SlowTimer -= DeltaSeconds;
		if (SlowTimer <= 0.f)
		{
			SlowTimer = SlowCheckInterval;
			ApplySlowTick();
		}
	}

	if (Data.TickDamagePermil > 0)
	{
		DamageTimer -= DeltaSeconds;
		for (int32 TickCount = 0; DamageTimer <= 0.001f && TickCount < MaxTicksPerFrame; ++TickCount)
		{
			DamageTimer += TickInterval;
			ApplyDamageTick();
		}
		DamageTimer = FMath::Max(DamageTimer, 0.f);
	}

	RemainingLife -= DeltaSeconds;
	if (RemainingLife <= 0.f)
	{
		Expire();
	}
}

bool ASurvivorSkillField::IsInside(const FVector& Location, float Radius) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Location);
	if (FMath::Abs(Local.Z) > HeightTolerance)
	{
		return false;
	}

	const float Distance = FVector2D(Local.X, Local.Y).Size();
	if (Data.Shape == TEXT("Box"))
	{
		// 사각형: 반폭 = Range[0] (좌우, 로컬 Y), 반길이 = Range[1] (앞뒤, 로컬 X)
		const float HalfWidth = GetScaledRange(0);
		const float HalfLength = ScaledRange.Num() > 1 ? GetScaledRange(1) : HalfWidth;
		return FMath::Abs(Local.Y) <= HalfWidth + Radius && FMath::Abs(Local.X) <= HalfLength + Radius;
	}

	if (Data.Shape == TEXT("Ring"))
	{
		// [안쪽 원 반경(포함), 바깥 고리 시작(제외), 바깥 고리 끝]
		const float InnerRadius = GetScaledRange(0);
		if (InnerRadius > 0.f && Distance <= InnerRadius + Radius)
		{
			return true;
		}
		return Distance > GetScaledRange(1) - Radius && Distance <= GetScaledRange(2) + Radius;
	}

	return Distance <= GetScaledRange(0) + Radius;
}

void ASurvivorSkillField::GatherVictims(TArray<ASurvivorMonster*>& OutVictims, int32 MaxCount) const
{
	OutVictims.Reset();
	UWorld* World = GetWorld();
	if (!World || MaxCount <= 0)
	{
		return;
	}

	const FVector Center = GetActorLocation();
	TArray<TPair<float, ASurvivorMonster*>> Found;
	for (TActorIterator<ASurvivorMonster> It(World); It; ++It)
	{
		ASurvivorMonster* Monster = *It;
		if (!IsValid(Monster) || !Monster->IsAlive())
		{
			continue;
		}

		// 높이는 몸 가운데 기준 (캡슐이 몸보다 높은 보스도 장판 높이 허용 범위 안에)
		const FVector MonsterLocation = Monster->GetBodyCenter();
		if (IsInside(MonsterLocation, Monster->GetCapsuleComponent()->GetScaledCapsuleRadius()))
		{
			Found.Emplace(FVector::DistSquared2D(Center, MonsterLocation), Monster);
		}
	}

	Found.Sort([](const TPair<float, ASurvivorMonster*>& A, const TPair<float, ASurvivorMonster*>& B)
	{
		return A.Key < B.Key;
	});

	const int32 Count = FMath::Min(Found.Num(), MaxCount);
	OutVictims.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		OutVictims.Add(Found[Index].Value);
	}
}

void ASurvivorSkillField::ApplyDamageTick()
{
	USurvivorWeaponComponent* OwnerWeapons = WeaponComponent.Get();
	const FSurvivorWeaponDefinition* Definition = FSurvivorSkillDatabase::Get().FindWeapon(WeaponId);
	if (!OwnerWeapons || !Definition)
	{
		return;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const int32 DataLimit = Data.MaxTargets > 0 ? Data.MaxTargets : MAX_int32;
	TArray<ASurvivorMonster*> Victims;
	GatherVictims(Victims, FMath::Min(DataLimit, FMath::Max(Settings->MaxFieldTargetsPerTick, 1)));
	if (Victims.Num() == 0)
	{
		return;
	}

	const float Permil = Data.TickDamagePermil * Settings->FieldDamageScale;
	for (int32 Index = 0; Index < Victims.Num(); ++Index)
	{
		const bool bShowHitEffect = Index < Settings->MaxFieldHitEffectsPerTick;
		OwnerWeapons->ApplyFieldDamage(*Definition, Power, Permil, Victims[Index], bShowHitEffect ? Data.TickHitFxPath : FSoftObjectPath());
	}

	if (USoundBase* Sound = Cast<USoundBase>(Data.TickHitSoundPath.ResolveObject()))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), Settings->HitSoundVolume);
	}
}

void ASurvivorSkillField::ApplySlowTick()
{
	using namespace SurvivorSkillFieldPrivate;

	TArray<ASurvivorMonster*> Victims;
	GatherVictims(Victims, MAX_int32);
	for (ASurvivorMonster* Monster : Victims)
	{
		Monster->ApplySlow(Data.MoveSpeedScale, SlowCheckInterval + SlowLinger);
	}
}

void ASurvivorSkillField::Expire()
{
	if (bExpired)
	{
		return;
	}
	bExpired = true;
	SetActorTickEnabled(false);

	if (FxComponent)
	{
		FxComponent->Deactivate();
	}
	if (SoundComponent)
	{
		SoundComponent->FadeOut(0.5f, 0.f);
	}
	SetLifeSpan(FMath::Max(USurvivorWeaponSettings::Get()->FieldFadeOutTime, 0.1f));
}
