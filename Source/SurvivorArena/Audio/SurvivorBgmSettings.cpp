// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorBgmSettings.h"

USurvivorBgmSettings::USurvivorBgmSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("SurvivorBgm");
}

const FSurvivorStageBgm* USurvivorBgmSettings::FindStage(FName StageId) const
{
	return Stages.FindByPredicate([StageId](const FSurvivorStageBgm& Stage)
	{
		return Stage.StageId == StageId;
	});
}

const FSurvivorStageBgm* USurvivorBgmSettings::FindStageForMap(const FString& MapPackageName) const
{
	return Stages.FindByPredicate([&MapPackageName](const FSurvivorStageBgm& Stage)
	{
		return !Stage.Map.IsNull() && Stage.Map.ToSoftObjectPath().GetLongPackageName() == MapPackageName;
	});
}
