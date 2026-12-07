// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorKnockback.h"

#include "Curves/CurveFloat.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Stats/SurvivorStatSettings.h"
#include "UObject/Package.h"

namespace SurvivorKnockbackPrivate
{
	/** 이보다 짧은 넉백은 무시 (cm) */
	const float MinDistance = 5.f;

	/** 시간(0~1)에 따른 세기: 1 → 0 으로 일정하게 줄어든다. 평균 세기가 0.5 라서 처음 속도 = 2 × 거리 / 시간 */
	const float AverageStrength = 0.5f;

	UCurveFloat* GetDecayCurve()
	{
		// 모든 넉백이 같이 쓰는 커브 하나 (게임이 끝날 때까지 유지)
		static TWeakObjectPtr<UCurveFloat> Curve;
		if (!Curve.IsValid())
		{
			UCurveFloat* NewCurve = NewObject<UCurveFloat>(GetTransientPackage(), NAME_None, RF_Transient);
			NewCurve->FloatCurve.AddKey(0.f, 1.f);
			NewCurve->FloatCurve.AddKey(1.f, 0.f);
			NewCurve->AddToRoot();
			Curve = NewCurve;
		}
		return Curve.Get();
	}
}

FName SurvivorKnockback::GetSourceName()
{
	static const FName Name(TEXT("SurvivorKnockback"));
	return Name;
}

float SurvivorKnockback::ApplyPower(float BaseDistance, float AttackerPower)
{
	return FMath::Max(BaseDistance, 0.f) * FMath::Max(1.f + AttackerPower, 0.f);
}

float SurvivorKnockback::ApplyResistance(float Distance, float TargetResistance)
{
	const float Scaled = FMath::Max(Distance, 0.f) * FMath::Clamp(1.f - TargetResistance, 0.f, 2.f);
	const float MaxDistance = USurvivorStatSettings::Get()->MaxKnockbackDistance;
	return MaxDistance > 0.f ? FMath::Min(Scaled, MaxDistance) : Scaled;
}

FVector SurvivorKnockback::ComputeDirection(const FVector& From, const AActor* Victim, const FVector& FallbackDirection)
{
	FVector Direction = Victim ? (Victim->GetActorLocation() - From).GetSafeNormal2D() : FVector::ZeroVector;
	if (Direction.IsNearlyZero())
	{
		Direction = FallbackDirection.GetSafeNormal2D();
	}
	if (Direction.IsNearlyZero() && Victim)
	{
		Direction = (-Victim->GetActorForwardVector()).GetSafeNormal2D();
	}
	return Direction;
}

bool SurvivorKnockback::Apply(ACharacter* Character, const FVector& Direction, float Distance, float Duration, bool bAdditive)
{
	using namespace SurvivorKnockbackPrivate;

	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	const FVector Horizontal = Direction.GetSafeNormal2D();
	if (!Movement || Movement->MovementMode == MOVE_None || Horizontal.IsNearlyZero() || Distance < MinDistance)
	{
		return false;
	}

	Duration = FMath::Max(Duration, 0.05f);
	Movement->RemoveRootMotionSource(GetSourceName());

	TSharedPtr<FRootMotionSource_ConstantForce> Push = MakeShared<FRootMotionSource_ConstantForce>();
	Push->InstanceName = GetSourceName();
	// Override: 이동 속도를 넉백 속도로 덮어씀 / Additive: 입력으로 계산된 이동 속도에 더함 (다음 틱에 엔진이 더한 만큼 되돌린 뒤 다시 계산)
	Push->AccumulateMode = bAdditive ? ERootMotionAccumulateMode::Additive : ERootMotionAccumulateMode::Override;
	Push->Priority = 5;
	Push->Force = Horizontal * (Distance / (Duration * AverageStrength));
	Push->Duration = Duration;
	Push->StrengthOverTime = GetDecayCurve();
	// 수직 속도는 건드리지 않는다 → 중력이 그대로 적용돼 낭떠러지에서 떨어진다
	Push->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
	// 끝날 때 세기가 0 이므로 남는 넉백 속도도 거의 0
	Push->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity;
	Movement->ApplyRootMotionSource(Push);
	return true;
}

void SurvivorKnockback::Stop(ACharacter* Character)
{
	if (UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr)
	{
		Movement->RemoveRootMotionSource(GetSourceName());
	}
}
