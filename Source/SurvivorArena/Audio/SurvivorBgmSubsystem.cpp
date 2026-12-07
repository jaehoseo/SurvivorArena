// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorBgmSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Options/SurvivorOptionSettings.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorBgm, Log, All);

namespace SurvivorBgm
{
	/** 이보다 빨리 끝난 곡은 반복하지 않는다 (재생 실패나 다른 소리에 밀려난 경우의 무한 재시작 방지) */
	constexpr double MinLoopSeconds = 1.0;

	const TCHAR* TypeName(ESurvivorBgmType Type)
	{
		switch (Type)
		{
		case ESurvivorBgmType::Stage:		return TEXT("Stage");
		case ESurvivorBgmType::StageBoss:	return TEXT("StageBoss");
		case ESurvivorBgmType::FinalBoss:	return TEXT("FinalBoss");
		default:							return TEXT("None");
		}
	}

	void HandleConsoleCommand(const TArray<FString>& Args, UWorld* World)
	{
		USurvivorBgmSubsystem* Bgm = USurvivorBgmSubsystem::Get(World);
		if (!Bgm)
		{
			UE_LOG(LogSurvivorBgm, Warning, TEXT("Survivor.Bgm: 게임(PIE) 중에만 사용할 수 있습니다."));
			return;
		}

		const FString Command = Args.Num() > 0 ? Args[0].ToLower() : FString();
		if (Command == TEXT("stage"))
		{
			if (Args.Num() > 1)
			{
				Bgm->StartStage(FName(*Args[1]));
			}
			else
			{
				Bgm->PlayStageBgm();
			}
		}
		else if (Command == TEXT("boss"))
		{
			Bgm->PlayStageBossBgm();
		}
		else if (Command == TEXT("final"))
		{
			Bgm->PlayFinalBossBgm();
		}
		else if (Command == TEXT("stop"))
		{
			Bgm->StopBgm();
		}
		else
		{
			UE_LOG(LogSurvivorBgm, Display, TEXT("사용법: Survivor.Bgm stage [StageId] | boss | final | stop  (현재: %s / %s)"),
				*Bgm->GetCurrentStageId().ToString(), TypeName(Bgm->GetCurrentBgmType()));
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs ConsoleCommand(
		TEXT("Survivor.Bgm"),
		TEXT("BGM 전환 테스트: Survivor.Bgm stage [StageId] | boss | final | stop"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleConsoleCommand));
}

USurvivorBgmSubsystem* USurvivorBgmSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<USurvivorBgmSubsystem>() : nullptr;
}

bool USurvivorBgmSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	// 에디터 월드(레벨 편집 중)에서는 만들지 않는다
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USurvivorBgmSubsystem::Deinitialize()
{
	CancelPendingLoad();
	PreloadHandle.Reset();

	auto StopAndDestroy = [this](UAudioComponent* Component)
	{
		if (IsValid(Component))
		{
			Component->OnAudioFinishedNative.RemoveAll(this);
			Component->Stop();
			Component->DestroyComponent();
		}
	};

	StopAndDestroy(CurrentComponent);
	for (UAudioComponent* Component : RetiringComponents)
	{
		StopAndDestroy(Component);
	}

	CurrentComponent = nullptr;
	RetiringComponents.Reset();
	RequestedType = ESurvivorBgmType::None;

	Super::Deinitialize();
}

void USurvivorBgmSubsystem::StartStage(FName StageId)
{
	if (const FSurvivorStageBgm* Stage = ResolveStage(StageId))
	{
		RequestTrack(Stage->Normal, ESurvivorBgmType::Stage);
	}
}

void USurvivorBgmSubsystem::PlayStageBgm()
{
	const FSurvivorStageBgm* Stage = FindCurrentStage();
	if (!Stage)
	{
		Stage = ResolveStage(NAME_None);
	}

	if (Stage)
	{
		RequestTrack(Stage->Normal, ESurvivorBgmType::Stage);
	}
}

void USurvivorBgmSubsystem::PlayStageBossBgm()
{
	const FSurvivorStageBgm* Stage = FindCurrentStage();
	if (!Stage)
	{
		Stage = ResolveStage(NAME_None);
	}

	if (Stage)
	{
		RequestTrack(Stage->Boss, ESurvivorBgmType::StageBoss);
	}
}

void USurvivorBgmSubsystem::PlayFinalBossBgm()
{
	RequestTrack(USurvivorBgmSettings::Get()->FinalBoss, ESurvivorBgmType::FinalBoss);
}

void USurvivorBgmSubsystem::StopBgm(float FadeOutTime)
{
	CancelPendingLoad();
	++RequestSerial;

	RequestedType = ESurvivorBgmType::None;
	RequestedTrack = FSurvivorBgmTrack();

	RetireCurrent(FadeOutTime >= 0.f ? FadeOutTime : PlayingTrack.FadeOutTime);
}

const FSurvivorStageBgm* USurvivorBgmSubsystem::FindCurrentStage() const
{
	return CurrentStageId.IsNone() ? nullptr : USurvivorBgmSettings::Get()->FindStage(CurrentStageId);
}

const FSurvivorStageBgm* USurvivorBgmSubsystem::ResolveStage(FName StageId)
{
	const USurvivorBgmSettings* Settings = USurvivorBgmSettings::Get();
	const FSurvivorStageBgm* Stage = nullptr;

	if (StageId.IsNone())
	{
		const FString MapName = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
		Stage = Settings->FindStageForMap(MapName);
		if (!Stage && Settings->Stages.Num() > 0)
		{
			Stage = &Settings->Stages[0];
			UE_LOG(LogSurvivorBgm, Log, TEXT("맵 %s 에 지정된 스테이지가 없어 첫 스테이지(%s)를 사용합니다."),
				*MapName, *Stage->StageId.ToString());
		}
	}
	else
	{
		Stage = Settings->FindStage(StageId);
	}

	if (!Stage)
	{
		UE_LOG(LogSurvivorBgm, Warning, TEXT("BGM 스테이지를 찾을 수 없습니다: %s (프로젝트 세팅 > 게임 > Survivor BGM > Stages)"),
			StageId.IsNone() ? TEXT("(현재 맵)") : *StageId.ToString());
		return nullptr;
	}

	if (Stage->StageId != CurrentStageId || !PreloadHandle.IsValid())
	{
		CurrentStageId = Stage->StageId;
		PreloadStage(*Stage);
	}
	return Stage;
}

void USurvivorBgmSubsystem::PreloadStage(const FSurvivorStageBgm& Stage)
{
	TArray<FSoftObjectPath> Paths;
	for (const FSurvivorBgmTrack* Track : { &Stage.Normal, &Stage.Boss, &USurvivorBgmSettings::Get()->FinalBoss })
	{
		if (Track->IsSet())
		{
			Paths.AddUnique(Track->Sound.ToSoftObjectPath());
		}
	}

	PreloadHandle.Reset();
	if (Paths.Num() > 0)
	{
		PreloadHandle = Streamable.RequestAsyncLoad(Paths, FStreamableDelegate(), FStreamableManager::DefaultAsyncLoadPriority);
	}
}

void USurvivorBgmSubsystem::RequestTrack(const FSurvivorBgmTrack& Track, ESurvivorBgmType Type)
{
	if (!Track.IsSet())
	{
		UE_LOG(LogSurvivorBgm, Warning, TEXT("%s BGM이 비어 있어 음악을 바꾸지 않습니다 (프로젝트 세팅 > 게임 > Survivor BGM)."),
			SurvivorBgm::TypeName(Type));
		return;
	}

	// 같은 곡이 이미 나오고(또는 로딩 중이고) 있으면 처음부터 다시 틀지 않는다
	const bool bSameSound = RequestedType != ESurvivorBgmType::None && RequestedTrack.Sound == Track.Sound;
	RequestedType = Type;
	RequestedTrack = Track;
	if (bSameSound && (IsValid(CurrentComponent) || PendingLoad.IsValid()))
	{
		return;
	}

	CancelPendingLoad();
	const int32 Serial = ++RequestSerial;

	if (Track.Sound.Get())
	{
		StartRequestedTrack();
		return;
	}

	PendingLoad = Streamable.RequestAsyncLoad(Track.Sound.ToSoftObjectPath(),
		FStreamableDelegate::CreateUObject(this, &USurvivorBgmSubsystem::OnTrackLoaded, Serial),
		FStreamableManager::AsyncLoadHighPriority);
}

void USurvivorBgmSubsystem::OnTrackLoaded(int32 Serial)
{
	// 로딩 중에 다른 곡이 요청되었으면 무시
	if (Serial == RequestSerial)
	{
		StartRequestedTrack();
	}
}

void USurvivorBgmSubsystem::StartRequestedTrack()
{
	USoundBase* Sound = RequestedTrack.Sound.Get();
	if (!Sound)
	{
		UE_LOG(LogSurvivorBgm, Warning, TEXT("BGM을 불러오지 못했습니다: %s"), *RequestedTrack.Sound.ToString());
		PendingLoad.Reset();
		return;
	}

	const USurvivorBgmSettings* Settings = USurvivorBgmSettings::Get();

	// 이전 곡은 페이드 아웃, 새 곡은 페이드 인 (크로스페이드)
	RetireCurrent(PlayingTrack.FadeOutTime);

	UAudioComponent* Component = UGameplayStatics::CreateSound2D(GetWorld(), Sound,
		RequestedTrack.Volume * Settings->MasterVolume, 1.f, 0.f, nullptr,
		/*bPersistAcrossLevelTransition*/ false, /*bAutoDestroy*/ false);
	PendingLoad.Reset();

	if (!Component)
	{
		UE_LOG(LogSurvivorBgm, Log, TEXT("오디오가 꺼져 있어 BGM을 재생하지 않습니다."));
		return;
	}

	Component->bIsUISound = Settings->bPlayWhilePaused;
	Component->bIsMusic = true;

	// 사운드 클래스가 없는 곡(직접 임포트한 음악 등)도 옵션의 '배경음' 볼륨을 따르도록 BGM 클래스를 지정
	const TArray<TSoftObjectPtr<USoundClass>>& BgmClasses = USurvivorOptionSettings::Get()->BgmSoundClasses;
	if (!Sound->SoundClassObject && BgmClasses.Num() > 0)
	{
		Component->SoundClassOverride = BgmClasses[0].LoadSynchronous();
	}
	Component->OnAudioFinishedNative.AddUObject(this, &USurvivorBgmSubsystem::HandleAudioFinished);
	Component->FadeIn(RequestedTrack.FadeInTime, 1.f, 0.f, EAudioFaderCurve::Linear);

	CurrentComponent = Component;
	PlayingTrack = RequestedTrack;
	PlayingStartTime = FPlatformTime::Seconds();

	UE_LOG(LogSurvivorBgm, Log, TEXT("BGM [%s] %s"), SurvivorBgm::TypeName(RequestedType), *Sound->GetPathName());
}

void USurvivorBgmSubsystem::RetireCurrent(float FadeOutTime)
{
	UAudioComponent* Old = CurrentComponent;
	CurrentComponent = nullptr;

	if (!IsValid(Old))
	{
		return;
	}

	if (Old->IsPlaying() && FadeOutTime > 0.f)
	{
		// 페이드가 끝나면 HandleAudioFinished 를 거쳐 스스로 파괴된다
		Old->bAutoDestroy = true;
		RetiringComponents.Add(Old);
		Old->FadeOut(FadeOutTime, 0.f, EAudioFaderCurve::SCurve);
	}
	else
	{
		Old->OnAudioFinishedNative.RemoveAll(this);
		Old->Stop();
		Old->DestroyComponent();
	}
}

void USurvivorBgmSubsystem::HandleAudioFinished(UAudioComponent* Component)
{
	if (RetiringComponents.Remove(Component) > 0)
	{
		return;
	}

	if (Component != CurrentComponent)
	{
		return;
	}

	// 루프가 아닌 사운드가 끝까지 재생됨 -> 처음부터 다시
	const double Now = FPlatformTime::Seconds();
	if (Now - PlayingStartTime >= SurvivorBgm::MinLoopSeconds)
	{
		PlayingStartTime = Now;
		Component->Play(0.f);
		return;
	}

	UE_LOG(LogSurvivorBgm, Warning, TEXT("BGM이 시작 직후 멈춰서 다시 재생하지 않습니다: %s"), *GetNameSafe(Component->Sound));
}

void USurvivorBgmSubsystem::CancelPendingLoad()
{
	if (PendingLoad.IsValid())
	{
		PendingLoad->CancelHandle();
		PendingLoad.Reset();
	}
}
