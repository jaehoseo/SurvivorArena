// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorMonsterProjectile.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Game/SurvivorCharacter.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "Stats/SurvivorHealthComponent.h"
#include "Weapons/SurvivorSkillField.h"

ASurvivorMonsterProjectile::ASurvivorMonsterProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // Launch() 에서 켠다

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void ASurvivorMonsterProjectile::Launch(const FSurvivorMonsterProjectileParams& Params)
{
	Target = Params.Target;
	Damage = Params.Damage;
	Knockback = Params.Knockback;
	Direction = Params.Direction.GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		Direction = GetActorForwardVector();
	}
	Speed = FMath::Max(Params.Speed, 1.f);
	RemainingDistance = Params.MaxDistance;
	Radius = Params.Radius;
	HomingRate = Params.HomingRate;
	HitEffect = Params.HitEffect;
	HitSound = Params.HitSound;

	SetActorRotation(Direction.Rotation());
	if (Params.TrailEffect && !Trail)
	{
		Trail = SurvivorFxUtil::SpawnAttached(Params.TrailEffect, Root, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f),
			EAttachLocation::KeepRelativeOffset, false);
	}

	bLaunched = true;
	bFinished = false;
	SetActorTickEnabled(true);
	SetLifeSpan(RemainingDistance / Speed + 2.f);
}

void ASurvivorMonsterProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bLaunched || bFinished)
	{
		return;
	}

	AActor* CurrentTarget = Target.Get();
	if (CurrentTarget && HomingRate > 0.f)
	{
		const FVector ToTarget = (CurrentTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal();
		if (!ToTarget.IsNearlyZero())
		{
			Direction = FMath::VInterpNormalRotationTo(Direction, ToTarget, DeltaSeconds, HomingRate);
		}
	}

	const FVector Start = GetActorLocation();
	const float StepLength = FMath::Min(Speed * DeltaSeconds, RemainingDistance);
	const FVector End = Start + Direction * StepLength;
	const FVector Segment = End - Start;
	const float SegmentLengthSquared = FMath::Max(Segment.SizeSquared(), KINDA_SMALL_NUMBER);

	// 대상 캡슐 (수평 반경 + 높이)
	float TargetAlong = TNumericLimits<float>::Max();
	if (const ACharacter* TargetCharacter = Cast<ACharacter>(CurrentTarget))
	{
		const UCapsuleComponent* Capsule = TargetCharacter->GetCapsuleComponent();
		const FVector Center = TargetCharacter->GetActorLocation();
		const FVector Closest = FMath::ClosestPointOnSegment(Center, Start, End);
		const bool bInRadius = FVector::DistSquared2D(Closest, Center) <= FMath::Square(Capsule->GetScaledCapsuleRadius() + Radius);
		const bool bInHeight = FMath::Abs(Closest.Z - Center.Z) <= Capsule->GetScaledCapsuleHalfHeight() + Radius;
		if (bInRadius && bInHeight)
		{
			TargetAlong = FVector::DotProduct(Closest - Start, Segment) / SegmentLengthSquared;
		}
	}

	// 지형/건물 (Visibility 채널을 막는 것. 플레이어/몬스터 캡슐은 Visibility 를 무시한다)
	FHitResult WorldHit;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SurvivorMonsterProjectile), false, this);
	if (AActor* Shooter = GetOwner())
	{
		QueryParams.AddIgnoredActor(Shooter);
	}
	if (CurrentTarget)
	{
		QueryParams.AddIgnoredActor(CurrentTarget); // 대상은 위의 캡슐 검사로만 맞힌다
	}
	const bool bHitWorld = GetWorld()->LineTraceSingleByChannel(WorldHit, Start, End, ECC_Visibility, QueryParams);
	const float WorldAlong = bHitWorld ? WorldHit.Time : TNumericLimits<float>::Max();

	if (TargetAlong <= 1.f && TargetAlong <= WorldAlong)
	{
		Impact(true, Start + Segment * TargetAlong);
		return;
	}
	if (bHitWorld)
	{
		Impact(false, WorldHit.ImpactPoint);
		return;
	}

	SetActorLocationAndRotation(End, Direction.Rotation());
	RemainingDistance -= StepLength;
	if (RemainingDistance <= KINDA_SMALL_NUMBER)
	{
		bFinished = true;
		SetActorTickEnabled(false);
		Trail->Deactivate();
		SetLifeSpan(1.f);
	}
}

void ASurvivorMonsterProjectile::Impact(bool bHitTarget, const FVector& Location)
{
	bFinished = true;
	SetActorLocation(Location);
	SetActorTickEnabled(false);

	if (bHitTarget)
	{
		if (AActor* HitActor = Target.Get())
		{
			if (USurvivorHealthComponent* Health = HitActor->FindComponentByClass<USurvivorHealthComponent>())
			{
				// 회피했거나 쓰러졌으면 밀지 않는다
				const float Applied = Health->ApplyDamage(Damage, GetOwner());
				ASurvivorCharacter* HitCharacter = Cast<ASurvivorCharacter>(HitActor);
				if (HitCharacter && Applied > 0.f && !Health->IsDead() && Knockback > 0.f)
				{
					HitCharacter->ApplyKnockback(Direction, Knockback);
				}
			}
		}
	}

	if (HitEffect)
	{
		SurvivorFxUtil::SpawnAtLocation(this, HitEffect, Location, Direction.Rotation(), FVector(1.f), true, true, true);
	}
	if (HitSound && bHitTarget)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, Location);
	}

	// 꼬리 파티클이 사라질 시간을 주고 정리
	if (Trail)
	{
		Trail->Deactivate();
	}
	SetLifeSpan(1.f);
}
