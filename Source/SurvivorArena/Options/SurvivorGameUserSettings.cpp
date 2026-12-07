// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorGameUserSettings.h"

#include "Engine/Engine.h"
#include "Options/SurvivorOptionSettings.h"
#include "Scalability.h"
#include "Sound/SoundClass.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorOptions, Log, All);

namespace SurvivorOptionsPrivate
{
	int32 ClampQuality(int32 Level)
	{
		return FMath::Clamp(Level, 0, SurvivorNumQualityLevels - 1);
	}

	void SetClassVolumes(const TArray<TSoftObjectPtr<USoundClass>>& SoundClasses, float Volume)
	{
		for (const TSoftObjectPtr<USoundClass>& SoundClassPtr : SoundClasses)
		{
			if (USoundClass* SoundClass = SoundClassPtr.LoadSynchronous())
			{
				// 클래스 볼륨을 직접 바꾸면 매 오디오 업데이트마다 자식 클래스까지 반영된다
				SoundClass->Properties.Volume = Volume;
			}
			else if (!SoundClassPtr.IsNull())
			{
				UE_LOG(LogSurvivorOptions, Warning, TEXT("사운드 클래스를 찾을 수 없습니다: %s"), *SoundClassPtr.ToString());
			}
		}
	}
}

USurvivorGameUserSettings::USurvivorGameUserSettings(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

USurvivorGameUserSettings* USurvivorGameUserSettings::Get()
{
	USurvivorGameUserSettings* Settings = GEngine ? Cast<USurvivorGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
	if (!Settings)
	{
		static bool bWarned = false;
		if (!bWarned)
		{
			bWarned = true;
			UE_LOG(LogSurvivorOptions, Error,
				TEXT("GameUserSettings가 USurvivorGameUserSettings가 아닙니다. DefaultEngine.ini [/Script/Engine.Engine] GameUserSettingsClassName 을 확인하고 에디터를 다시 시작하세요."));
		}
	}
	return Settings;
}

bool USurvivorGameUserSettings::ShouldShowDamageNumbers()
{
	const USurvivorGameUserSettings* Settings = Get();
	return Settings ? Settings->GetShowDamageNumbers() : true;
}

bool USurvivorGameUserSettings::ShouldShowDamageMeter()
{
	const USurvivorGameUserSettings* Settings = Get();
	return Settings ? Settings->GetShowDamageMeter() : true;
}

void USurvivorGameUserSettings::ApplyRuntimeSettings()
{
	ApplySoundVolumes();
	ApplyQualityLevels();
}

void USurvivorGameUserSettings::SetSfxVolume(float Volume)
{
	SfxVolume = FMath::Clamp(Volume, 0.f, 1.f);
	ApplySoundVolumes();
}

void USurvivorGameUserSettings::SetBgmVolume(float Volume)
{
	BgmVolume = FMath::Clamp(Volume, 0.f, 1.f);
	ApplySoundVolumes();
}

int32 USurvivorGameUserSettings::GetGraphicsQuality() const
{
	if (GraphicsQuality >= 0)
	{
		return SurvivorOptionsPrivate::ClampQuality(GraphicsQuality);
	}
	// 아직 고른 적 없으면 지금 엔진 품질 (그림자 품질 기준)
	return SurvivorOptionsPrivate::ClampQuality(Scalability::GetQualityLevels().ShadowQuality);
}

void USurvivorGameUserSettings::SetGraphicsQuality(int32 Level)
{
	GraphicsQuality = SurvivorOptionsPrivate::ClampQuality(Level);
	ApplyQualityLevels();
}

int32 USurvivorGameUserSettings::GetVfxQuality() const
{
	if (VfxQuality >= 0)
	{
		return SurvivorOptionsPrivate::ClampQuality(VfxQuality);
	}
	return SurvivorOptionsPrivate::ClampQuality(Scalability::GetQualityLevels().EffectsQuality);
}

void USurvivorGameUserSettings::SetVfxQuality(int32 Level)
{
	VfxQuality = SurvivorOptionsPrivate::ClampQuality(Level);
	ApplyQualityLevels();
}

void USurvivorGameUserSettings::SetShowDamageNumbers(bool bShow)
{
	bShowDamageNumbers = bShow;
}

void USurvivorGameUserSettings::SetShowDamageMeter(bool bShow)
{
	bShowDamageMeter = bShow;
}

void USurvivorGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();

	SfxVolume = 1.f;
	BgmVolume = 1.f;
	GraphicsQuality = -1;
	VfxQuality = -1;
	bShowDamageNumbers = true;
	bShowDamageMeter = true;
	ArtStyle = ESurvivorArtStyle::Realistic;
}

void USurvivorGameUserSettings::ApplySoundVolumes() const
{
	const USurvivorOptionSettings* Options = USurvivorOptionSettings::Get();
	SurvivorOptionsPrivate::SetClassVolumes(Options->SfxSoundClasses, SfxVolume);
	SurvivorOptionsPrivate::SetClassVolumes(Options->BgmSoundClasses, BgmVolume);
}

void USurvivorGameUserSettings::ApplyQualityLevels()
{
	if (GraphicsQuality < 0 && VfxQuality < 0)
	{
		return;
	}

	Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();

	if (GraphicsQuality >= 0)
	{
		const int32 Level = SurvivorOptionsPrivate::ClampQuality(GraphicsQuality);
		Levels.ViewDistanceQuality = Level;
		Levels.AntiAliasingQuality = Level;
		Levels.ShadowQuality = Level;
		Levels.PostProcessQuality = Level;
		Levels.TextureQuality = Level;
		Levels.FoliageQuality = Level;
		Levels.ShadingQuality = Level;
	}

	if (VfxQuality >= 0)
	{
		Levels.EffectsQuality = SurvivorOptionsPrivate::ClampQuality(VfxQuality);
	}

	Scalability::SetQualityLevels(Levels);

	// SaveSettings() 가 같은 값을 [ScalabilityGroups] 에 저장하도록 맞춰 둔다
	ScalabilityQuality = Levels;
}
