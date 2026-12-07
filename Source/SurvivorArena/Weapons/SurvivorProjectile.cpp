// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorProjectile.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Monster/SurvivorMonster.h"
#include "Particles/ParticleSystemComponent.h"
#include "Weapons/SurvivorSkillField.h"
#include "Weapons/SurvivorWeaponComponent.h"

ASurvivorProjectile::ASurvivorProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // Launch() 에서 켠다

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void ASurvivorProjectile::Launch(const FSurvivorProjectileLaunchParams& Params)
{
	WeaponComponent = Params.WeaponComponent;
	WeaponId = Params.WeaponId;
	WeaponLevel = Params.WeaponLevel;
	Target = Params.Target;
	Direction = Params.Direction.GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		Direction = GetActorForwardVector();
	}
	Speed = FMath::Max(Params.Speed, 1.f);
	RemainingDistance = Params.MaxDistance;
	HitRadius = Params.HitRadius;
	HomingRate = Params.HomingRate;
	DamageScale = Params.DamageScale;

	SetActorRotation(Direction.Rotation());
	if (Params.TrailEffect && !Trail)
	{
		Trail = SurvivorFxUtil::SpawnAttached(Params.TrailEffect, Root, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			FVector(FMath::Max(Params.EffectScale, 0.01f)), EAttachLocation::KeepRelativeOffset, false);
	}

	bLaunched = true;
	bFinished = false;
	SetActorTickEnabled(true);
	SetLifeSpan(RemainingDistance / Speed + 2.f); // 혹시 끝나지 않더라도 정리
}

void ASurvivorProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bLaunched || bFinished)
	{
		return;
	}

	// 대상 쪽으로 조금씩 꺾는다
	ASurvivorMonster* CurrentTarget = Target.Get();
	if (CurrentTarget && !CurrentTarget->IsAlive())
	{
		Target.Reset();
		CurrentTarget = nullptr;
	}
	if (CurrentTarget && HomingRate > 0.f)
	{
		const FVector ToTarget = (CurrentTarget->GetBodyCenter() - GetActorLocation()).GetSafeNormal();
		if (!ToTarget.IsNearlyZero())
		{
			Direction = FMath::VInterpNormalRotationTo(Direction, ToTarget, DeltaSeconds, HomingRate);
		}
	}

	const FVector Start = GetActorLocation();
	const float StepLength = FMath::Min(Speed * DeltaSeconds, RemainingDistance);
	const FVector End = Start + Direction * StepLength;

	// 몬스터: 이번 이동 구간에서 가장 먼저 닿는 캡슐
	ASurvivorMonster* HitMonster = nullptr;
	float HitAlong = TNumericLimits<float>::Max();
	const FVector Segment = End - Start;
	const float SegmentLengthSquared = FMath::Max(Segment.SizeSquared(), KINDA_SMALL_NUMBER);
	for (TActorIterator<ASurvivorMonster> It(GetWorld()); It; ++It)
	{
		ASurvivorMonster* Monster = *It;
		if (!Monster || !Monster->IsAlive())
		{
			continue;
		}

		const UCapsuleComponent* Capsule = Monster->GetCapsuleComponent();
		const float Radius = HitRadius + Capsule->GetScaledCapsuleRadius();
		const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		const FVector Center = Monster->GetActorLocation();

		// 수평 거리는 캡슐 반경, 높이는 캡슐 높이 안
		const FVector Closest = FMath::ClosestPointOnSegment(Center, Start, End);
		if (FVector::DistSquared2D(Closest, Center) > FMath::Square(Radius) || FMath::Abs(Closest.Z - Center.Z) > HalfHeight + HitRadius)
		{
			continue;
		}

		const float Along = FVector::DotProduct(Closest - Start, Segment) / SegmentLengthSquared;
		if (Along < HitAlong)
		{
			HitAlong = Along;
			HitMonster = Monster;
		}
	}

	// 지형/건물 (Visibility 채널을 막는 것. 플레이어/몬스터 캡슐은 Visibility 를 무시한다)
	FHitResult WorldHit;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SurvivorProjectile), false, this);
	if (AActor* InstigatorActor = GetOwner())
	{
		QueryParams.AddIgnoredActor(InstigatorActor);
	}
	const bool bHitWorld = GetWorld()->LineTraceSingleByChannel(WorldHit, Start, End, ECC_Visibility, QueryParams);
	const float WorldAlong = bHitWorld ? WorldHit.Time : TNumericLimits<float>::Max();

	if (HitMonster && HitAlong <= WorldAlong)
	{
		Impact(HitMonster, Start + Segment * HitAlong);
		return;
	}
	if (bHitWorld)
	{
		Impact(nullptr, WorldHit.ImpactPoint);
		return;
	}

	SetActorLocationAndRotation(End, Direction.Rotation());
	RemainingDistance -= StepLength;
	if (RemainingDistance <= KINDA_SMALL_NUMBER)
	{
		Impact(nullptr, End);
	}
}

void ASurvivorProjectile::Impact(ASurvivorMonster* HitMonster, const FVector& Location)
{
	bFinished = true;
	SetActorLocation(Location);
	SetActorTickEnabled(false);

	if (USurvivorWeaponComponent* Weapons = WeaponComponent.Get())
	{
		Weapons->HandleProjectileImpact(WeaponId, WeaponLevel, HitMonster, Location, Direction, DamageScale);
	}

	// 꼬리 파티클이 사라질 시간을 주고 정리
	if (Trail)
	{
		Trail->Deactivate();
	}
	SetLifeSpan(1.f);
}
