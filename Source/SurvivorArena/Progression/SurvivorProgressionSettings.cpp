// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorProgressionSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorProgression, Log, All);

namespace SurvivorProgressionPrivate
{
	/** a + b, int64 범위를 넘으면 최대값 */
	int64 SaturatingAdd(int64 A, int64 B, bool& bOutOverflow)
	{
		if (B > 0 && A > MAX_int64 - B)
		{
			bOutOverflow = true;
			return MAX_int64;
		}
		return A + B;
	}
}

USurvivorProgressionSettings::USurvivorProgressionSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("SurvivorProgression");
}

int64 USurvivorProgressionSettings::GetExpToNextLevel(int32 Level) const
{
	BuildTablesIfNeeded();
	return ExpToNextTable.IsValidIndex(Level) ? ExpToNextTable[Level] : 0;
}

int64 USurvivorProgressionSettings::GetTotalExpToReachLevel(int32 Level) const
{
	BuildTablesIfNeeded();
	return TotalExpTable[FMath::Clamp(Level, 0, TotalExpTable.Num() - 1)];
}

#if WITH_EDITOR
void USurvivorProgressionSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// 값이 바뀌면 다음 조회 때 다시 계산
	ExpToNextTable.Reset();
	TotalExpTable.Reset();
}
#endif

void USurvivorProgressionSettings::BuildTablesIfNeeded() const
{
	const int32 NumLevels = FMath::Max(MaxLevel, 1);
	if (ExpToNextTable.Num() == NumLevels && TotalExpTable.Num() == NumLevels + 1)
	{
		return;
	}

	const int32 BandSize = FMath::Max(LevelsPerBand, 1);
	const int64 FirstExp = FMath::Max<int64>(FirstBandExp, 1);
	const int64 SecondExp = FMath::Max<int64>(SecondBandExp, 1);

	ExpToNextTable.SetNumUninitialized(NumLevels);
	TotalExpTable.SetNumUninitialized(NumLevels + 1);
	TotalExpTable[0] = 0;

	bool bOverflow = false;
	int32 BandIndex = -1;
	int64 PrevBandExp = 0;
	int64 BandExp = 0;

	for (int32 Level = 0; Level < NumLevels; ++Level)
	{
		// 피보나치: 구간 0 = FirstExp, 구간 1 = SecondExp, 구간 n = 구간 n-1 + 구간 n-2
		const int32 TargetBand = Level / BandSize;
		while (BandIndex < TargetBand)
		{
			++BandIndex;
			int64 NextBandExp = 0;
			if (BandIndex == 0)
			{
				NextBandExp = FirstExp;
			}
			else if (BandIndex == 1)
			{
				NextBandExp = SecondExp;
			}
			else
			{
				NextBandExp = SurvivorProgressionPrivate::SaturatingAdd(PrevBandExp, BandExp, bOverflow);
			}
			PrevBandExp = BandExp;
			BandExp = NextBandExp;
		}

		ExpToNextTable[Level] = BandExp;
		TotalExpTable[Level + 1] = SurvivorProgressionPrivate::SaturatingAdd(TotalExpTable[Level], BandExp, bOverflow);
	}

	if (bOverflow)
	{
		UE_LOG(LogSurvivorProgression, Warning,
			TEXT("경험치 값이 int64 범위를 넘어서 최대값으로 고정했습니다 (MaxLevel=%d). 프로젝트 세팅 > 게임 > Survivor Progression 을 확인하세요."), MaxLevel);
	}

	UE_LOG(LogSurvivorProgression, Log, TEXT("경험치 테이블: 최대 레벨 %d, 레벨 0->1: %lld, 마지막 레벨업: %lld, 누적: %lld"),
		NumLevels, ExpToNextTable[0], ExpToNextTable.Last(), TotalExpTable.Last());
}
