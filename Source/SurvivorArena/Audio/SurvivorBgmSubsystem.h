// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/StreamableManager.h"
#include "Audio/SurvivorBgmSettings.h"
#include "SurvivorBgmSubsystem.generated.h"

class UAudioComponent;

/**
 * BGM 재생기 (월드마다 하나).
 * 곡 목록은 USurvivorBgmSettings(프로젝트 세팅 > 게임 > Survivor BGM)에서 가져오고, 여기서는 상황만 지정한다.
 *
 *  - 게임 시작: ASurvivorGameMode::BeginPlay 가 StartStage() 를 불러 현재 맵의 스테이지 일반 BGM을 튼다.
 *  - 보스 등장: PlayStageBossBgm() / 최종 보스: PlayFinalBossBgm() / 보스 처치 후: PlayStageBgm()
 *  - 곡이 바뀔 때는 이전 곡 FadeOutTime, 새 곡 FadeInTime 으로 크로스페이드한다.
 *  - 곡은 비동기로 로드하고, 사운드 자체가 루프가 아니어도 끝나면 처음부터 다시 재생한다.
 *
 * 블루프린트: "Get SurvivorBgmSubsystem" 노드로 접근.
 * 콘솔(테스트용): Survivor.Bgm stage [StageId] | boss | final | stop
 */
UCLASS()
class SURVIVORARENA_API USurvivorBgmSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static USurvivorBgmSubsystem* Get(const UObject* WorldContextObject);

	virtual void Deinitialize() override;

	/** 스테이지를 정하고 그 스테이지의 일반 BGM을 튼다. None이면 현재 맵에 맞는 스테이지(없으면 목록의 첫 스테이지). */
	UFUNCTION(BlueprintCallable, Category = "Survivor|BGM")
	void StartStage(FName StageId = NAME_None);

	/** 현재 스테이지의 일반 BGM (보스 처치 후 복귀 등) */
	UFUNCTION(BlueprintCallable, Category = "Survivor|BGM")
	void PlayStageBgm();

	/** 현재 스테이지의 보스전 BGM */
	UFUNCTION(BlueprintCallable, Category = "Survivor|BGM")
	void PlayStageBossBgm();

	/** 최종 보스전 BGM */
	UFUNCTION(BlueprintCallable, Category = "Survivor|BGM")
	void PlayFinalBossBgm();

	/** BGM 끄기. FadeOutTime < 0 이면 지금 곡의 FadeOutTime 사용 */
	UFUNCTION(BlueprintCallable, Category = "Survivor|BGM")
	void StopBgm(float FadeOutTime = -1.f);

	UFUNCTION(BlueprintPure, Category = "Survivor|BGM")
	FName GetCurrentStageId() const { return CurrentStageId; }

	UFUNCTION(BlueprintPure, Category = "Survivor|BGM")
	ESurvivorBgmType GetCurrentBgmType() const { return RequestedType; }

protected:
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
	const FSurvivorStageBgm* FindCurrentStage() const;

	/** 스테이지를 찾아 현재 스테이지로 정하고 그 스테이지 곡들을 미리 로드한다. None이면 현재 맵 기준. */
	const FSurvivorStageBgm* ResolveStage(FName StageId);
	void PreloadStage(const FSurvivorStageBgm& Stage);

	void RequestTrack(const FSurvivorBgmTrack& Track, ESurvivorBgmType Type);
	void OnTrackLoaded(int32 RequestSerial);
	void StartRequestedTrack();
	void RetireCurrent(float FadeOutTime);
	void HandleAudioFinished(UAudioComponent* Component);
	void CancelPendingLoad();

	/** 지금 재생 중인 BGM */
	UPROPERTY(Transient)
	UAudioComponent* CurrentComponent = nullptr;

	/** 페이드 아웃 중인 이전 BGM (끝나면 스스로 파괴됨) */
	UPROPERTY(Transient)
	TArray<UAudioComponent*> RetiringComponents;

	FName CurrentStageId;

	/** 요청된 곡 (로딩 중일 수 있음) */
	ESurvivorBgmType RequestedType = ESurvivorBgmType::None;
	FSurvivorBgmTrack RequestedTrack;
	int32 RequestSerial = 0;

	/** CurrentComponent 가 재생 중인 곡 */
	FSurvivorBgmTrack PlayingTrack;
	double PlayingStartTime = 0.0;

	FStreamableManager Streamable;
	TSharedPtr<FStreamableHandle> PendingLoad;

	/** 현재 스테이지의 일반/보스 곡과 최종 보스 곡을 메모리에 붙잡아 두어 전환 시 끊김이 없게 한다 */
	TSharedPtr<FStreamableHandle> PreloadHandle;
};
