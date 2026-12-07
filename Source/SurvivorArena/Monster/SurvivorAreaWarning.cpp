// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorAreaWarning.h"

#include "Combat/SurvivorKnockback.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Game/SurvivorCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "Stats/SurvivorHealthComponent.h"
#include "Weapons/SurvivorSkillField.h"

namespace SurvivorAreaWarningPrivate
{
	// M_Indicator 파라미터 (Tools/Common/import_common_art.py)
	const FName AngleParam(TEXT("Angle"));
	const FName ProgressParam(TEXT("Progress"));
	const FName ColorParam(TEXT("Color"));
	const FName OutlineOpacityParam(TEXT("OutlineOpacity"));

	/** 바닥 찾기: 위로 이만큼 올라간 곳부터 아래로 */
	const float GroundTraceUp = 300.f;
	const float GroundTraceDown = 2000.f;
}

ASurvivorAreaWarning::ASurvivorAreaWarning()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // Begin() 에서 켠다

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 아래를 향해 투영 (Pitch -90: 데칼 X 축이 아래)
	Decal = CreateDefaultSubobject<UDecalComponent>(TEXT("Decal"));
	Decal->SetupAttachment(Root);
	Decal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	Decal->DecalSize = FVector(DecalDepth * 0.5f, 100.f, 100.f);
	Decal->SetFadeScreenSize(0.f); // 멀리서도 보이게
}

void ASurvivorAreaWarning::Begin(const FVector& Location, const FSurvivorAreaWarningParams& Params)
{
	using namespace SurvivorAreaWarningPrivate;

	Target = Params.Target;
	DamageInstigator = Params.DamageInstigator;
	Damage = Params.Damage;
	Radius = FMath::Max(Params.Radius, 10.f);
	WarningTime = FMath::Max(Params.WarningTime, 0.05f);
	Knockback = Params.Knockback;
	ImpactEffect = Params.ImpactEffect;
	ImpactEffectScale = Params.ImpactEffectScale;
	ImpactSound = Params.ImpactSound;

	// 바닥에 붙인다 (Visibility 채널을 막는 지형/건물. 캐릭터 캡슐은 Visibility 를 무시한다)
	FVector GroundLocation = Location;
	if (UWorld* World = GetWorld())
	{
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SurvivorAreaWarningGround), false, this);
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, GroundTraceUp), Location - FVector(0.f, 0.f, GroundTraceDown),
			ECC_Visibility, QueryParams))
		{
			GroundLocation = Hit.ImpactPoint;
		}
	}
	SetActorLocation(GroundLocation);

	// 데칼 크기: X = 투영 깊이(반), Y/Z = 반경
	Decal->DecalSize = FVector(DecalDepth * 0.5f, Radius, Radius);
	Decal->MarkRenderStateDirty();

	IndicatorColor = Params.IndicatorColor;
	if (Params.IndicatorMaterial)
	{
		IndicatorMaterialInstance = UMaterialInstanceDynamic::Create(Params.IndicatorMaterial, this);
		Decal->SetDecalMaterial(IndicatorMaterialInstance);
		IndicatorMaterialInstance->SetScalarParameterValue(AngleParam, 360.f); // 원 전체
	}
	SetIndicatorParams(0.f, 1.f);

	Elapsed = 0.f;
	bStarted = true;
	bExploded = false;
	SetActorTickEnabled(true);
	// 혹시 Tick 이 돌지 않아도 남지 않게
	SetLifeSpan(WarningTime + FadeOutTime + 2.f);
}

void ASurvivorAreaWarning::SetIndicatorParams(float Progress, float Opacity)
{
	using namespace SurvivorAreaWarningPrivate;

	if (!IndicatorMaterialInstance)
	{
		return;
	}

	// 차오르는 정도 (0 = 테두리만, 1 = 가득) / 사라질 때는 색을 어둡게 (이미시브 데칼이라 검정이면 안 보인다)
	const float ClampedOpacity = FMath::Clamp(Opacity, 0.f, 1.f);
	IndicatorMaterialInstance->SetScalarParameterValue(ProgressParam, FMath::Clamp(Progress, 0.f, 1.f));
	IndicatorMaterialInstance->SetScalarParameterValue(OutlineOpacityParam, ClampedOpacity);
	IndicatorMaterialInstance->SetVectorParameterValue(ColorParam,
		FLinearColor(IndicatorColor.R * ClampedOpacity, IndicatorColor.G * ClampedOpacity, IndicatorColor.B * ClampedOpacity, IndicatorColor.A));
}

void ASurvivorAreaWarning::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bStarted)
	{
		return;
	}

	Elapsed += DeltaSeconds;
	if (!bExploded)
	{
		SetIndicatorParams(Elapsed / WarningTime, 1.f);
		if (Elapsed >= WarningTime)
		{
			Explode();
		}
		return;
	}

	// 터진 뒤 사라지기
	const float FadeAlpha = FadeOutTime > 0.f ? 1.f - (Elapsed - WarningTime) / FadeOutTime : 0.f;
	if (FadeAlpha <= 0.f)
	{
		Destroy();
		return;
	}
	SetIndicatorParams(1.f, FadeAlpha);
}

void ASurvivorAreaWarning::Explode()
{
	bExploded = true;
	SetIndicatorParams(1.f, 1.f);

	const FVector Center = GetActorLocation();

	// 대상이 원 안에 있으면 피해 + 바깥쪽 넉백
	AActor* HitTarget = Target.Get();
	if (HitTarget)
	{
		float TargetRadius = 0.f;
		float TargetHalfHeight = 0.f;
		HitTarget->GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);
		const FVector TargetLocation = HitTarget->GetActorLocation();
		const float FeetZ = TargetLocation.Z - TargetHalfHeight;

		const bool bInRadius = FVector::DistSquared2D(TargetLocation, Center) <= FMath::Square(Radius + TargetRadius * 0.5f);
		const bool bInHeight = FMath::Abs(FeetZ - Center.Z) <= MaxHitHeight;
		if (bInRadius && bInHeight)
		{
			if (USurvivorHealthComponent* Health = HitTarget->FindComponentByClass<USurvivorHealthComponent>())
			{
				const float Applied = Health->ApplyDamage(Damage, DamageInstigator.Get());
				ASurvivorCharacter* HitCharacter = Cast<ASurvivorCharacter>(HitTarget);
				if (HitCharacter && Applied > 0.f && !Health->IsDead() && Knockback > 0.f)
				{
					const AActor* Source = DamageInstigator.Get();
					const FVector Fallback = Source ? TargetLocation - Source->GetActorLocation() : FVector::ZeroVector;
					HitCharacter->ApplyKnockback(SurvivorKnockback::ComputeDirection(Center, HitTarget, Fallback), Knockback);
				}
			}
		}
	}

	if (ImpactEffect)
	{
		SurvivorFxUtil::SpawnAtLocation(this, ImpactEffect, Center, FRotator::ZeroRotator, FVector(ImpactEffectScale), true, true, true);
	}
	if (ImpactSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, Center);
	}
}
