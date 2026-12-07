// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorHealthComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Stats/SurvivorStatComponent.h"
#include "Stats/SurvivorStatSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorHealth, Log, All);

namespace SurvivorHealthPrivate
{
	void LogHealth(const USurvivorHealthComponent& HealthComponent)
	{
		UE_LOG(LogSurvivorHealth, Display, TEXT("체력 %.1f / %.1f%s"), HealthComponent.GetHealth(), HealthComponent.GetMaxHealth(),
			HealthComponent.IsDead() ? TEXT(" (사망)") : TEXT(""));
	}

	void HandleDamageCommand(const TArray<FString>& Args, UWorld* World)
	{
		USurvivorHealthComponent* HealthComponent = USurvivorHealthComponent::FindForLocalPlayer(World);
		if (!HealthComponent)
		{
			UE_LOG(LogSurvivorHealth, Warning, TEXT("Survivor.Damage: 게임 중인 플레이어 캐릭터가 없습니다."));
			return;
		}

		const float RawDamage = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 10.f;
		const float Applied = HealthComponent->ApplyDamage(RawDamage);
		UE_LOG(LogSurvivorHealth, Display, TEXT("피해 %.1f -> 방어력 적용 후 %.1f"), RawDamage, Applied);
		LogHealth(*HealthComponent);
	}

	void HandleHealCommand(const TArray<FString>& Args, UWorld* World)
	{
		USurvivorHealthComponent* HealthComponent = USurvivorHealthComponent::FindForLocalPlayer(World);
		if (!HealthComponent)
		{
			UE_LOG(LogSurvivorHealth, Warning, TEXT("Survivor.Heal: 게임 중인 플레이어 캐릭터가 없습니다."));
			return;
		}

		if (Args.Num() > 0)
		{
			HealthComponent->Heal(FCString::Atof(*Args[0]));
		}
		else
		{
			HealthComponent->ResetToFull();
		}
		LogHealth(*HealthComponent);
	}

	static FAutoConsoleCommandWithWorldAndArgs DamageCommand(
		TEXT("Survivor.Damage"),
		TEXT("플레이어에게 피해 (방어력 적용, 테스트용). 예: Survivor.Damage 30"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleDamageCommand));

	static FAutoConsoleCommandWithWorldAndArgs HealCommand(
		TEXT("Survivor.Heal"),
		TEXT("플레이어 회복 (테스트용). 예: Survivor.Heal 20  /  인자 없이 쓰면 가득 채우고 살림"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleHealCommand));
}

USurvivorHealthComponent::USurvivorHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true; // 초당 체력 재생
}

USurvivorHealthComponent* USurvivorHealthComponent::FindForLocalPlayer(const UObject* WorldContextObject)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(WorldContextObject, 0);
	return Pawn ? Pawn->FindComponentByClass<USurvivorHealthComponent>() : nullptr;
}

void USurvivorHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	Stats = GetOwner() ? GetOwner()->FindComponentByClass<USurvivorStatComponent>() : nullptr;
	if (Stats)
	{
		Stats->OnStatChanged.AddUniqueDynamic(this, &USurvivorHealthComponent::HandleStatChanged);
	}
	else
	{
		UE_LOG(LogSurvivorHealth, Warning, TEXT("%s has no USurvivorStatComponent. Health uses the stat defaults."), *GetNameSafe(GetOwner()));
	}

	ResetToFull();
}

void USurvivorHealthComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Stats)
	{
		Stats->OnStatChanged.RemoveDynamic(this, &USurvivorHealthComponent::HandleStatChanged);
	}
	Super::EndPlay(EndPlayReason);
}

float USurvivorHealthComponent::GetStat(FName StatId) const
{
	if (Stats)
	{
		return Stats->GetStat(StatId);
	}
	const FSurvivorStatDefinition* Definition = USurvivorStatSettings::Get()->FindStat(StatId);
	return Definition ? Definition->Clamp(Definition->DefaultValue) : 0.f;
}

float USurvivorHealthComponent::GetMaxHealth() const
{
	return FMath::Max(GetStat(SurvivorStats::MaxHealth()), 1.f);
}

float USurvivorHealthComponent::GetHealthPercent() const
{
	return FMath::Clamp(Health / GetMaxHealth(), 0.f, 1.f);
}

float USurvivorHealthComponent::CalculateDamageTaken(float RawDamage, float Defense)
{
	if (RawDamage <= 0.f)
	{
		return 0.f;
	}
	return FMath::Max(RawDamage - Defense, USurvivorStatSettings::Get()->MinimumDamage);
}

float USurvivorHealthComponent::ApplyDamage(float RawDamage, AActor* DamageInstigator)
{
	if (bDead || bInvulnerable)
	{
		return 0.f;
	}

	if (RawDamage <= 0.f)
	{
		return 0.f;
	}

	// 회피: 피해를 아예 받지 않는다
	const float DodgeChance = GetStat(SurvivorStats::Dodge());
	if (DodgeChance > 0.f && FMath::FRand() < DodgeChance)
	{
		OnDamageTaken.Broadcast(this, 0.f, true, DamageInstigator);
		return 0.f;
	}

	// 받는 피해 감소(%) -> 방어력(고정값) 순서
	const float Reduction = FMath::Clamp(GetStat(SurvivorStats::DamageReduction()), 0.f, 0.9f);
	const float Damage = CalculateDamageTaken(RawDamage * (1.f - Reduction), GetStat(SurvivorStats::Defense()));
	if (Damage <= 0.f)
	{
		return 0.f;
	}

	const float OldHealth = Health;
	SetHealth(Health - Damage);
	const float Applied = OldHealth - Health;
	OnDamageTaken.Broadcast(this, Applied, false, DamageInstigator);

	if (Health <= 0.f)
	{
		bDead = true;
		UE_LOG(LogSurvivorHealth, Log, TEXT("%s died (killer: %s)."), *GetNameSafe(GetOwner()), *GetNameSafe(DamageInstigator));
		OnDeath.Broadcast(this, DamageInstigator);
	}
	return Applied;
}

float USurvivorHealthComponent::Heal(float Amount)
{
	if (bDead || Amount <= 0.f)
	{
		return 0.f;
	}

	const float OldHealth = Health;
	SetHealth(Health + Amount);
	return Health - OldHealth;
}

void USurvivorHealthComponent::ResetToFull()
{
	bDead = false;
	SetHealth(GetMaxHealth());
}

void USurvivorHealthComponent::SetHealth(float NewHealth)
{
	const float MaxHealth = GetMaxHealth();
	NewHealth = FMath::Clamp(NewHealth, 0.f, MaxHealth);
	if (NewHealth == Health)
	{
		return;
	}

	Health = NewHealth;
	OnHealthChanged.Broadcast(this, Health, MaxHealth);
}

void USurvivorHealthComponent::HandleStatChanged(USurvivorStatComponent* StatComponent, FName StatId, float NewValue, float OldValue)
{
	if (StatId != SurvivorStats::MaxHealth())
	{
		return;
	}

	// 최대 체력이 오르면 오른 만큼 채우고, 내리면 새 최대치로 자른다
	const float Gained = FMath::Max(NewValue - OldValue, 0.f);
	const float NewHealth = bDead ? 0.f : FMath::Min(Health + Gained, FMath::Max(NewValue, 1.f));
	Health = -1.f; // 같은 값이어도 최대치가 바뀌었으니 알림이 가도록
	SetHealth(NewHealth);
}

void USurvivorHealthComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bDead)
	{
		return;
	}

	const float Regen = GetStat(SurvivorStats::HealthRegen());
	if (Regen > 0.f && Health < GetMaxHealth())
	{
		SetHealth(Health + Regen * DeltaTime);
	}
}
