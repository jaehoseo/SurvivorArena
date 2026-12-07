// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "SurvivorOptionSettings.generated.h"

class USoundClass;

/**
 * 옵션 기능의 프로젝트 설정 (사용자별 값이 아니라 게임 데이터).
 * 에디터의 [프로젝트 세팅 > 게임 > Survivor Options] 에서 바꿀 수 있고,
 * Config/DefaultGame.ini 의 [/Script/SurvivorArena.SurvivorOptionSettings] 섹션에 저장된다.
 * 사용자가 고른 값(볼륨, 품질 등)은 USurvivorGameUserSettings 가 GameUserSettings.ini 에 저장한다.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Survivor Options"))
class SURVIVORARENA_API USurvivorOptionSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USurvivorOptionSettings();

	static const USurvivorOptionSettings* Get() { return GetDefault<USurvivorOptionSettings>(); }

	/**
	 * '효과음' 볼륨이 적용되는 사운드 클래스 (자식 클래스까지 함께 조절됨).
	 * 클래스의 Volume 값을 직접 바꾼다.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Sound")
	TArray<TSoftObjectPtr<USoundClass>> SfxSoundClasses;

	/** '배경음' 볼륨이 적용되는 사운드 클래스. 첫 번째 클래스는 사운드 클래스가 없는 BGM에도 지정된다. */
	UPROPERTY(Config, EditAnywhere, Category = "Sound")
	TArray<TSoftObjectPtr<USoundClass>> BgmSoundClasses;

	/** 인게임 옵션 팝업 뒤 게임 화면 블러 세기 (0~100, 30 = 30%) */
	UPROPERTY(Config, EditAnywhere, Category = "Popup", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float PopupBlurStrength = 30.f;
};
