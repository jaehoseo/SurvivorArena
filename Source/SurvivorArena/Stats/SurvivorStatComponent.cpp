// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorStatComponent.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Stats/SurvivorStatSettings.h"
#include "Weapons/SurvivorWeaponSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorStats, Log, All);

namespace SurvivorStatComponentPrivate
{
	void HandleStatsCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (const USurvivorStatComponent* Stats = USurvivorStatComponent::FindForLocalPlayer(World))
		{
			Stats->LogStats();
		}
		else
		{
			UE_LOG(LogSurvivorStats, Warning, TEXT("Survivor.Stats: 게임 중인 플레이어 캐릭터가 없습니다."));
		}
	}

	void HandleSetStatCommand(const TArray<FString>& Args, UWorld* World)
	{
		USurvivorStatComponent* Stats = USurvivorStatComponent::FindForLocalPlayer(World);
		if (!Stats)
		{
			UE_LOG(LogSurvivorStats, Warning, TEXT("Survivor.SetStat: 게임 중인 플레이어 캐릭터가 없습니다."));
			return;
		}
		if (Args.Num() < 2)
		{
			UE_LOG(LogSurvivorStats, Display, TEXT("사용법: Survivor.SetStat <스탯 이름> <기본값>  예: Survivor.SetStat MoveSpeed 700"));
			Stats->LogStats();
			return;
		}

		Stats->SetBaseStat(FName(*Args[0]), FCString::Atof(*Args[1]));
		Stats->LogStats();
	}

	static FAutoConsoleCommandWithWorldAndArgs StatsCommand(
		TEXT("Survivor.Stats"),
		TEXT("플레이어 스탯 출력"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleStatsCommand));

	static FAutoConsoleCommandWithWorldAndArgs SetStatCommand(
		TEXT("Survivor.SetStat"),
		TEXT("플레이어 스탯 기본값 바꾸기 (테스트용). 예: Survivor.SetStat MoveSpeed 700"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleSetStatCommand));
}

USurvivorStatComponent::USurvivorStatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

USurvivorStatComponent* USurvivorStatComponent::FindForLocalPlayer(const UObject* WorldContextObject)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(WorldContextObject, 0);
	return Pawn ? Pawn->FindComponentByClass<USurvivorStatComponent>() : nullptr;
}

void USurvivorStatComponent::InitializeForCharacter(FName InCharacterId)
{
	const USurvivorStatSettings* Settings = USurvivorStatSettings::Get();

	CharacterId = InCharacterId.IsNone() ? Settings->DefaultCharacterId : InCharacterId;
	const FSurvivorCharacterDefinition* Character = Settings->FindCharacter(CharacterId);
	if (!Character)
	{
		UE_LOG(LogSurvivorStats, Warning, TEXT("Character '%s' is not in Project Settings > Game > Survivor Stats. Using the stat defaults."), *CharacterId.ToString());
	}

	// 정의된 모든 스탯에 시작 값을 채운다 (캐릭터 값이 없으면 정의의 기본값)
	BaseStats.Reset();
	for (const FSurvivorStatDefinition& Definition : Settings->StatDefinitions)
	{
		const float* CharacterValue = Character ? Character->Stats.Find(Definition.Id) : nullptr;
		BaseStats.Add(Definition.Id, CharacterValue ? *CharacterValue : Definition.DefaultValue);
	}

	// 정의에는 없지만 캐릭터에만 있는 값도 보관 (정의를 나중에 추가해도 값이 살아 있게)
	if (Character)
	{
		for (const TPair<FName, float>& Pair : Character->Stats)
		{
			if (!BaseStats.Contains(Pair.Key))
			{
				UE_LOG(LogSurvivorStats, Warning, TEXT("Character '%s' has stat '%s' that is not in Stat Definitions."), *CharacterId.ToString(), *Pair.Key.ToString());
				BaseStats.Add(Pair.Key, Pair.Value);
			}
		}
	}

	Modifiers.Reset();
	bInitialized = true;
	RecalculateStats();
}

float USurvivorStatComponent::GetStat(FName StatId) const
{
	const float* Value = FinalStats.Find(StatId);
	if (Value)
	{
		return *Value;
	}

	// 초기화 전에 읽으면 정의의 기본값
	const FSurvivorStatDefinition* Definition = USurvivorStatSettings::Get()->FindStat(StatId);
	return Definition ? Definition->Clamp(Definition->DefaultValue) : 0.f;
}

float USurvivorStatComponent::GetWeaponStat(FName StatId, FName WeaponType) const
{
	if (WeaponType.IsNone() || !bInitialized)
	{
		return GetStat(StatId);
	}

	// 같은 묶음의 계열은 같은 값 (묶음 단위로 캐시)
	const FName Scope = USurvivorWeaponSettings::Get()->GetWeaponStatScope(WeaponType);
	TMap<FName, float>& TypeCache = WeaponStatCache.FindOrAdd(Scope);
	if (const float* Cached = TypeCache.Find(StatId))
	{
		return *Cached;
	}
	const float Value = CalculateStatWith(StatId, Scope, NAME_None, nullptr);
	TypeCache.Add(StatId, Value);
	return Value;
}

TArray<FName> USurvivorStatComponent::GetWeaponTypesWithBonuses() const
{
	const USurvivorWeaponSettings* WeaponSettings = USurvivorWeaponSettings::Get();
	TArray<FName> Types;
	for (const FSurvivorStatModifier& Modifier : Modifiers)
	{
		if (!Modifier.WeaponType.IsNone())
		{
			Types.AddUnique(WeaponSettings->GetWeaponStatScope(Modifier.WeaponType));
		}
	}
	return Types;
}

float USurvivorStatComponent::GetBaseStat(FName StatId) const
{
	const float* Value = BaseStats.Find(StatId);
	if (Value)
	{
		return *Value;
	}
	const FSurvivorStatDefinition* Definition = USurvivorStatSettings::Get()->FindStat(StatId);
	return Definition ? Definition->DefaultValue : 0.f;
}

void USurvivorStatComponent::SetBaseStat(FName StatId, float Value)
{
	if (StatId.IsNone())
	{
		return;
	}
	if (!USurvivorStatSettings::Get()->FindStat(StatId))
	{
		UE_LOG(LogSurvivorStats, Warning, TEXT("Stat '%s' is not in Stat Definitions (Project Settings > Game > Survivor Stats)."), *StatId.ToString());
	}

	EnsureInitialized();
	BaseStats.Add(StatId, Value);
	RecalculateStats();
}

void USurvivorStatComponent::AddModifier(const FSurvivorStatModifier& Modifier)
{
	if (Modifier.StatId.IsNone())
	{
		return;
	}
	EnsureInitialized();
	Modifiers.Add(Modifier);
	RecalculateStats();
}

int32 USurvivorStatComponent::RemoveModifiersFromSource(FName Source)
{
	const int32 NumRemoved = Modifiers.RemoveAll([Source](const FSurvivorStatModifier& Modifier)
	{
		return Modifier.Source == Source;
	});
	if (NumRemoved > 0)
	{
		RecalculateStats();
	}
	return NumRemoved;
}

void USurvivorStatComponent::ReplaceModifiersFromSource(FName Source, const TArray<FSurvivorStatModifier>& NewModifiers)
{
	EnsureInitialized();
	Modifiers.RemoveAll([Source](const FSurvivorStatModifier& Modifier)
	{
		return Modifier.Source == Source;
	});
	for (const FSurvivorStatModifier& NewModifier : NewModifiers)
	{
		if (!NewModifier.StatId.IsNone())
		{
			FSurvivorStatModifier& Added = Modifiers.Add_GetRef(NewModifier);
			Added.Source = Source;
		}
	}
	RecalculateStats();
}

TArray<FName> USurvivorStatComponent::GetStatIds() const
{
	TArray<FName> Ids;
	for (const FSurvivorStatDefinition& Definition : USurvivorStatSettings::Get()->StatDefinitions)
	{
		Ids.Add(Definition.Id);
	}
	for (const TPair<FName, float>& Pair : BaseStats)
	{
		Ids.AddUnique(Pair.Key);
	}
	return Ids;
}

float USurvivorStatComponent::CalculateStat(FName StatId) const
{
	return CalculateStatWith(StatId, NAME_None, NAME_None, nullptr);
}

float USurvivorStatComponent::PreviewStat(FName StatId, FName Source, const TArray<FSurvivorStatModifier>& NewModifiers) const
{
	return CalculateStatWith(StatId, NAME_None, Source, &NewModifiers);
}

float USurvivorStatComponent::PreviewWeaponStat(FName StatId, FName WeaponType, FName Source, const TArray<FSurvivorStatModifier>& NewModifiers) const
{
	return CalculateStatWith(StatId, USurvivorWeaponSettings::Get()->GetWeaponStatScope(WeaponType), Source, &NewModifiers);
}

float USurvivorStatComponent::CalculateStatWith(FName StatId, FName WeaponType, FName ExcludeSource, const TArray<FSurvivorStatModifier>* ExtraModifiers) const
{
	float AddSum = 0.f;
	float PercentSum = 0.f;
	const USurvivorWeaponSettings* WeaponSettings = USurvivorWeaponSettings::Get();
	auto Accumulate = [StatId, WeaponType, WeaponSettings, &AddSum, &PercentSum](const FSurvivorStatModifier& Modifier)
	{
		if (Modifier.StatId != StatId)
		{
			return;
		}
		// 계열 보너스는 그 묶음(WeaponGroups) 계열 무기에만 (보너스에 계열 이름이 들어 있어도 묶음으로 맞춘다)
		if (!Modifier.WeaponType.IsNone() && Modifier.WeaponType != WeaponType && WeaponSettings->GetWeaponStatScope(Modifier.WeaponType) != WeaponType)
		{
			return;
		}
		if (Modifier.Op == ESurvivorStatModifierOp::Percent)
		{
			PercentSum += Modifier.Value;
		}
		else
		{
			AddSum += Modifier.Value;
		}
	};

	for (const FSurvivorStatModifier& Modifier : Modifiers)
	{
		if (ExcludeSource.IsNone() || Modifier.Source != ExcludeSource)
		{
			Accumulate(Modifier);
		}
	}
	if (ExtraModifiers)
	{
		for (const FSurvivorStatModifier& Modifier : *ExtraModifiers)
		{
			Accumulate(Modifier);
		}
	}

	const float Value = (GetBaseStat(StatId) + AddSum) * (1.f + PercentSum);
	const FSurvivorStatDefinition* Definition = USurvivorStatSettings::Get()->FindStat(StatId);
	return Definition ? Definition->Clamp(Value) : Value;
}

void USurvivorStatComponent::EnsureInitialized()
{
	if (!bInitialized)
	{
		InitializeForCharacter(CharacterId); // 초기화 전에 값을 바꾸면 기본 캐릭터로 먼저 초기화
	}
}

void USurvivorStatComponent::RecalculateStats()
{
	// 계열 스탯은 읽을 때 다시 계산 (계열 보너스만 바뀌면 OnStatChanged 는 오지 않는다)
	WeaponStatCache.Reset();

	// 바뀐 스탯을 모아서 계산이 끝난 뒤 알린다 (알림 안에서 다른 스탯을 읽어도 최신값이 나오게)
	TArray<TTuple<FName, float, float>, TInlineAllocator<8>> Changed;
	for (const FName& StatId : GetStatIds())
	{
		const float NewValue = CalculateStat(StatId);
		float* Existing = FinalStats.Find(StatId);
		if (!Existing)
		{
			FinalStats.Add(StatId, NewValue);
			Changed.Emplace(StatId, NewValue, NewValue);
		}
		else if (*Existing != NewValue)
		{
			const float OldValue = *Existing;
			*Existing = NewValue;
			Changed.Emplace(StatId, NewValue, OldValue);
		}
	}

	for (const TTuple<FName, float, float>& Change : Changed)
	{
		OnStatChanged.Broadcast(this, Change.Get<0>(), Change.Get<1>(), Change.Get<2>());
	}
}

void USurvivorStatComponent::LogStats() const
{
	const USurvivorStatSettings* Settings = USurvivorStatSettings::Get();
	UE_LOG(LogSurvivorStats, Display, TEXT("캐릭터 %s 스탯:"), *CharacterId.ToString());
	for (const FName& StatId : GetStatIds())
	{
		const FSurvivorStatDefinition* Definition = Settings->FindStat(StatId);
		UE_LOG(LogSurvivorStats, Display, TEXT("  %-12s %-14s %g (기본 %g)"),
			*StatId.ToString(), Definition ? *Definition->DisplayName.ToString() : TEXT("?"), GetStat(StatId), GetBaseStat(StatId));
	}
	if (Modifiers.Num() > 0)
	{
		UE_LOG(LogSurvivorStats, Display, TEXT("  보너스 %d개"), Modifiers.Num());
	}

	// 계열(묶음)에만 붙은 보너스: 그 묶음 계열 무기가 쓰는 값
	const USurvivorWeaponSettings* WeaponSettings = USurvivorWeaponSettings::Get();
	for (const FName& WeaponType : GetWeaponTypesWithBonuses())
	{
		TArray<FName> TypeStats;
		for (const FSurvivorStatModifier& Modifier : Modifiers)
		{
			if (!Modifier.WeaponType.IsNone() && WeaponSettings->GetWeaponStatScope(Modifier.WeaponType) == WeaponType)
			{
				TypeStats.AddUnique(Modifier.StatId);
			}
		}
		FString Line;
		for (const FName& StatId : TypeStats)
		{
			Line += FString::Printf(TEXT(" %s %g (전체 %g)"), *StatId.ToString(), GetWeaponStat(StatId, WeaponType), GetStat(StatId));
		}
		UE_LOG(LogSurvivorStats, Display, TEXT("  [%s 무기]%s"), *WeaponType.ToString(), *Line);
	}
}
