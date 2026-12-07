// Fill out your copyright notice in the Description page of Project Settings.

#include "TitleGameMode.h"

#include "TitlePlayerController.h"

ATitleGameMode::ATitleGameMode()
{
	PlayerControllerClass = ATitlePlayerController::StaticClass();
	DefaultPawnClass = nullptr; // 타이틀 화면에는 조작할 캐릭터가 없음
}
