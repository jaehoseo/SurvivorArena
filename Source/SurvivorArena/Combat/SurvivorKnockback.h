// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ACharacter;

/**
 * 넉백 (플레이어/몬스터 공용).
 *
 * 최종 넉백 거리 = 공격 고유 넉백 × (1 + 공격자 넉백 강도) × (1 - 맞는 쪽 넉백 저항)
 *   - 공격 고유 넉백: 플레이어 무기 = USurvivorWeaponSettings::GetWeaponKnockback (계열 + 상태이상/돌진),
 *                    몬스터 = FSurvivorMonsterDefinition::ContactKnockback / RangedAttack.Knockback
 *   - 넉백 강도/저항: 플레이어 = 스탯 KnockbackPower / KnockbackResistance, 몬스터 = 정의의 KnockbackPower / KnockbackResistance
 *   - 최대 거리: [프로젝트 세팅 > 게임 > Survivor Stats > Combat] MaxKnockbackDistance
 *
 * 밀어내기는 캐릭터 이동 컴포넌트의 루트 모션 소스로 한다:
 * Duration 동안 넉백 속도를 처음 속도에서 0 까지 일정하게 줄이며 민다. 지면을 따라 미끄러지고, 벽/다른 캐릭터에 막히고,
 * 낭떠러지에서는 떨어진다 (중력은 그대로).
 *   - Override (몬스터): 밀리는 동안 이동 속도를 넉백 속도로 덮어쓴다 → 스스로 움직이지 못한다 (경직)
 *   - Additive (플레이어): 원래 이동 속도에 넉백 속도를 더한다 → 조작은 그대로 되고, 강제로 이동 벡터가 더해진다
 */
namespace SurvivorKnockback
{
	/** 루트 모션 소스 이름 (같은 캐릭터에 새 넉백이 오면 이전 것을 바꾼다) */
	SURVIVORARENA_API FName GetSourceName();

	/** 공격 고유 넉백 × (1 + 공격자 넉백 강도) */
	SURVIVORARENA_API float ApplyPower(float BaseDistance, float AttackerPower);

	/** 넉백 × (1 - 맞는 쪽 넉백 저항), 최대 거리로 제한 */
	SURVIVORARENA_API float ApplyResistance(float Distance, float TargetResistance);

	/**
	 * From → Victim 의 수평 방향 (맞는 쪽이 밀려날 방향).
	 * 거의 같은 위치면 FallbackDirection, 그것도 없으면 Victim 의 뒤쪽.
	 */
	SURVIVORARENA_API FVector ComputeDirection(const FVector& From, const AActor* Victim, const FVector& FallbackDirection = FVector::ZeroVector);

	/**
	 * Character 를 Direction 의 수평 성분 쪽으로 Distance(cm) 만큼 Duration(초) 동안 밀어낸다.
	 * bAdditive: false = 이동을 덮어씀 (조작/AI 이동 불가), true = 원래 이동에 더함 (조작 유지, 실제 이동 거리는 입력에 따라 달라짐).
	 * 이미 밀리는 중이면 새 넉백으로 바꾼다. 이동이 꺼져 있거나(사망/대기) 거리가 너무 짧으면 false.
	 */
	SURVIVORARENA_API bool Apply(ACharacter* Character, const FVector& Direction, float Distance, float Duration, bool bAdditive = false);

	/** 밀리던 것을 멈춘다 (사망 등) */
	SURVIVORARENA_API void Stop(ACharacter* Character);
}
