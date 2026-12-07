// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorMonsterSettings.h"

#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"

void FSurvivorMonsterRangedAttack::GetAssetPaths(TArray<FSoftObjectPath>& OutPaths) const
{
	if (!bEnabled)
	{
		return;
	}
	for (const FSoftObjectPath& Path : { ProjectileEffect.ToSoftObjectPath(), HitEffect.ToSoftObjectPath(),
		HitSound.ToSoftObjectPath(), FireSound.ToSoftObjectPath() })
	{
		if (Path.IsValid())
		{
			OutPaths.AddUnique(Path);
		}
	}
}

void FSurvivorMonsterAreaAttack::GetAssetPaths(TArray<FSoftObjectPath>& OutPaths) const
{
	if (!bEnabled)
	{
		return;
	}
	for (const FSoftObjectPath& Path : { IndicatorMaterial.ToSoftObjectPath(), ImpactEffect.ToSoftObjectPath(),
		ImpactSound.ToSoftObjectPath(), WarningSound.ToSoftObjectPath() })
	{
		if (Path.IsValid())
		{
			OutPaths.AddUnique(Path);
		}
	}
}

void FSurvivorMonsterDefinition::GetAssetPaths(TArray<FSoftObjectPath>& OutPaths) const
{
	auto AddPath = [&OutPaths](const FSoftObjectPath& Path)
	{
		if (Path.IsValid())
		{
			OutPaths.AddUnique(Path);
		}
	};

	AddPath(Mesh.ToSoftObjectPath());
	for (const TSoftObjectPtr<UMaterialInterface>& Material : Materials)
	{
		AddPath(Material.ToSoftObjectPath());
	}
	AddPath(IdleAnim.ToSoftObjectPath());
	AddPath(WalkAnim.ToSoftObjectPath());
	AddPath(RunAnim.ToSoftObjectPath());
	AddPath(DeathAnim.ToSoftObjectPath());
	AddPath(EquipMesh.ToSoftObjectPath());
	RangedAttack.GetAssetPaths(OutPaths);
	AreaAttack.GetAssetPaths(OutPaths);
}

namespace SurvivorMonsterSettingsPrivate
{
	FSurvivorDifficultyKey MakeKey(float Minute, float SpawnInterval, int32 MonstersPerWave, int32 MaxAlive,
		float HealthScale, float DamageScale, float MoveSpeedScale, float ExpScale)
	{
		FSurvivorDifficultyKey Key;
		Key.Minute = Minute;
		Key.SpawnInterval = SpawnInterval;
		Key.MonstersPerWave = MonstersPerWave;
		Key.MaxAliveMonsters = MaxAlive;
		Key.HealthScale = HealthScale;
		Key.DamageScale = DamageScale;
		Key.MoveSpeedScale = MoveSpeedScale;
		Key.ExpScale = ExpScale;
		return Key;
	}

	FSurvivorBossWave MakeBoss(float Minute, const TCHAR* MonsterId, const FText& Name, float HealthScale, float DamageScale, float ExpScale, bool bEndsStage)
	{
		FSurvivorBossWave Wave;
		Wave.Minute = Minute;
		Wave.MonsterId = MonsterId;
		Wave.DisplayName = Name;
		Wave.HealthScale = HealthScale;
		Wave.DamageScale = DamageScale;
		Wave.ExpScale = ExpScale;
		Wave.bEndsStage = bEndsStage;
		Wave.SpawnSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Art/Common/Sounds/SFX/S_Dragon_Roar.S_Dragon_Roar")));
		return Wave;
	}
}

USurvivorMonsterSettings::USurvivorMonsterSettings()
{
	using namespace SurvivorMonsterSettingsPrivate;

	CategoryName = TEXT("Game");
	SectionName = TEXT("SurvivorMonsters");

	BossFootprintMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Art/Common/Materials/M_Indicator.M_Indicator")));

	// 시간에 따른 난이도: 분, 웨이브 간격(초), 웨이브 수, 최대 수, 체력, 피해, 이동 속도, 경험치
	// 처음 몬스터(Grunt 25 / Crawler 30)는 체력 ×0.5: 시작 무기(피해 16~31)로 한 대에 잡혀 초반 레벨업이 빠르다.
	// 1분 ×0.8 을 거쳐 2분에 예전 곡선(×1.5)으로 돌아간다
	DifficultyCurve.Add(MakeKey(0.f, 4.f, 14, 150, 0.5f, 1.f, 1.f, 1.f));
	DifficultyCurve.Add(MakeKey(1.f, 3.75f, 17, 375, 0.8f, 1.1f, 1.f, 1.1f));
	DifficultyCurve.Add(MakeKey(2.f, 3.5f, 20, 600, 1.5f, 1.2f, 1.f, 1.2f));
	DifficultyCurve.Add(MakeKey(5.f, 3.f, 26, 660, 2.5f, 1.6f, 1.08f, 1.5f));
	DifficultyCurve.Add(MakeKey(10.f, 2.5f, 34, 740, 5.f, 2.4f, 1.15f, 2.f));
	DifficultyCurve.Add(MakeKey(15.f, 2.f, 42, 800, 13.5f, 5.25f, 1.2f, 3.6f));
	DifficultyCurve.Add(MakeKey(20.f, 2.f, 48, 800, 21.f, 6.75f, 1.25f, 4.8f));

	// 보스: '숲의 군주' (몬스터 ForestLord). 15분 보스를 잡으면 스테이지 클리어
	BossWaves.Add(MakeBoss(5.f, TEXT("ForestLord"), NSLOCTEXT("SurvivorMonsters", "BossForestLord", "숲의 군주"), 1.f, 1.f, 1.f, false));
	BossWaves.Add(MakeBoss(10.f, TEXT("ForestLord"), NSLOCTEXT("SurvivorMonsters", "BossForestLordAwakened", "깨어난 숲의 군주"), 2.5f, 1.5f, 2.f, false));
	BossWaves.Add(MakeBoss(15.f, TEXT("ForestLord"), NSLOCTEXT("SurvivorMonsters", "BossForestLordFinal", "분노한 숲의 군주"), 5.f, 2.f, 3.f, true));

	// 보스 성소: KayKit Dungeon 장식 기둥 (CC0, 높이 4m × 1.25) + 빛기둥 FX + 소환 FX. 사실적 스타일은 Realistic.json 이 Paragon 석상으로 바꾼다
	SanctuaryMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Art/LowPoly/KayKit/Dungeon/pillar_decorated.pillar_decorated")));
	SanctuaryMeshScale = 1.25f;
	SanctuaryIdleFx = TSoftObjectPtr<UFXSystemAsset>(FSoftObjectPath(TEXT("/Game/ParagonMinions/FX/Particles/PlayerBuffs/P_CarriedBuff_GroundPickup_Gold.P_CarriedBuff_GroundPickup_Gold")));
	SanctuarySummonFx = TSoftObjectPtr<UFXSystemAsset>(FSoftObjectPath(TEXT("/Game/ParagonGideon/FX/Particles/Gideon/Skins/Undertow/P_Gideon_MeteorBigImpact_Undertow.P_Gideon_MeteorBigImpact_Undertow")));

	// Water 플러그인의 물 (물 위에는 스폰하지 않는다)
	WaterCollisionProfiles.Add(TEXT("WaterBodyCollision"));
}

FSurvivorDifficultyKey USurvivorMonsterSettings::EvaluateDifficulty(float ElapsedSeconds) const
{
	if (!bUseDifficultyCurve || DifficultyCurve.Num() == 0)
	{
		FSurvivorDifficultyKey Fixed;
		Fixed.SpawnInterval = SpawnInterval;
		Fixed.MonstersPerWave = MonstersPerWave;
		Fixed.MaxAliveMonsters = MaxAliveMonsters;
		return Fixed;
	}

	const float Minutes = FMath::Max(ElapsedSeconds, 0.f) / 60.f;
	if (Minutes <= DifficultyCurve[0].Minute)
	{
		return DifficultyCurve[0];
	}

	for (int32 Index = 1; Index < DifficultyCurve.Num(); ++Index)
	{
		const FSurvivorDifficultyKey& Prev = DifficultyCurve[Index - 1];
		const FSurvivorDifficultyKey& Next = DifficultyCurve[Index];
		if (Minutes > Next.Minute)
		{
			continue;
		}

		const float Span = Next.Minute - Prev.Minute;
		const float Alpha = Span > KINDA_SMALL_NUMBER ? FMath::Clamp((Minutes - Prev.Minute) / Span, 0.f, 1.f) : 1.f;
		FSurvivorDifficultyKey Result;
		Result.Minute = Minutes;
		Result.SpawnInterval = FMath::Lerp(Prev.SpawnInterval, Next.SpawnInterval, Alpha);
		Result.MonstersPerWave = FMath::RoundToInt(FMath::Lerp(static_cast<float>(Prev.MonstersPerWave), static_cast<float>(Next.MonstersPerWave), Alpha));
		Result.MaxAliveMonsters = FMath::RoundToInt(FMath::Lerp(static_cast<float>(Prev.MaxAliveMonsters), static_cast<float>(Next.MaxAliveMonsters), Alpha));
		Result.HealthScale = FMath::Lerp(Prev.HealthScale, Next.HealthScale, Alpha);
		Result.DamageScale = FMath::Lerp(Prev.DamageScale, Next.DamageScale, Alpha);
		Result.MoveSpeedScale = FMath::Lerp(Prev.MoveSpeedScale, Next.MoveSpeedScale, Alpha);
		Result.ExpScale = FMath::Lerp(Prev.ExpScale, Next.ExpScale, Alpha);
		return Result;
	}

	// 마지막 지점 뒤로는 마지막 값 유지
	return DifficultyCurve.Last();
}

const FSurvivorMonsterDefinition* USurvivorMonsterSettings::FindMonster(FName Id) const
{
	return Monsters.FindByPredicate([Id](const FSurvivorMonsterDefinition& Definition)
	{
		return Definition.Id == Id;
	});
}
