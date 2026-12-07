// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SurvivorArtStyleTypes.generated.h"

/** 아트 스타일: 타이틀 화면 옵션에서 고른다 (게임 중에는 바꿀 수 없음). 적용은 USurvivorArtStyleSubsystem */
UENUM(BlueprintType)
enum class ESurvivorArtStyle : uint8
{
	/** 사실적 (Content/Data/ArtSets/Realistic.json) */
	Realistic,
	/** 로우폴리 (Content/Data/ArtSets/LowPoly.json) */
	LowPoly,
};
