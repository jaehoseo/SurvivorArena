// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorLoadingSettings.h"

#include "Engine/Texture2D.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "SurvivorLoading"

USurvivorLoadingSettings::USurvivorLoadingSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("SurvivorLoading");

	// 맵마다의 제목/그림(Screens)은 아트 스타일 파일이 넣는다 (Tools/ArtImport/lowpoly_map.py, realistic_map.py 가 적음).
	// 목록에 없는 맵은 DefaultBackground (비어 있으면 그림 없이 어두운 바탕)
}

const FSurvivorLoadingScreenInfo* USurvivorLoadingSettings::FindScreenForMap(const FString& MapPackageName) const
{
	const FString CleanName = UWorld::RemovePIEPrefix(MapPackageName);
	return Screens.FindByPredicate([&CleanName](const FSurvivorLoadingScreenInfo& Screen)
	{
		return !Screen.Map.IsNull() && Screen.Map.GetLongPackageName() == CleanName;
	});
}

#undef LOCTEXT_NAMESPACE
