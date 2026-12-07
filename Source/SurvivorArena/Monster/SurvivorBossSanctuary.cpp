// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorBossSanctuary.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Monster/SurvivorMonsterSettings.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Weapons/SurvivorSkillField.h"

ASurvivorBossSanctuary::ASurvivorBossSanctuary()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 반복이 아닌 빛기둥 FX 를 다시 켤 때만

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 런타임에 메시를 넣으므로 Movable. 플레이어/몬스터가 뚫고 지나가지 않는 지형지물
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	MeshComponent->SetupAttachment(Root);
	MeshComponent->SetMobility(EComponentMobility::Movable);
	MeshComponent->SetCollisionProfileName(TEXT("BlockAll"));
	MeshComponent->SetGenerateOverlapEvents(false);
	MeshComponent->SetCanEverAffectNavigation(false);

	IdleEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("IdleEffect"));
	IdleEffect->SetupAttachment(Root);
	IdleEffect->SetAutoActivate(false);
	IdleEffect->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ASurvivorBossSanctuary::BeginPlay()
{
	Super::BeginPlay();
	ApplySettingsMesh();
}

void ASurvivorBossSanctuary::ApplySettingsMesh()
{
	// 맵에 배치하면서 메시를 정했으면 그대로
	if (MeshComponent->GetStaticMesh())
	{
		return;
	}

	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	if (UStaticMesh* Mesh = Settings->SanctuaryMesh.LoadSynchronous())
	{
		MeshComponent->SetStaticMesh(Mesh);
		MeshComponent->SetRelativeScale3D(FVector(FMath::Max(Settings->SanctuaryMeshScale, 0.01f)));
	}
}

float ASurvivorBossSanctuary::GetFootprintRadius() const
{
	if (!MeshComponent || !MeshComponent->GetStaticMesh())
	{
		return 0.f;
	}
	const FBoxSphereBounds Bounds = MeshComponent->CalcBounds(MeshComponent->GetComponentTransform());
	return FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y);
}

void ASurvivorBossSanctuary::BeginAwakening()
{
	if (bAwake)
	{
		return;
	}
	bAwake = true;

	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	UFXSystemAsset* System = Settings->SanctuaryIdleFx.LoadSynchronous();
	const FVector Scale(FMath::Max(Settings->SanctuaryIdleFxScale, 0.01f));
	ActiveIdleEffect = nullptr;
	if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(System))
	{
		IdleEffect->SetAsset(Niagara);
		ActiveIdleEffect = IdleEffect;
	}
	else if (UParticleSystem* Cascade = Cast<UParticleSystem>(System))
	{
		if (!CascadeIdleEffect)
		{
			CascadeIdleEffect = NewObject<UParticleSystemComponent>(this, TEXT("CascadeIdleEffect"));
			CascadeIdleEffect->SetAutoActivate(false);
			CascadeIdleEffect->bAutoDestroy = false;
			CascadeIdleEffect->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			CascadeIdleEffect->SetupAttachment(Root);
			CascadeIdleEffect->RegisterComponent();
		}
		CascadeIdleEffect->SetTemplate(Cascade);
		ActiveIdleEffect = CascadeIdleEffect;
	}
	if (!ActiveIdleEffect)
	{
		return;
	}
	ActiveIdleEffect->SetRelativeScale3D(Scale);
	RestartIdleEffect();

	// 반복 FX 는 한 번 켜 두면 되고, 아니면 끝날 때쯤 다시 켠다
	SetActorTickEnabled(!SurvivorFxUtil::IsLooping(System));
}

void ASurvivorBossSanctuary::RestartIdleEffect()
{
	if (ActiveIdleEffect)
	{
		ActiveIdleEffect->Activate(true);
	}
	NextIdleEffectTime = GetWorld()->GetTimeSeconds() + FMath::Max(USurvivorMonsterSettings::Get()->SanctuaryIdleFxInterval, 0.1f);
}

void ASurvivorBossSanctuary::StopIdleEffect()
{
	bAwake = false;
	if (ActiveIdleEffect)
	{
		ActiveIdleEffect->Deactivate();
	}
	SetActorTickEnabled(false);
}

void ASurvivorBossSanctuary::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bAwake && GetWorld()->GetTimeSeconds() >= NextIdleEffectTime)
	{
		RestartIdleEffect();
	}
}

void ASurvivorBossSanctuary::NotifyBossSummoned(const FVector& BossFeetLocation)
{
	StopIdleEffect();

	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	if (UFXSystemAsset* System = Settings->SanctuarySummonFx.LoadSynchronous())
	{
		SurvivorFxUtil::SpawnAtLocation(this, System, BossFeetLocation, FRotator(0.f, GetActorRotation().Yaw, 0.f),
			FVector(FMath::Max(Settings->SanctuarySummonFxScale, 0.01f)), true, true, true);
	}
}

void ASurvivorBossSanctuary::Dismiss()
{
	StopIdleEffect();
	if (bSpawnedBySpawner)
	{
		SetLifeSpan(FMath::Max(USurvivorMonsterSettings::Get()->SanctuaryLingerTime, 0.1f));
	}
}
