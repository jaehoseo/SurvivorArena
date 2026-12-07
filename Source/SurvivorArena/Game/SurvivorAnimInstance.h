// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SurvivorAnimInstance.generated.h"

class UAnimSequence;

/**
 * 애님 블루프린트 없이 C++만으로 대기 / 걷기 / 달리기를 블렌딩하는 프록시.
 * (애님 블루프린트 없이 C++ 로 구현: 모델마다 이동 애니 3개만 정해 주면 된다)
 *
 * - 대기 ↔ 이동: 속도에 따라 부드럽게 전환
 * - 걷기 ↔ 달리기: 속도 비율로 블렌딩, 두 동작의 발 주기를 맞춰(phase sync) 재생
 * - 재생 속도: 실제 이동 속도 / 애니메이션 기준 속도 → 발 미끄러짐 방지
 * - 동작(공격/사망 등): PlayAction 으로 한 번 재생, 앞뒤를 이동 포즈와 블렌딩 (bHoldAtEnd 면 마지막 프레임 유지)
 * - 노티파이: 동작 애니의 노티파이(소리 등)는 항상, 이동 애니의 노티파이(발소리)는 켰을 때만 울린다
 */
USTRUCT()
struct FSurvivorAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FSurvivorAnimInstanceProxy() = default;
	FSurvivorAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	/** 대기/걷기/달리기 포즈 */
	void EvaluateLocomotion(FPoseContext& Output);
	/** 이번 프레임에 지나간 노티파이를 큐에 넣는다 (게임 스레드에서 실행됨) */
	void QueueNotifies(const UAnimSequence* Sequence, float StartTime, float DeltaTime, bool bAllowLooping);

	// 게임 스레드에서 복사해 오는 값 (PreUpdate)
	UAnimSequence* IdleAnim = nullptr;
	UAnimSequence* WalkAnim = nullptr;
	UAnimSequence* RunAnim = nullptr;
	float WalkReferenceSpeed = 180.f;
	float RunReferenceSpeed = 500.f;
	float Speed = 0.f;
	UAnimSequence* ActionAnim = nullptr;
	float ActionPlayRate = 1.f;
	float ActionBlendTime = 0.15f;
	int32 ActionSerial = 0;
	bool bActionHoldAtEnd = false;
	bool bLocomotionNotifies = false;

	// 애니메이션 상태 (워커 스레드)
	float IdleTime = 0.f;
	float MovePhase = 0.f;   // 걷기/달리기 공통 주기 (0~1)
	float MoveWeight = 0.f;  // 0 = 대기, 1 = 이동
	float RunWeight = 0.f;   // 0 = 걷기, 1 = 달리기
	float MoveBlendSpeed = 8.f;

	/** 지금 재생 중인 동작 (없으면 nullptr) */
	UAnimSequence* PlayingAction = nullptr;
	int32 PlayingActionSerial = 0;
	float ActionTime = 0.f;
	float ActionWeight = 0.f;
};

/**
 * 플레이어 캐릭터용 네이티브 애님 인스턴스. ASurvivorCharacter가 애니메이션을 지정한다.
 */
UCLASS(Transient)
class SURVIVORARENA_API USurvivorAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/**
	 * @param InWalkReferenceSpeed 걷기 애니메이션을 1배속으로 재생할 때의 이동 속도 (cm/s, 메시 스케일 반영)
	 * @param InRunReferenceSpeed  달리기 애니메이션을 1배속으로 재생할 때의 이동 속도 (cm/s, 메시 스케일 반영)
	 */
	void SetLocomotionAnims(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun, float InWalkReferenceSpeed, float InRunReferenceSpeed);

	/** 0 이상이면 실제 수평 속도 대신 이 속도로 걷기/달리기를 재생한다 (몬스터 벽 오르기 등). 음수면 해제 */
	void SetSpeedOverride(float InSpeed) { SpeedOverride = InSpeed; }

	/**
	 * 동작 애니를 한 번 재생한다 (이동 포즈 위에 덮어서). 재생 중에 다시 부르면 처음부터.
	 * @param InPlayRate   재생 속도
	 * @param InBlendTime  앞뒤로 이동 포즈와 섞는 시간 (초)
	 * @param bHoldAtEnd   끝나도 마지막 프레임을 유지 (사망 등). StopAction 으로 해제
	 */
	void PlayAction(UAnimSequence* InAction, float InPlayRate = 1.f, float InBlendTime = 0.15f, bool bHoldAtEnd = false);
	void StopAction();

	/** 이동 애니의 노티파이(발소리 등)를 울릴지. 수백 마리인 몬스터는 끄고 플레이어만 켠다 */
	void SetLocomotionNotifiesEnabled(bool bEnabled) { bLocomotionNotifies = bEnabled; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	friend struct FSurvivorAnimInstanceProxy;

	UPROPERTY(Transient)
	UAnimSequence* IdleAnim = nullptr;

	UPROPERTY(Transient)
	UAnimSequence* WalkAnim = nullptr;

	UPROPERTY(Transient)
	UAnimSequence* RunAnim = nullptr;

	float WalkReferenceSpeed = 180.f;
	float RunReferenceSpeed = 500.f;
	float SpeedOverride = -1.f;

	UPROPERTY(Transient)
	UAnimSequence* ActionAnim = nullptr;

	float ActionPlayRate = 1.f;
	float ActionBlendTime = 0.15f;
	int32 ActionSerial = 0;
	bool bActionHoldAtEnd = false;
	bool bLocomotionNotifies = false;
};
