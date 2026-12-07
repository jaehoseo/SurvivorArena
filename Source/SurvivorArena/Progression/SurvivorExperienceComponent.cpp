// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorExperienceComponent.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Progression/SurvivorProgressionSettings.h"
#include "Stats/SurvivorStatComponent.h"
#include "Stats/SurvivorStatSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorExperience, Log, All);

namespace SurvivorExperiencePrivate
{
	void LogState(const USurvivorExperienceComponent& Experience)
	{
		UE_LOG(LogSurvivorExperience, Display, TEXT("레벨 %d, 경험치 %lld / %lld (누적 %lld)"),
			Experience.GetPlayerLevel(), Experience.GetExp(), Experience.GetExpToNextLevel(), Experience.GetTotalExp());
	}

	void HandleAddExpCommand(const TArray<FString>& Args, UWorld* World)
	{
		USurvivorExperienceComponent* Experience = USurvivorExperienceComponent::FindForLocalPlayer(World);
		if (!Experience)
		{
			UE_LOG(LogSurvivorExperience, Warning, TEXT("Survivor.AddExp: 게임 중인 플레이어 캐릭터가 없습니다."));
			return;
		}

		if (Args.Num() > 0)
		{
			const int64 Requested = FCString::Atoi64(*Args[0]);
			const int64 Gained = Experience->AddExp(Requested);
			UE_LOG(LogSurvivorExperience, Display, TEXT("경험치 %lld x %.2f -> %lld"), Requested, Experience->GetExpGainMultiplier(), Gained);
		}
		LogState(*Experience);
	}

	void HandleSetLevelCommand(const TArray<FString>& Args, UWorld* World)
	{
		USurvivorExperienceComponent* Experience = USurvivorExperienceComponent::FindForLocalPlayer(World);
		if (!Experience)
		{
			UE_LOG(LogSurvivorExperience, Warning, TEXT("Survivor.SetLevel: 게임 중인 플레이어 캐릭터가 없습니다."));
			return;
		}

		if (Args.Num() > 0)
		{
			Experience->SetPlayerLevel(FCString::Atoi(*Args[0]));
		}
		LogState(*Experience);
	}

	static FAutoConsoleCommandWithWorldAndArgs AddExpCommand(
		TEXT("Survivor.AddExp"),
		TEXT("경험치 추가 (테스트용). 예: Survivor.AddExp 25  /  인자 없이 쓰면 현재 상태 출력"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleAddExpCommand));

	static FAutoConsoleCommandWithWorldAndArgs SetLevelCommand(
		TEXT("Survivor.SetLevel"),
		TEXT("레벨 지정, 경험치는 0 (테스트용). 예: Survivor.SetLevel 395"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleSetLevelCommand));
}

USurvivorExperienceComponent::USurvivorExperienceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

USurvivorExperienceComponent* USurvivorExperienceComponent::FindForLocalPlayer(const UObject* WorldContextObject)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(WorldContextObject, 0);
	return Pawn ? Pawn->FindComponentByClass<USurvivorExperienceComponent>() : nullptr;
}

float USurvivorExperienceComponent::GetExpGainMultiplier() const
{
	const AActor* OwnerActor = GetOwner();
	const USurvivorStatComponent* Stats = OwnerActor ? OwnerActor->FindComponentByClass<USurvivorStatComponent>() : nullptr;
	return Stats ? FMath::Max(Stats->GetStat(SurvivorStats::ExpGain()), 0.f) : 1.f;
}

int64 USurvivorExperienceComponent::AddExp(int64 Amount)
{
	if (Amount <= 0 || IsMaxLevel())
	{
		return 0;
	}

	const double Multiplier = GetExpGainMultiplier();
	int64 Gained = Amount;
	if (Multiplier != 1.0)
	{
		// 소수점 아래는 모아 뒀다가 다음 획득 때 더한다 (1 x 1.5 를 여러 번 먹어도 손해가 없게)
		const double Scaled = static_cast<double>(Amount) * Multiplier + ExpRemainder;
		const double Whole = FMath::FloorToDouble(Scaled);
		ExpRemainder = Scaled - Whole;
		Gained = Whole >= 9.0e18 ? MAX_int64 : static_cast<int64>(Whole);
	}

	if (Gained > 0)
	{
		AddExpInternal(Gained);
	}
	return Gained;
}

void USurvivorExperienceComponent::AddExpInternal(int64 Amount)
{
	const USurvivorProgressionSettings* Settings = USurvivorProgressionSettings::Get();

	Exp = (Exp > MAX_int64 - Amount) ? MAX_int64 : Exp + Amount;

	// 남는 경험치는 이월하면서 오를 수 있는 만큼 올린다
	TArray<int32, TInlineAllocator<8>> GainedLevels;
	while (!IsMaxLevel())
	{
		const int64 Required = Settings->GetExpToNextLevel(PlayerLevel);
		if (Exp < Required)
		{
			break;
		}

		Exp -= Required;
		++PlayerLevel;
		GainedLevels.Add(PlayerLevel);
	}

	if (IsMaxLevel())
	{
		Exp = 0;
	}

	OnExperienceChanged.Broadcast(this);

	for (const int32 GainedLevel : GainedLevels)
	{
		UE_LOG(LogSurvivorExperience, Log, TEXT("레벨 업! -> %d"), GainedLevel);
		OnLevelUp.Broadcast(GainedLevel);
	}
}

void USurvivorExperienceComponent::SetPlayerLevel(int32 NewLevel)
{
	PlayerLevel = FMath::Clamp(NewLevel, 0, USurvivorProgressionSettings::Get()->MaxLevel);
	Exp = 0;
	OnExperienceChanged.Broadcast(this);
}

int64 USurvivorExperienceComponent::GetExpToNextLevel() const
{
	return USurvivorProgressionSettings::Get()->GetExpToNextLevel(PlayerLevel);
}

float USurvivorExperienceComponent::GetLevelProgress() const
{
	const int64 Required = GetExpToNextLevel();
	if (Required <= 0)
	{
		return 1.f;
	}
	// 값이 매우 클 수 있어서 double 로 나눈다
	return static_cast<float>(FMath::Clamp(static_cast<double>(Exp) / static_cast<double>(Required), 0.0, 1.0));
}

bool USurvivorExperienceComponent::IsMaxLevel() const
{
	return PlayerLevel >= USurvivorProgressionSettings::Get()->MaxLevel;
}

int64 USurvivorExperienceComponent::GetTotalExp() const
{
	const int64 Base = USurvivorProgressionSettings::Get()->GetTotalExpToReachLevel(PlayerLevel);
	return (Base > MAX_int64 - Exp) ? MAX_int64 : Base + Exp;
}
