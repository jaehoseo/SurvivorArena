// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Art/SurvivorArtStyleTypes.h"
#include "GameFramework/GameUserSettings.h"
#include "SurvivorGameUserSettings.generated.h"

/** 품질 단계 수: 0 낮음, 1 중간, 2 높음, 3 최고 */
constexpr int32 SurvivorNumQualityLevels = 4;

/**
 * 사용자 옵션 (아트 스타일, 효과음/배경음 볼륨, 그래픽/이펙트 품질, 데미지 숫자 표시, 데미지 미터 표시).
 * 엔진의 GameUserSettings 를 이 클래스로 교체해서 사용한다 (DefaultEngine.ini 의 GameUserSettingsClassName).
 * 값은 Saved/Config/Windows/GameUserSettings.ini 에 저장된다.
 *
 * Set* 함수는 바로 적용만 하고 저장하지 않는다. 옵션 창을 닫을 때 SaveSettings() 로 저장한다.
 */
UCLASS(Config = GameUserSettings, ConfigDoNotCheckDefaults)
class SURVIVORARENA_API USurvivorGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	USurvivorGameUserSettings(const FObjectInitializer& ObjectInitializer);

	/** 엔진의 GameUserSettings. 설정 클래스가 교체되지 않았으면 nullptr */
	static USurvivorGameUserSettings* Get();

	/** 저장된 볼륨/품질을 지금 월드에 적용 (타이틀/인게임 시작 시) */
	void ApplyRuntimeSettings();

	// --- 볼륨 (0~1) ---
	UFUNCTION(BlueprintPure, Category = "Survivor|Options")
	float GetSfxVolume() const { return SfxVolume; }

	UFUNCTION(BlueprintCallable, Category = "Survivor|Options")
	void SetSfxVolume(float Volume);

	UFUNCTION(BlueprintPure, Category = "Survivor|Options")
	float GetBgmVolume() const { return BgmVolume; }

	UFUNCTION(BlueprintCallable, Category = "Survivor|Options")
	void SetBgmVolume(float Volume);

	// --- 품질 (0~3) ---
	/** 그래픽 품질: 시야 거리, 안티에일리어싱, 그림자, 포스트 프로세스, 텍스처, 폴리지, 셰이딩 (렌더 해상도는 그대로) */
	UFUNCTION(BlueprintPure, Category = "Survivor|Options")
	int32 GetGraphicsQuality() const;

	UFUNCTION(BlueprintCallable, Category = "Survivor|Options")
	void SetGraphicsQuality(int32 Level);

	/** 이펙트 품질: 파티클/나이아가라 (sg.EffectsQuality) */
	UFUNCTION(BlueprintPure, Category = "Survivor|Options")
	int32 GetVfxQuality() const;

	UFUNCTION(BlueprintCallable, Category = "Survivor|Options")
	void SetVfxQuality(int32 Level);

	// --- 데미지 숫자 ---
	/** 데미지 숫자 표시 여부. 데미지 숫자를 띄우는 코드에서 이 값을 확인한다. */
	UFUNCTION(BlueprintPure, Category = "Survivor|Options")
	bool GetShowDamageNumbers() const { return bShowDamageNumbers; }

	UFUNCTION(BlueprintCallable, Category = "Survivor|Options")
	void SetShowDamageNumbers(bool bShow);

	/** 설정 클래스가 없을 때도 안전하게 쓸 수 있는 조회 함수 (기본값: 표시) */
	static bool ShouldShowDamageNumbers();

	// --- 데미지 미터 ---
	/** HUD 오른쪽의 무기별 최근 피해 미터 표시 여부 */
	UFUNCTION(BlueprintPure, Category = "Survivor|Options")
	bool GetShowDamageMeter() const { return bShowDamageMeter; }

	UFUNCTION(BlueprintCallable, Category = "Survivor|Options")
	void SetShowDamageMeter(bool bShow);

	/** 설정 클래스가 없을 때도 안전하게 쓸 수 있는 조회 함수 (기본값: 표시) */
	static bool ShouldShowDamageMeter();

	// --- 아트 스타일 (타이틀 화면에서만 바꾼다. 적용: USurvivorArtStyleSubsystem) ---
	UFUNCTION(BlueprintPure, Category = "Survivor|Options")
	ESurvivorArtStyle GetArtStyle() const { return ArtStyle; }

	/** 값만 바꾼다. 적용은 USurvivorArtStyleSubsystem::ApplyStyle */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Options")
	void SetArtStyle(ESurvivorArtStyle Style) { ArtStyle = Style; }

	virtual void SetToDefaults() override;

private:
	void ApplySoundVolumes() const;
	void ApplyQualityLevels();

	UPROPERTY(Config)
	float SfxVolume = 1.f;

	UPROPERTY(Config)
	float BgmVolume = 1.f;

	/** -1: 아직 고른 적 없음 (현재 엔진 품질을 그대로 사용) */
	UPROPERTY(Config)
	int32 GraphicsQuality = -1;

	UPROPERTY(Config)
	int32 VfxQuality = -1;

	UPROPERTY(Config)
	bool bShowDamageNumbers = true;

	UPROPERTY(Config)
	bool bShowDamageMeter = true;

	UPROPERTY(Config)
	ESurvivorArtStyle ArtStyle = ESurvivorArtStyle::Realistic;
};
