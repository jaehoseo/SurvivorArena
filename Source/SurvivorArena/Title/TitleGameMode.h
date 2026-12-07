// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TitleGameMode.generated.h"

/**
 * 타이틀 화면용 게임 모드.
 * 폰 없이 ATitlePlayerController만 만들고, 컨트롤러가 타이틀 메뉴 UI를 띄운다.
 */
UCLASS()
class SURVIVORARENA_API ATitleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATitleGameMode();
};
