// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace SurvivorAnimPrivate
{
	bool IsPlayable(const UAnimSequence* Sequence)
	{
		return Sequence && Sequence->SequenceLength > KINDA_SMALL_NUMBER;
	}

	void SamplePose(const UAnimSequence* Sequence, float Time, FPoseContext& OutPose)
	{
		FAnimationPoseData PoseData(OutPose);
		Sequence->GetAnimationPose(PoseData, FAnimExtractContext(Time, false));
	}
}

// ---------------------------------------------------------------------------
// USurvivorAnimInstance

void USurvivorAnimInstance::SetLocomotionAnims(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun, float InWalkReferenceSpeed, float InRunReferenceSpeed)
{
	IdleAnim = InIdle;
	WalkAnim = InWalk;
	RunAnim = InRun;
	WalkReferenceSpeed = FMath::Max(InWalkReferenceSpeed, 1.f);
	RunReferenceSpeed = FMath::Max(InRunReferenceSpeed, WalkReferenceSpeed + 1.f);
}

void USurvivorAnimInstance::PlayAction(UAnimSequence* InAction, float InPlayRate, float InBlendTime, bool bHoldAtEnd)
{
	ActionAnim = InAction;
	ActionPlayRate = FMath::Max(InPlayRate, 0.01f);
	ActionBlendTime = FMath::Max(InBlendTime, 0.f);
	bActionHoldAtEnd = bHoldAtEnd;
	++ActionSerial; // 프록시가 처음부터 다시 재생
}

void USurvivorAnimInstance::StopAction()
{
	ActionAnim = nullptr;
	bActionHoldAtEnd = false;
	++ActionSerial;
}

FAnimInstanceProxy* USurvivorAnimInstance::CreateAnimInstanceProxy()
{
	return new FSurvivorAnimInstanceProxy(this);
}

// ---------------------------------------------------------------------------
// FSurvivorAnimInstanceProxy

void FSurvivorAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	const USurvivorAnimInstance* SurvivorInstance = Cast<USurvivorAnimInstance>(InAnimInstance);
	if (SurvivorInstance)
	{
		IdleAnim = SurvivorInstance->IdleAnim;
		WalkAnim = SurvivorInstance->WalkAnim;
		RunAnim = SurvivorInstance->RunAnim;
		WalkReferenceSpeed = SurvivorInstance->WalkReferenceSpeed;
		RunReferenceSpeed = SurvivorInstance->RunReferenceSpeed;
		ActionAnim = SurvivorInstance->ActionAnim;
		ActionPlayRate = SurvivorInstance->ActionPlayRate;
		ActionBlendTime = SurvivorInstance->ActionBlendTime;
		ActionSerial = SurvivorInstance->ActionSerial;
		bActionHoldAtEnd = SurvivorInstance->bActionHoldAtEnd;
		bLocomotionNotifies = SurvivorInstance->bLocomotionNotifies;
	}

	Speed = 0.f;
	if (SurvivorInstance && SurvivorInstance->SpeedOverride >= 0.f)
	{
		Speed = SurvivorInstance->SpeedOverride;
	}
	else if (const APawn* PawnOwner = InAnimInstance->TryGetPawnOwner())
	{
		Speed = PawnOwner->GetVelocity().Size2D();
	}
}

void FSurvivorAnimInstanceProxy::Update(float DeltaSeconds)
{
	using namespace SurvivorAnimPrivate;

	FAnimInstanceProxy::Update(DeltaSeconds);

	const bool bHasIdle = IsPlayable(IdleAnim);
	const bool bHasWalk = IsPlayable(WalkAnim);
	const bool bHasRun = IsPlayable(RunAnim);

	// 1) 대기 ↔ 이동
	const float StartMoveSpeed = 10.f;
	const float FullMoveSpeed = FMath::Max(WalkReferenceSpeed * 0.5f, StartMoveSpeed + 1.f);
	float MoveTarget = FMath::GetMappedRangeValueClamped(FVector2D(StartMoveSpeed, FullMoveSpeed), FVector2D(0.f, 1.f), Speed);
	if (!bHasIdle)
	{
		MoveTarget = 1.f;
	}
	if (!bHasWalk && !bHasRun)
	{
		MoveTarget = 0.f;
	}
	MoveWeight = FMath::FInterpTo(MoveWeight, MoveTarget, DeltaSeconds, MoveBlendSpeed);

	// 2) 걷기 ↔ 달리기
	if (bHasWalk && bHasRun)
	{
		RunWeight = FMath::GetMappedRangeValueClamped(FVector2D(WalkReferenceSpeed, RunReferenceSpeed), FVector2D(0.f, 1.f), Speed);
	}
	else
	{
		RunWeight = bHasRun ? 1.f : 0.f;
	}

	// 3) 재생 시간 진행. 이동은 "한 주기 동안 이동하는 거리" 기준으로 진행해서 발이 미끄러지지 않게 한다.
	const float PreviousIdleTime = IdleTime;
	const float PreviousMovePhase = MovePhase;
	if (bHasIdle)
	{
		IdleTime = FMath::Fmod(IdleTime + DeltaSeconds, IdleAnim->SequenceLength);
	}

	if (bHasWalk || bHasRun)
	{
		const float WalkCycleDistance = bHasWalk ? WalkAnim->SequenceLength * WalkReferenceSpeed : 0.f;
		const float RunCycleDistance = bHasRun ? RunAnim->SequenceLength * RunReferenceSpeed : 0.f;
		const float CycleDistance = (bHasWalk && bHasRun)
			? FMath::Lerp(WalkCycleDistance, RunCycleDistance, RunWeight)
			: FMath::Max(WalkCycleDistance, RunCycleDistance);

		if (CycleDistance > KINDA_SMALL_NUMBER)
		{
			MovePhase = FMath::Fmod(MovePhase + Speed * DeltaSeconds / CycleDistance, 1.f);
		}
	}

	// 4) 한 번 재생하는 동작 (공격, 사망 등)
	if (ActionSerial != PlayingActionSerial)
	{
		PlayingActionSerial = ActionSerial;
		PlayingAction = IsPlayable(ActionAnim) ? ActionAnim : nullptr;
		ActionTime = 0.f;
	}

	ActionWeight = 0.f;
	if (PlayingAction)
	{
		const float Length = PlayingAction->SequenceLength;
		const float PreviousActionTime = ActionTime;
		ActionTime = FMath::Min(ActionTime + DeltaSeconds * FMath::Max(ActionPlayRate, 0.01f), Length);
		QueueNotifies(PlayingAction, PreviousActionTime, ActionTime - PreviousActionTime, false);

		// 블렌드 시간은 애니 시간 기준으로 바꿔서 계산
		const float BlendLength = FMath::Max(ActionBlendTime * ActionPlayRate, KINDA_SMALL_NUMBER);
		const float BlendIn = FMath::Clamp(ActionTime / BlendLength, 0.f, 1.f);
		if (bActionHoldAtEnd)
		{
			ActionWeight = BlendIn;
		}
		else if (ActionTime >= Length)
		{
			PlayingAction = nullptr;
		}
		else
		{
			ActionWeight = FMath::Min(BlendIn, FMath::Clamp((Length - ActionTime) / BlendLength, 0.f, 1.f));
		}
	}

	// 5) 이동 애니 노티파이 (발소리 등): 지금 주로 보이는 애니 하나만
	if (bLocomotionNotifies && ActionWeight < 0.5f)
	{
		if ((bHasWalk || bHasRun) && MoveWeight >= 0.5f)
		{
			const UAnimSequence* MoveAnim = (bHasRun && (RunWeight >= 0.5f || !bHasWalk)) ? RunAnim : WalkAnim;
			float PhaseDelta = MovePhase - PreviousMovePhase;
			if (PhaseDelta < 0.f)
			{
				PhaseDelta += 1.f;
			}
			QueueNotifies(MoveAnim, PreviousMovePhase * MoveAnim->SequenceLength, PhaseDelta * MoveAnim->SequenceLength, true);
		}
		else if (bHasIdle)
		{
			QueueNotifies(IdleAnim, PreviousIdleTime, DeltaSeconds, true);
		}
	}
}

void FSurvivorAnimInstanceProxy::QueueNotifies(const UAnimSequence* Sequence, float StartTime, float DeltaTime, bool bAllowLooping)
{
	if (!Sequence || DeltaTime <= 0.f || Sequence->Notifies.Num() == 0)
	{
		return;
	}

	TArray<FAnimNotifyEventReference> Notifies;
	Sequence->GetAnimNotifies(StartTime, DeltaTime, bAllowLooping, Notifies);
	if (Notifies.Num() > 0)
	{
		AddAnimNotifies(Notifies, 1.f);
	}
}

bool FSurvivorAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	using namespace SurvivorAnimPrivate;

	if (!PlayingAction || ActionWeight <= KINDA_SMALL_NUMBER)
	{
		EvaluateLocomotion(Output);
		return true;
	}

	if (ActionWeight >= 1.f - KINDA_SMALL_NUMBER)
	{
		SamplePose(PlayingAction, ActionTime, Output);
		return true;
	}

	// 이동 포즈 ↔ 동작 블렌드
	FPoseContext LocomotionPose(Output);
	FPoseContext ActionPose(Output);
	EvaluateLocomotion(LocomotionPose);
	SamplePose(PlayingAction, ActionTime, ActionPose);

	const FAnimationPoseData LocomotionData(LocomotionPose);
	const FAnimationPoseData ActionData(ActionPose);
	FAnimationPoseData OutData(Output);
	FAnimationRuntime::BlendTwoPosesTogether(LocomotionData, ActionData, 1.f - ActionWeight, OutData);
	return true;
}

void FSurvivorAnimInstanceProxy::EvaluateLocomotion(FPoseContext& Output)
{
	using namespace SurvivorAnimPrivate;

	const bool bHasIdle = IsPlayable(IdleAnim);
	const bool bHasWalk = IsPlayable(WalkAnim);
	const bool bHasRun = IsPlayable(RunAnim);

	if (!bHasIdle && !bHasWalk && !bHasRun)
	{
		Output.ResetToRefPose();
		return;
	}

	const bool bNeedMove = (bHasWalk || bHasRun) && MoveWeight > KINDA_SMALL_NUMBER;
	const bool bNeedIdle = bHasIdle && MoveWeight < 1.f - KINDA_SMALL_NUMBER;

	if (!bNeedMove)
	{
		SamplePose(IdleAnim, IdleTime, Output);
		return;
	}

	// 이동 포즈 (걷기/달리기)
	FPoseContext MovePose(Output);
	if (bHasWalk && bHasRun && RunWeight > KINDA_SMALL_NUMBER && RunWeight < 1.f - KINDA_SMALL_NUMBER)
	{
		FPoseContext WalkPose(Output);
		FPoseContext RunPose(Output);
		SamplePose(WalkAnim, MovePhase * WalkAnim->SequenceLength, WalkPose);
		SamplePose(RunAnim, MovePhase * RunAnim->SequenceLength, RunPose);

		const FAnimationPoseData WalkData(WalkPose);
		const FAnimationPoseData RunData(RunPose);
		FAnimationPoseData MoveData(MovePose);
		FAnimationRuntime::BlendTwoPosesTogether(WalkData, RunData, 1.f - RunWeight, MoveData);
	}
	else
	{
		const UAnimSequence* MoveAnim = (bHasRun && (RunWeight >= 0.5f || !bHasWalk)) ? RunAnim : WalkAnim;
		SamplePose(MoveAnim, MovePhase * MoveAnim->SequenceLength, MovePose);
	}

	if (!bNeedIdle)
	{
		Output = MovePose;
		return;
	}

	// 대기 ↔ 이동 블렌드
	FPoseContext IdlePose(Output);
	SamplePose(IdleAnim, IdleTime, IdlePose);

	const FAnimationPoseData IdleData(IdlePose);
	const FAnimationPoseData MoveData(MovePose);
	FAnimationPoseData OutData(Output);
	FAnimationRuntime::BlendTwoPosesTogether(IdleData, MoveData, 1.f - MoveWeight, OutData);
	return;
}
