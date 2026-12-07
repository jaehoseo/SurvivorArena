// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorWeaponComponent.h"

#include "Combat/SurvivorKnockback.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/SurvivorCharacter.h"
#include "Game/SurvivorPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SurvivorMonster.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "Stats/SurvivorHealthComponent.h"
#include "Stats/SurvivorStatSettings.h"
#include "Weapons/SurvivorProjectile.h"
#include "Weapons/SurvivorSkillField.h"
#include "Weapons/SurvivorWeaponSettings.h"

#define LOCTEXT_NAMESPACE "SurvivorWeapons"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorWeapons, Log, All);

namespace SurvivorWeaponPrivate
{
	// --- 숫자 표시 ---
	FText FormatNumber(float Value, int32 MaxFractionDigits)
	{
		FNumberFormattingOptions Options;
		Options.UseGrouping = false;
		Options.MinimumFractionalDigits = 0;
		Options.MaximumFractionalDigits = MaxFractionDigits;
		return FText::AsNumber(Value, &Options);
	}

	FText FormatSigned(float Value, int32 MaxFractionDigits)
	{
		return Value >= 0.f
			? FText::Format(LOCTEXT("PositiveNumber", "+{0}"), FormatNumber(Value, MaxFractionDigits))
			: FormatNumber(Value, MaxFractionDigits);
	}

	/** 0.25 -> +25% */
	FText FormatSignedPercent(float Ratio)
	{
		return FText::Format(LOCTEXT("PercentSuffix", "{0}%"), FormatSigned(Ratio * 100.f, 1));
	}

	/** cm -> m */
	FText FormatMeters(float Centimeters)
	{
		return FormatNumber(Centimeters / 100.f, 1);
	}

	/** 피해/회복량: 10 미만은 소수 첫째 자리까지, 큰 수는 1,234 */
	FText FormatAmount(float Value)
	{
		FNumberFormattingOptions Options;
		Options.UseGrouping = true;
		Options.MinimumFractionalDigits = 0;
		Options.MaximumFractionalDigits = FMath::Abs(Value) < 10.f ? 1 : 0;
		return FText::AsNumber(Value, &Options);
	}

	/** 초: 10초 미만은 소수 둘째 자리까지 (쿨타임 10% 감소가 보이게) */
	FText FormatSeconds(float Seconds)
	{
		return FormatNumber(Seconds, Seconds < 10.f ? 2 : 1);
	}

	/** 표시할 만큼 값이 바뀌었는지 */
	bool HasChanged(float Before, float After)
	{
		return FMath::Abs(After - Before) > FMath::Max(FMath::Abs(Before), FMath::Abs(After)) * 0.001f + KINDA_SMALL_NUMBER;
	}

	/** "피해 100 → 120" */
	FText MakeChangeLine(const FText& Label, const FText& Before, const FText& After)
	{
		return FText::Format(LOCTEXT("ChangeLine", "{0} {1} → {2}"), Label, Before, After);
	}

	/** 공격 대상/투사체 수 이름 */
	FText GetCountLabel(const FSurvivorWeaponDefinition& Definition)
	{
		switch (Definition.Shape)
		{
		case ESurvivorAttackShape::Projectile:	return LOCTEXT("LabelProjectiles", "투사체");
		case ESurvivorAttackShape::Single:		return LOCTEXT("LabelTargets", "공격 대상");
		default:								return LOCTEXT("LabelAreaTargets", "최대 대상");
		}
	}

	/** 보상 카드: 패시브/오라 때문에 달라지는 무기를 이만큼까지 보여준다 */
	const int32 MaxWeaponImpactLines = 2;

	FText GetKindText(ESurvivorWeaponKind Kind)
	{
		switch (Kind)
		{
		case ESurvivorWeaponKind::Buff:	return LOCTEXT("KindBuff", "버프");
		case ESurvivorWeaponKind::Aura:	return LOCTEXT("KindAura", "오라");
		case ESurvivorWeaponKind::Heal:	return LOCTEXT("KindHeal", "회복");
		default:						return LOCTEXT("KindAttack", "공격");
		}
	}

	/** NEW / NEW  Lv 3 (+3) (처음부터 여러 레벨) / Lv 2 → 3 / 여러 레벨이면 Lv 2 → 4  (+2) */
	FText MakeLevelText(int32 CurrentLevel, int32 NewLevel, int32 MaxLevel)
	{
		if (CurrentLevel <= 0)
		{
			return NewLevel <= 1
				? LOCTEXT("NewItem", "NEW")
				: FText::Format(LOCTEXT("NewItemMulti", "NEW  Lv {0}  (+{1})"), FText::AsNumber(NewLevel), FText::AsNumber(NewLevel));
		}
		const FText Target = NewLevel >= MaxLevel ? LOCTEXT("MaxLevelLabel", "MAX") : FText::AsNumber(NewLevel);
		const FText Base = FText::Format(LOCTEXT("LevelUp", "Lv {0} → {1}"), FText::AsNumber(CurrentLevel), Target);
		return NewLevel - CurrentLevel > 1
			? FText::Format(LOCTEXT("LevelUpMulti", "{0}  (+{1})"), Base, FText::AsNumber(NewLevel - CurrentLevel))
			: Base;
	}

	/** 일시정지 상세: "Lv 3 / 8" / "Lv 8 (MAX)" */
	FText MakeOwnedLevelText(int32 Level, int32 MaxLevel)
	{
		return Level >= MaxLevel
			? FText::Format(LOCTEXT("OwnedLevelMax", "Lv {0} (MAX)"), FText::AsNumber(Level))
			: FText::Format(LOCTEXT("OwnedLevel", "Lv {0} / {1}"), FText::AsNumber(Level), FText::AsNumber(MaxLevel));
	}

	FText JoinTexts(const TArray<FText>& Texts)
	{
		return FText::Join(LOCTEXT("JoinSeparator", ", "), Texts);
	}

	/** "무기 · 한손검 · 공격" / 버프·오라·회복 스킬은 "패시브 · 한손검 · 버프" */
	FText MakeWeaponCategoryText(const FSurvivorWeaponDefinition& Definition)
	{
		const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
		return Definition.IsPassiveSkill()
			? FText::Format(LOCTEXT("PassiveSkillCategory", "패시브 · {0} · {1}"), Settings->GetWeaponTypeName(Definition.WeaponType), GetKindText(Definition.Kind))
			: FText::Format(LOCTEXT("WeaponCategory", "무기 · {0} · {1}"), Settings->GetWeaponTypeName(Definition.WeaponType), GetKindText(Definition.Kind));
	}

	/** "공격력의 270% × 레벨 보너스 120%" (+ 등급 배율이 있으면 " × 등급 33%") */
	FText MakeDamageScaleText(float Permil, const FSurvivorWeaponRuntimeStats& RuntimeStats)
	{
		const float GradePower = RuntimeStats.GradePower;
		const float LevelPower = GradePower > KINDA_SMALL_NUMBER ? RuntimeStats.Power / GradePower : RuntimeStats.Power;
		const FText BaseText = FText::Format(LOCTEXT("DetailDamageScale", "공격력의 {0}% × 레벨 보너스 {1}%"),
			FormatNumber(Permil / 10.f, 0), FormatNumber(LevelPower * 100.f, 0));
		return FMath::IsNearlyEqual(GradePower, 1.f)
			? BaseText
			: FText::Format(LOCTEXT("DetailDamageScaleGrade", "{0} × 등급 {1}%"), BaseText, FormatNumber(GradePower * 100.f, 0));
	}

	// --- 장판 표시 ---
	FText MetersValue(float Centimeters)
	{
		return FText::Format(LOCTEXT("MetersValue", "{0}m"), FormatMeters(Centimeters));
	}

	/** 장판 모양과 크기: "원 반경 5m" / "사각형 2m × 6m" / "고리 3~6m" */
	FText MakeFieldShapeText(const FSurvivorSkillFieldData& Field, float RangeScale)
	{
		const float First = Field.GetRange(0) * RangeScale;
		if (Field.Shape == TEXT("Box"))
		{
			const float Second = (Field.Range.Num() > 1 ? Field.GetRange(1) : Field.GetRange(0)) * RangeScale;
			return FText::Format(LOCTEXT("FieldShapeBox", "사각형 {0} × {1}"), MetersValue(First * 2.f), MetersValue(Second * 2.f));
		}
		if (Field.Shape == TEXT("Ring"))
		{
			const FText RingText = FText::Format(LOCTEXT("FieldShapeRing", "고리 {0}~{1}"),
				FormatMeters(Field.GetRange(1) * RangeScale), MetersValue(Field.GetRange(2) * RangeScale));
			return First > 0.f
				? FText::Format(LOCTEXT("FieldShapeRingInner", "가운데 반경 {0} + {1}"), MetersValue(First), RingText)
				: RingText;
		}
		return FText::Format(LOCTEXT("FieldShapeSphere", "원 반경 {0}"), MetersValue(First));
	}

	/** 장판 안 적의 이동 속도 감소 (0.5 -> 50) */
	float GetFieldSlowPercent(const FSurvivorSkillFieldData& Field)
	{
		return FMath::Clamp(1.f - Field.MoveSpeedScale, 0.f, 1.f) * 100.f;
	}

	/** 카드: "장판 피해 120 / 1초 · 8초 동안" (+ 감속) */
	void AddFieldCardLines(const FSurvivorWeaponDefinition& Definition, const FSurvivorWeaponNumbers& Numbers, TArray<FText>& OutLines)
	{
		if (Definition.Fields.Num() == 0)
		{
			return;
		}

		const FSurvivorSkillFieldData& Field = Definition.Fields[0];
		const FText Where = Field.AtTarget ? LOCTEXT("FieldAtTarget", "적 위치") : LOCTEXT("FieldAtSelf", "내 위치");
		OutLines.Add(FText::Format(LOCTEXT("FieldPlaceLine", "{0}에 장판 ({1}, {2}초)"), Where, MakeFieldShapeText(Field, Numbers.FieldRangeScale),
			FormatSeconds(Numbers.FieldDuration)));
		if (Numbers.FieldTickDamage > 0.f)
		{
			OutLines.Add(FText::Format(LOCTEXT("FieldDamageLine", "장판 피해 {0} / {1}초"), FormatAmount(Numbers.FieldTickDamage),
				FormatSeconds(Numbers.FieldTickInterval)));
		}
		if (GetFieldSlowPercent(Field) > 0.f)
		{
			OutLines.Add(FText::Format(LOCTEXT("FieldSlowLine", "장판 안 적 이동 속도 -{0}%"), FormatNumber(GetFieldSlowPercent(Field), 0)));
		}
	}

	/** 강화/스탯 미리 보기에 쓰는 대표 피해 (장판만 까는 무기는 장판 틱 피해) */
	float GetHeadlineDamage(const FSurvivorWeaponNumbers& Numbers)
	{
		return Numbers.Damage > 0.f ? Numbers.Damage : Numbers.FieldTickDamage;
	}

	// --- 시전 FX 나이아가라 유저 파라미터 이름 ---
	const FName SpriteRotationParam(TEXT("User_SpriteRotation"));
	const FName SpriteSizeParam(TEXT("User_SpriteSize"));

	// --- 콘솔 ---
	USurvivorWeaponComponent* FindOrLog(UWorld* World)
	{
		USurvivorWeaponComponent* Component = USurvivorWeaponComponent::FindForLocalPlayer(World);
		if (!Component)
		{
			UE_LOG(LogSurvivorWeapons, Warning, TEXT("게임 중인 플레이어 캐릭터가 없습니다."));
		}
		return Component;
	}

	FName NormalizeId(const FString& Text, const TCHAR* Prefix)
	{
		return FName(*(Text.StartsWith(Prefix) ? Text : FString(Prefix) + Text));
	}

	void HandleListCommand(const TArray<FString>& Args, UWorld* World)
	{
		const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
		if (Args.Num() > 0)
		{
			// Survivor.Weapons all / Survivor.Weapons Bow : 데이터 목록
			const bool bAll = Args[0].Equals(TEXT("all"), ESearchCase::IgnoreCase);
			for (const FSurvivorWeaponDefinition& Weapon : Database.GetWeapons())
			{
				if (bAll || Weapon.WeaponType.ToString().Equals(Args[0], ESearchCase::IgnoreCase))
				{
					UE_LOG(LogSurvivorWeapons, Display, TEXT("  무기   %-8s %-14s %-6s %s"), *Weapon.Id.ToString(), *Weapon.WeaponType.ToString(),
						*GetKindText(Weapon.Kind).ToString(), *Weapon.Name.ToString());
				}
			}
			for (const FSurvivorPassiveDefinition& Passive : Database.GetPassives())
			{
				if (bAll || Passive.WeaponType.ToString().Equals(Args[0], ESearchCase::IgnoreCase))
				{
					UE_LOG(LogSurvivorWeapons, Display, TEXT("  패시브 %-8s %-14s %s"), *Passive.Id.ToString(), *Passive.WeaponType.ToString(), *Passive.Name.ToString());
				}
			}
			return;
		}

		if (USurvivorWeaponComponent* Component = FindOrLog(World))
		{
			Component->LogInventory();
		}
	}

	void HandleAddWeaponCommand(const TArray<FString>& Args, UWorld* World)
	{
		USurvivorWeaponComponent* Component = FindOrLog(World);
		if (!Component || Args.Num() == 0)
		{
			UE_LOG(LogSurvivorWeapons, Display, TEXT("사용법: Survivor.Weapon.Add <무기 Id>  (예: A_OneHandSword_1, 목록은 Survivor.Weapons all)"));
			return;
		}
		const FName Id = NormalizeId(Args[0], TEXT("W"));
		const bool bAdded = Component->AddWeapon(Id);
		UE_LOG(LogSurvivorWeapons, Display, TEXT("무기 %s: %s"), *Id.ToString(), bAdded ? TEXT("추가/레벨업") : TEXT("실패 (없는 Id, 슬롯 가득, 또는 최대 레벨)"));
	}

	void HandleAddPassiveCommand(const TArray<FString>& Args, UWorld* World)
	{
		USurvivorWeaponComponent* Component = FindOrLog(World);
		if (!Component || Args.Num() == 0)
		{
			UE_LOG(LogSurvivorWeapons, Display, TEXT("사용법: Survivor.Passive.Add <패시브 Id>  (예: P_Bow_1)"));
			return;
		}
		const FName Id = NormalizeId(Args[0], TEXT("P"));
		const bool bAdded = Component->AddPassive(Id);
		UE_LOG(LogSurvivorWeapons, Display, TEXT("패시브 %s: %s"), *Id.ToString(), bAdded ? TEXT("추가/레벨업") : TEXT("실패 (없는 Id, 슬롯 가득, 또는 최대 레벨)"));
	}

	void HandleReloadCommand(const TArray<FString>& Args, UWorld* World)
	{
		FSurvivorSkillDatabase::Reload();
		const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
		UE_LOG(LogSurvivorWeapons, Display, TEXT("무기 %d / 패시브 %d (%s)"), Database.GetWeapons().Num(), Database.GetPassives().Num(), *Database.GetSourcePath());
	}

	static FAutoConsoleCommandWithWorldAndArgs ListCommand(
		TEXT("Survivor.Weapons"),
		TEXT("가진 무기/패시브 출력. Survivor.Weapons all = 전체 데이터, Survivor.Weapons Bow = 계열별"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleListCommand));

	static FAutoConsoleCommandWithWorldAndArgs AddWeaponCommand(
		TEXT("Survivor.Weapon.Add"),
		TEXT("무기 추가/레벨업 (테스트용). 예: Survivor.Weapon.Add A_OneHandSword_1"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleAddWeaponCommand));

	static FAutoConsoleCommandWithWorldAndArgs AddPassiveCommand(
		TEXT("Survivor.Passive.Add"),
		TEXT("패시브 추가/레벨업 (테스트용). 예: Survivor.Passive.Add P_Bow_1"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleAddPassiveCommand));

	static FAutoConsoleCommandWithWorldAndArgs ReloadCommand(
		TEXT("Survivor.Weapons.Reload"),
		TEXT("무기 데이터(SurvivorSkills.json) 다시 읽기"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HandleReloadCommand));
}

USurvivorWeaponComponent::USurvivorWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

USurvivorWeaponComponent* USurvivorWeaponComponent::FindForLocalPlayer(const UObject* WorldContextObject)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(WorldContextObject, 0);
	return Pawn ? Pawn->FindComponentByClass<USurvivorWeaponComponent>() : nullptr;
}

void USurvivorWeaponComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* OwnerActor = GetOwner();
	Stats = OwnerActor ? OwnerActor->FindComponentByClass<USurvivorStatComponent>() : nullptr;
	Health = OwnerActor ? OwnerActor->FindComponentByClass<USurvivorHealthComponent>() : nullptr;

	// 데이터는 처음 쓸 때 읽으므로 게임 시작 때 미리 읽어 둔다
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	if (!Database.IsLoaded())
	{
		UE_LOG(LogSurvivorWeapons, Error, TEXT("Weapon data is not loaded (%s). No weapon rewards will be offered."), *Database.GetSourcePath());
	}

	// 다시 뽑기 / 제외 (한 판 동안)
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	RerollsLeft = FMath::Max(Settings->RerollCount, 0);
	BanishesLeft = FMath::Max(Settings->BanishCount, 0);
	BanishedIds.Reset();

	// 보상 카드 아이콘은 로딩 화면 동안 미리 (카드를 그릴 때 동기 로딩이 없게)
	PreloadRewardIcons();

	AddStartingWeapons();
}

void USurvivorWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	PendingCasts.Reset();
	TimedEffects.Reset();

	auto ReleaseOrCancel = [](TSharedPtr<FStreamableHandle>& Handle)
	{
		if (Handle.IsValid())
		{
			if (Handle->IsLoadingInProgress())
			{
				Handle->CancelHandle(); // 완료 콜백도 오지 않게
			}
			else
			{
				Handle->ReleaseHandle();
			}
			Handle.Reset();
		}
	};
	for (TPair<FName, TSharedPtr<FStreamableHandle>>& Pair : WeaponAssetHandles)
	{
		ReleaseOrCancel(Pair.Value);
	}
	WeaponAssetHandles.Reset();
	PreloadedChoiceIds.Reset();
	ReleaseOrCancel(IconHandle);

	Super::EndPlay(EndPlayReason);
}

void USurvivorWeaponComponent::AddStartingWeapons()
{
	const USurvivorStatSettings* StatSettings = USurvivorStatSettings::Get();
	FName CharacterId = Stats ? Stats->GetCharacterId() : NAME_None;
	if (CharacterId.IsNone())
	{
		CharacterId = StatSettings->DefaultCharacterId;
	}

	if (const FSurvivorCharacterDefinition* Character = StatSettings->FindCharacter(CharacterId))
	{
		for (const FName& WeaponId : Character->StartingWeapons)
		{
			if (!AddWeapon(WeaponId))
			{
				UE_LOG(LogSurvivorWeapons, Warning, TEXT("Starting weapon '%s' of %s could not be added."), *WeaponId.ToString(), *CharacterId.ToString());
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// 보유
// ---------------------------------------------------------------------------------------------------------------------

FSurvivorOwnedWeapon* USurvivorWeaponComponent::FindOwnedWeapon(FName WeaponId)
{
	return Weapons.FindByPredicate([WeaponId](const FSurvivorOwnedWeapon& Weapon) { return Weapon.Id == WeaponId; });
}

FSurvivorOwnedPassive* USurvivorWeaponComponent::FindOwnedPassive(FName PassiveId)
{
	return Passives.FindByPredicate([PassiveId](const FSurvivorOwnedPassive& Passive) { return Passive.Id == PassiveId; });
}

bool USurvivorWeaponComponent::HasAttackWeapon() const
{
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	for (const FSurvivorOwnedWeapon& Weapon : Weapons)
	{
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Weapon.Id);
		if (Definition && Definition->Kind == ESurvivorWeaponKind::Attack)
		{
			return true;
		}
	}
	return false;
}

int32 USurvivorWeaponComponent::GetWeaponLevel(FName WeaponId) const
{
	const FSurvivorOwnedWeapon* Weapon = Weapons.FindByPredicate([WeaponId](const FSurvivorOwnedWeapon& Owned) { return Owned.Id == WeaponId; });
	return Weapon ? Weapon->Level : 0;
}

int32 USurvivorWeaponComponent::GetPassiveLevel(FName PassiveId) const
{
	const FSurvivorOwnedPassive* Passive = Passives.FindByPredicate([PassiveId](const FSurvivorOwnedPassive& Owned) { return Owned.Id == PassiveId; });
	return Passive ? Passive->Level : 0;
}

int32 USurvivorWeaponComponent::GetMaxLevel(const FSurvivorWeaponDefinition& Definition)
{
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	return Definition.IsPassiveSkill() ? Settings->PassiveMaxLevel : Settings->WeaponMaxLevel;
}

int32 USurvivorWeaponComponent::GetUsedWeaponSlots() const
{
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	int32 Count = 0;
	for (const FSurvivorOwnedWeapon& Weapon : Weapons)
	{
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Weapon.Id);
		if (!Definition || !Definition->IsPassiveSkill())
		{
			++Count;
		}
	}
	return Count;
}

int32 USurvivorWeaponComponent::GetUsedPassiveSlots() const
{
	return Passives.Num() + (Weapons.Num() - GetUsedWeaponSlots());
}

TArray<FSurvivorSlotItem> USurvivorWeaponComponent::GetSlotItems(ESurvivorRewardType Row) const
{
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	TArray<FSurvivorSlotItem> Items;
	for (const FSurvivorOwnedWeapon& Weapon : Weapons)
	{
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Weapon.Id);
		if (!Definition || (Row == ESurvivorRewardType::Passive) != Definition->IsPassiveSkill())
		{
			continue;
		}
		FSurvivorSlotItem& Item = Items.AddDefaulted_GetRef();
		Item.DataType = ESurvivorRewardType::Weapon;
		Item.Id = Weapon.Id;
		Item.Level = Weapon.Level;
		Item.bMaxLevel = Weapon.Level >= GetMaxLevel(*Definition);
		Item.Name = Definition->Name;
		Item.Icon = Definition->Icon;
		Item.WeaponType = Definition->WeaponType;
		Item.AcquireOrder = Weapon.AcquireOrder;
	}

	if (Row == ESurvivorRewardType::Passive)
	{
		for (const FSurvivorOwnedPassive& Passive : Passives)
		{
			const FSurvivorPassiveDefinition* Definition = Database.FindPassive(Passive.Id);
			if (!Definition)
			{
				continue;
			}
			FSurvivorSlotItem& Item = Items.AddDefaulted_GetRef();
			Item.DataType = ESurvivorRewardType::Passive;
			Item.Id = Passive.Id;
			Item.Level = Passive.Level;
			Item.bMaxLevel = Passive.Level >= Settings->PassiveMaxLevel;
			Item.Name = Definition->Name;
			Item.Icon = Definition->Icon;
			Item.WeaponType = Definition->WeaponType;
			Item.AcquireOrder = Passive.AcquireOrder;
		}
	}

	Items.StableSort([](const FSurvivorSlotItem& A, const FSurvivorSlotItem& B)
	{
		return A.AcquireOrder < B.AcquireOrder;
	});
	return Items;
}

FSurvivorDamageHistory::FSurvivorDamageHistory()
{
	for (int32 Index = 0; Index < NumSeconds; ++Index)
	{
		BucketDamage[Index] = 0.f;
		BucketSeconds[Index] = INDEX_NONE;
	}
}

void FSurvivorDamageHistory::Add(int32 Second, float Amount)
{
	TotalDamage += Amount;
	if (Second < 0)
	{
		return;
	}

	// 이 칸이 예전 초의 것이면 비우고 새로 쓴다
	const int32 Index = Second % NumSeconds;
	if (BucketSeconds[Index] != Second)
	{
		BucketSeconds[Index] = Second;
		BucketDamage[Index] = 0.f;
	}
	BucketDamage[Index] += Amount;
}

float FSurvivorDamageHistory::Sum(int32 EndSecond, int32 WindowSeconds) const
{
	const int32 FirstSecond = EndSecond - FMath::Clamp(WindowSeconds, 1, static_cast<int32>(NumSeconds)) + 1;
	float Total = 0.f;
	for (int32 Index = 0; Index < NumSeconds; ++Index)
	{
		if (BucketSeconds[Index] >= FirstSecond && BucketSeconds[Index] <= EndSecond)
		{
			Total += BucketDamage[Index];
		}
	}
	return Total;
}

TArray<FSurvivorDamageMeterEntry> USurvivorWeaponComponent::GetRecentDamage(float WindowSeconds) const
{
	TArray<FSurvivorDamageMeterEntry> Entries;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return Entries;
	}

	const int32 Window = FMath::Clamp(FMath::RoundToInt(WindowSeconds), 1, static_cast<int32>(FSurvivorDamageHistory::NumSeconds));
	const float Now = World->GetTimeSeconds();
	const int32 NowSecond = FMath::Max(FMath::FloorToInt(Now), 0);
	// 칸이 실제로 덮는 시간: 진행 중인 지금 초 + 그 앞의 (Window - 1) 초
	const float CoveredSeconds = Now - static_cast<float>(NowSecond - Window + 1);

	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	for (const FSurvivorOwnedWeapon& Weapon : Weapons)
	{
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Weapon.Id);
		if (!Definition || Definition->IsPassiveSkill())
		{
			continue; // 버프/오라/회복 스킬은 피해를 주지 않는다
		}

		FSurvivorDamageMeterEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Id = Weapon.Id;
		Entry.Name = Definition->Name;
		Entry.Icon = Definition->Icon;
		Entry.WeaponType = Definition->WeaponType;
		Entry.Level = Weapon.Level;
		Entry.bMaxLevel = Weapon.Level >= GetMaxLevel(*Definition);

		const FSurvivorDamageHistory* History = DamageHistories.Find(Weapon.Id);
		Entry.Damage = History ? History->Sum(NowSecond, Window) : 0.f;

		// 얻은 지 얼마 안 된 무기는 가진 시간으로 나눈다 (방금 얻은 무기가 약해 보이지 않게)
		const float MeasuredSeconds = FMath::Min(CoveredSeconds, Now - Weapon.AcquireTime);
		Entry.DamagePerSecond = Entry.Damage / FMath::Max(MeasuredSeconds, 1.f);
	}

	// 피해 큰 순. 같으면 얻은 순서 (Weapons 는 얻은 순서대로 쌓인다)
	Entries.StableSort([](const FSurvivorDamageMeterEntry& A, const FSurvivorDamageMeterEntry& B)
	{
		return A.Damage > B.Damage;
	});
	return Entries;
}

TArray<FSurvivorDamageMeterEntry> USurvivorWeaponComponent::GetTotalDamageByWeapon(float EndTime) const
{
	TArray<FSurvivorDamageMeterEntry> Entries;
	const UWorld* World = GetWorld();
	const float End = EndTime >= 0.f ? EndTime : (World ? World->GetTimeSeconds() : 0.f);

	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	for (const FSurvivorOwnedWeapon& Weapon : Weapons)
	{
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Weapon.Id);
		if (!Definition)
		{
			continue;
		}

		const FSurvivorDamageHistory* History = DamageHistories.Find(Weapon.Id);
		const float Damage = History ? History->GetTotal() : 0.f;
		if (Definition->IsPassiveSkill() && Damage <= 0.f)
		{
			continue; // 피해를 주지 않은 버프/오라/회복 스킬
		}

		FSurvivorDamageMeterEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Id = Weapon.Id;
		Entry.Name = Definition->Name;
		Entry.Icon = Definition->Icon;
		Entry.WeaponType = Definition->WeaponType;
		Entry.Level = Weapon.Level;
		Entry.bMaxLevel = Weapon.Level >= GetMaxLevel(*Definition);
		Entry.Damage = Damage;
		Entry.DamagePerSecond = Damage / FMath::Max(End - Weapon.AcquireTime, 1.f);
	}

	// 피해 큰 순. 같으면 얻은 순서
	Entries.StableSort([](const FSurvivorDamageMeterEntry& A, const FSurvivorDamageMeterEntry& B)
	{
		return A.Damage > B.Damage;
	});
	return Entries;
}

FName USurvivorWeaponComponent::GetModifierSource(FName ItemId) const
{
	// 무기/패시브 Id 는 W.../P... 로 겹치지 않는다
	return ItemId;
}

bool USurvivorWeaponComponent::AddWeapon(FName WeaponId)
{
	const FSurvivorWeaponDefinition* Definition = FSurvivorSkillDatabase::Get().FindWeapon(WeaponId);
	if (!Definition)
	{
		UE_LOG(LogSurvivorWeapons, Warning, TEXT("Unknown weapon '%s'."), *WeaponId.ToString());
		return false;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	if (FSurvivorOwnedWeapon* Owned = FindOwnedWeapon(WeaponId))
	{
		if (Owned->Level >= GetMaxLevel(*Definition))
		{
			return false;
		}
		++Owned->Level;
		if (Definition->Kind == ESurvivorWeaponKind::Aura)
		{
			RefreshAuraModifiers(*Owned);
		}
	}
	else
	{
		// 버프/오라/회복 스킬은 패시브 칸을 쓴다
		const bool bSlotsFull = Definition->IsPassiveSkill()
			? GetUsedPassiveSlots() >= Settings->MaxPassiveSlots
			: GetUsedWeaponSlots() >= Settings->MaxWeaponSlots;
		if (bSlotsFull)
		{
			return false;
		}

		FSurvivorOwnedWeapon& NewWeapon = Weapons.AddDefaulted_GetRef();
		NewWeapon.Id = WeaponId;
		NewWeapon.Level = 1;
		NewWeapon.AcquireOrder = NextAcquireOrder++;
		const UWorld* World = GetWorld();
		NewWeapon.AcquireTime = World ? World->GetTimeSeconds() : 0.f;
		// 첫 발동은 조금 뒤에, 무기마다 어긋나게 (보상을 고르고 화면이 돌아온 다음 보이도록)
		NewWeapon.CooldownRemaining = 0.3f + 0.15f * static_cast<float>(AcquireCounter++ % 5);

		// FX/사운드는 비동기로 (보상 후보일 때 이미 불러 두었으면 그것). 다 불러올 때까지 이 무기는 쏘지 않는다
		RequestWeaponAssets(*Definition, true);
		if (Definition->Kind == ESurvivorWeaponKind::Aura)
		{
			RefreshAuraModifiers(NewWeapon);
		}
	}

	BroadcastChanged();
	return true;
}

bool USurvivorWeaponComponent::AddPassive(FName PassiveId)
{
	const FSurvivorPassiveDefinition* Definition = FSurvivorSkillDatabase::Get().FindPassive(PassiveId);
	if (!Definition)
	{
		UE_LOG(LogSurvivorWeapons, Warning, TEXT("Unknown passive '%s'."), *PassiveId.ToString());
		return false;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	FSurvivorOwnedPassive* Owned = FindOwnedPassive(PassiveId);
	if (Owned)
	{
		if (Owned->Level >= Settings->PassiveMaxLevel)
		{
			return false;
		}
		++Owned->Level;
	}
	else
	{
		if (GetUsedPassiveSlots() >= Settings->MaxPassiveSlots)
		{
			return false;
		}
		Owned = &Passives.AddDefaulted_GetRef();
		Owned->Id = PassiveId;
		Owned->Level = 1;
		Owned->AcquireOrder = NextAcquireOrder++;
	}

	RefreshPassiveModifiers(*Owned);
	BroadcastChanged();
	return true;
}

void USurvivorWeaponComponent::BroadcastChanged()
{
	OnInventoryChanged.Broadcast(this);
}

// ---------------------------------------------------------------------------------------------------------------------
// 에셋 비동기 로딩 (FX/사운드/아이콘)
// 에디터(PIE)는 이벤트 기반 로더가 아니라서 동기 로딩(TryLoad/LoadSynchronous) 하나가 진행 중인 비동기 로딩을 전부 끝까지 기다린다
// (BeginLoad → FlushAsyncLoading). 그래서 보상 카드 아이콘은 로딩 화면에서 미리 불러 두고, FX 는 동기로 부르지 않는다.
// ---------------------------------------------------------------------------------------------------------------------

TSharedPtr<FStreamableHandle> USurvivorWeaponComponent::RequestWeaponAssets(const FSurvivorWeaponDefinition& Definition, bool bHighPriority)
{
	if (const TSharedPtr<FStreamableHandle>* Existing = WeaponAssetHandles.Find(Definition.Id))
	{
		return *Existing;
	}

	TArray<FSoftObjectPath> Paths;
	Definition.GetEffectAssetPaths(Paths);
	TSharedPtr<FStreamableHandle> Handle;
	if (Paths.Num() > 0)
	{
		Handle = AssetStreamable.RequestAsyncLoad(MoveTemp(Paths),
			FStreamableDelegate::CreateUObject(this, &USurvivorWeaponComponent::HandleWeaponAssetsLoaded, Definition.Id),
			bHighPriority ? TAsyncLoadPriority(FStreamableManager::AsyncLoadHighPriority) : TAsyncLoadPriority(FStreamableManager::DefaultAsyncLoadPriority),
			false, false, Definition.Id.ToString());
	}
	WeaponAssetHandles.Add(Definition.Id, Handle);
	return Handle;
}

void USurvivorWeaponComponent::ReleaseWeaponAssets(FName WeaponId)
{
	TSharedPtr<FStreamableHandle> Handle;
	if (WeaponAssetHandles.RemoveAndCopyValue(WeaponId, Handle) && Handle.IsValid())
	{
		Handle->ReleaseHandle(); // 아직 불러오는 중이면 다 불러온 뒤 놓는다
	}
}

bool USurvivorWeaponComponent::AreWeaponAssetsLoaded(FName WeaponId) const
{
	const TSharedPtr<FStreamableHandle>* Handle = WeaponAssetHandles.Find(WeaponId);
	return !Handle || !Handle->IsValid() || !(*Handle)->IsLoadingInProgress();
}

void USurvivorWeaponComponent::HandleWeaponAssetsLoaded(FName WeaponId)
{
	const FSurvivorWeaponDefinition* Definition = FSurvivorSkillDatabase::Get().FindWeapon(WeaponId);
	if (!Definition)
	{
		return;
	}
	TArray<FSoftObjectPath> Paths;
	Definition->GetEffectAssetPaths(Paths);
	for (const FSoftObjectPath& Path : Paths)
	{
		if (!Path.ResolveObject())
		{
			UE_LOG(LogSurvivorWeapons, Warning, TEXT("[%s] Effect asset '%s' is not in this project."), *WeaponId.ToString(), *Path.ToString());
		}
	}
}

void USurvivorWeaponComponent::PreloadRewardAssets(const TArray<FSurvivorRewardChoice>& Choices)
{
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	TSet<FName> NewIds;
	for (const FSurvivorRewardChoice& Choice : Choices)
	{
		// 가진 무기는 얻을 때 이미 불렀다
		if (Choice.Type != ESurvivorRewardType::Weapon || GetWeaponLevel(Choice.Id) > 0)
		{
			continue;
		}
		if (const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Choice.Id))
		{
			RequestWeaponAssets(*Definition, false);
			NewIds.Add(Choice.Id);
		}
	}

	// 이전 후보 중 이번 후보에도 없고 고르지도 않은 것은 놓는다
	for (const FName& OldId : PreloadedChoiceIds)
	{
		if (!NewIds.Contains(OldId) && GetWeaponLevel(OldId) <= 0)
		{
			ReleaseWeaponAssets(OldId);
		}
	}
	PreloadedChoiceIds = MoveTemp(NewIds);
}

void USurvivorWeaponComponent::PreloadRewardIcons()
{
	if (IconHandle.IsValid())
	{
		return;
	}

	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	TSet<FSoftObjectPath> Unique;
	TArray<FSoftObjectPath> Paths;
	auto AddIcon = [&Unique, &Paths](const FSoftObjectPath& Icon)
	{
		if (Icon.IsValid() && !Unique.Contains(Icon))
		{
			Unique.Add(Icon);
			Paths.Add(Icon);
		}
	};
	for (const FSurvivorWeaponDefinition& Weapon : Database.GetWeapons())
	{
		AddIcon(Weapon.Icon);
	}
	for (const FSurvivorPassiveDefinition& Passive : Database.GetPassives())
	{
		AddIcon(Passive.Icon);
	}
	if (Paths.Num() > 0)
	{
		IconHandle = AssetStreamable.RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate(), FStreamableManager::DefaultAsyncLoadPriority,
			false, false, TEXT("SurvivorRewardIcons"));
	}
}

bool USurvivorWeaponComponent::IsLoadingAssets() const
{
	if (IconHandle.IsValid() && IconHandle->IsLoadingInProgress())
	{
		return true;
	}
	for (const TPair<FName, TSharedPtr<FStreamableHandle>>& Pair : WeaponAssetHandles)
	{
		if (Pair.Value.IsValid() && Pair.Value->IsLoadingInProgress())
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// 레벨업 보상
// ---------------------------------------------------------------------------------------------------------------------

TArray<FSurvivorRewardChoice> USurvivorWeaponComponent::GenerateRewardChoices(int32 Count, bool bStartingWeapon, const TSet<FName>* ExcludeIds) const
{
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	// 새로 얻기 후보에서 뺄 것: 이번 판에서 제외한 것 + ExcludeIds
	auto IsNewItemAllowed = [this, ExcludeIds, Settings](FName Id)
	{
		return !BanishedIds.Contains(Id) && !(ExcludeIds && ExcludeIds->Contains(Id)) && !Settings->ExcludedRewardIds.Contains(Id);
	};
	// 보이는 연출이 피격 FX 뿐인 공격 무기 / 목록(OfferedAttackIds, OfferedBuffIds)에 없는 공격 무기·버프는 후보에서 뺀다
	auto IsHiddenAttack = [Settings](const FSurvivorWeaponDefinition& Weapon)
	{
		if (Weapon.Kind == ESurvivorWeaponKind::Buff && Settings->OfferedBuffIds.Num() > 0 && !Settings->OfferedBuffIds.Contains(Weapon.Id))
		{
			return true;
		}
		if (Weapon.Kind == ESurvivorWeaponKind::Attack && Settings->OfferedAttackIds.Num() > 0 && !Settings->OfferedAttackIds.Contains(Weapon.Id))
		{
			return true;
		}
		return Settings->bExcludeAttacksWithOnlyHitFx && Weapon.HasOnlyHitFx();
	};

	TArray<FSurvivorRewardChoice> Upgrades;
	TArray<FSurvivorRewardChoice> NewItems;

	auto MakeChoice = [](ESurvivorRewardType Type, FName Id, int32 NewLevel)
	{
		FSurvivorRewardChoice Choice;
		Choice.Type = Type;
		Choice.Id = Id;
		Choice.NewLevel = NewLevel;
		return Choice;
	};

	if (bStartingWeapon)
	{
		for (const FSurvivorWeaponDefinition& Weapon : Database.GetWeapons())
		{
			if (Weapon.Kind == ESurvivorWeaponKind::Attack && !IsHiddenAttack(Weapon) && GetWeaponLevel(Weapon.Id) == 0 && IsNewItemAllowed(Weapon.Id))
			{
				NewItems.Add(MakeChoice(ESurvivorRewardType::Weapon, Weapon.Id, 1));
			}
		}
	}
	else
	{
		// 가진 것 강화
		GatherUpgradeChoices(Upgrades);
		if (ExcludeIds)
		{
			Upgrades.RemoveAll([ExcludeIds](const FSurvivorRewardChoice& Choice) { return ExcludeIds->Contains(Choice.Id); });
		}

		// 새로 얻기 (칸이 남아 있을 때만). 무기와 패시브를 한 후보군에 섞는다.
		// 버프/오라/회복 스킬은 패시브 칸을 쓰므로 패시브 칸이 남아 있을 때만
		const bool bWeaponSlotFree = GetUsedWeaponSlots() < Settings->MaxWeaponSlots;
		const bool bPassiveSlotFree = GetUsedPassiveSlots() < Settings->MaxPassiveSlots;
		for (const FSurvivorWeaponDefinition& Weapon : Database.GetWeapons())
		{
			const bool bSlotFree = Weapon.IsPassiveSkill() ? bPassiveSlotFree : bWeaponSlotFree;
			// 무기를 강하게 하지 않는 패시브 칸 스킬(방어 버프/이동기/회복)은 후보에서 뺀다
			const bool bExcludedSkill = Weapon.IsPassiveSkill() && Settings->bExcludeNonWeaponPassiveSkills && !GrantsWeaponStats(Weapon);
			if (bSlotFree && !bExcludedSkill && !IsHiddenAttack(Weapon) && GetWeaponLevel(Weapon.Id) == 0 && IsNewItemAllowed(Weapon.Id))
			{
				NewItems.Add(MakeChoice(ESurvivorRewardType::Weapon, Weapon.Id, 1));
			}
		}
		if (bPassiveSlotFree)
		{
			for (const FSurvivorPassiveDefinition& Passive : Database.GetPassives())
			{
				// 계열 패시브는 목록(OfferedPassiveIds)에 있는 것만 (공용 패시브는 모두)
				const bool bListed = Passive.WeaponType == Settings->CommonPassiveType || Settings->OfferedPassiveIds.Num() == 0
					|| Settings->OfferedPassiveIds.Contains(Passive.Id);
				if (bListed && GetPassiveLevel(Passive.Id) == 0 && IsNewItemAllowed(Passive.Id))
				{
					NewItems.Add(MakeChoice(ESurvivorRewardType::Passive, Passive.Id, 1));
				}
			}
		}
	}

	// 새로 얻기: 등급별로 나눠 두고, 등급을 가중치로 먼저 뽑은 뒤 그 등급 안에서 고르게 뽑는다
	// (후보가 남지 않은 등급은 빼고 다시 나누므로, 예를 들어 패시브 칸이 다 차도 비율은 유지된다)
	TMap<FName, TArray<FSurvivorRewardChoice>> NewItemsByGrade;
	for (const FSurvivorRewardChoice& Choice : NewItems)
	{
		NewItemsByGrade.FindOrAdd(GetRewardGrade(Choice)).Add(Choice);
	}
	int32 NumNewItems = NewItems.Num();

	auto PickNewItem = [&NewItemsByGrade, Settings](FSurvivorRewardChoice& OutChoice) -> bool
	{
		float TotalWeight = 0.f;
		for (const TPair<FName, TArray<FSurvivorRewardChoice>>& Pair : NewItemsByGrade)
		{
			if (Pair.Value.Num() > 0)
			{
				TotalWeight += Settings->GetGradeWeight(Pair.Key);
			}
		}

		TArray<FSurvivorRewardChoice>* PickedPool = nullptr;
		float Roll = FMath::FRandRange(0.f, TotalWeight);
		for (TPair<FName, TArray<FSurvivorRewardChoice>>& Pair : NewItemsByGrade)
		{
			if (Pair.Value.Num() == 0)
			{
				continue;
			}
			PickedPool = &Pair.Value; // 가중치가 모두 0 이거나 반올림 오차가 남으면 마지막으로 본 등급
			Roll -= Settings->GetGradeWeight(Pair.Key);
			if (TotalWeight > 0.f && Roll <= 0.f)
			{
				break;
			}
		}
		if (!PickedPool)
		{
			return false;
		}

		const int32 PickIndex = FMath::RandRange(0, PickedPool->Num() - 1);
		OutChoice = (*PickedPool)[PickIndex];
		PickedPool->RemoveAtSwap(PickIndex);
		return true;
	};

	// 한 번에 여러 레벨 (강화/새로 얻기 모두): +3 (TripleUpgradeChance) / +2 (DoubleUpgradeChance) / +1.
	// 최대 레벨을 넘는 경우는 아예 안 나온다 (예: 무기 7레벨 = +1 만, 6레벨 = +1/+2. 안 맞으면 +1)
	auto RollExtraLevels = [Settings, &Database](FSurvivorRewardChoice& Choice)
	{
		const float LevelRoll = FMath::FRand();
		const int32 ExtraLevels = LevelRoll < Settings->TripleUpgradeChance ? 2
			: (LevelRoll < Settings->TripleUpgradeChance + Settings->DoubleUpgradeChance ? 1 : 0);
		if (ExtraLevels <= 0)
		{
			return;
		}
		int32 MaxLevel = Settings->PassiveMaxLevel;
		if (Choice.Type == ESurvivorRewardType::Weapon)
		{
			const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Choice.Id);
			MaxLevel = Definition ? GetMaxLevel(*Definition) : Choice.NewLevel;
		}
		if (Choice.NewLevel + ExtraLevels <= MaxLevel)
		{
			Choice.NewLevel += ExtraLevels;
		}
	};

	TArray<FSurvivorRewardChoice> Result;
	while (Result.Num() < Count && (Upgrades.Num() > 0 || NumNewItems > 0))
	{
		const bool bPickUpgrade = Upgrades.Num() > 0 && (NumNewItems == 0 || FMath::FRand() < Settings->UpgradeChance);
		if (bPickUpgrade)
		{
			const int32 PickIndex = FMath::RandRange(0, Upgrades.Num() - 1);
			FSurvivorRewardChoice Upgrade = Upgrades[PickIndex];
			Upgrades.RemoveAtSwap(PickIndex);
			RollExtraLevels(Upgrade);
			Result.Add(Upgrade);
			continue;
		}

		FSurvivorRewardChoice NewChoice;
		if (!PickNewItem(NewChoice))
		{
			NumNewItems = 0;
			continue;
		}
		RollExtraLevels(NewChoice); // 처음 얻을 때 바로 2/3레벨
		Result.Add(NewChoice);
		--NumNewItems;
	}
	return Result;
}

void USurvivorWeaponComponent::GatherUpgradeChoices(TArray<FSurvivorRewardChoice>& OutChoices) const
{
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	for (const FSurvivorOwnedWeapon& Weapon : Weapons)
	{
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Weapon.Id);
		if (Definition && Weapon.Level < GetMaxLevel(*Definition))
		{
			FSurvivorRewardChoice& Choice = OutChoices.AddDefaulted_GetRef();
			Choice.Type = ESurvivorRewardType::Weapon;
			Choice.Id = Weapon.Id;
			Choice.NewLevel = Weapon.Level + 1;
		}
	}
	for (const FSurvivorOwnedPassive& Passive : Passives)
	{
		if (Passive.Level < Settings->PassiveMaxLevel && Database.FindPassive(Passive.Id))
		{
			FSurvivorRewardChoice& Choice = OutChoices.AddDefaulted_GetRef();
			Choice.Type = ESurvivorRewardType::Passive;
			Choice.Id = Passive.Id;
			Choice.NewLevel = Passive.Level + 1;
		}
	}
}

TArray<FSurvivorRewardDisplay> USurvivorWeaponComponent::ApplyRandomUpgrades(int32 Count)
{
	TArray<FSurvivorRewardDisplay> Results;
	TSet<FName> AlreadyPicked;
	for (int32 RewardIndex = 0; RewardIndex < Count; ++RewardIndex)
	{
		// 지금 레벨 기준으로 다시 모은다 (같은 것을 두 번 올리면 두 번째는 한 레벨 위에서)
		TArray<FSurvivorRewardChoice> Upgrades;
		GatherUpgradeChoices(Upgrades);
		TArray<FSurvivorRewardChoice> Fresh = Upgrades.FilterByPredicate([&AlreadyPicked](const FSurvivorRewardChoice& Choice)
		{
			return !AlreadyPicked.Contains(Choice.Id);
		});
		const TArray<FSurvivorRewardChoice>& Pool = Fresh.Num() > 0 ? Fresh : Upgrades;

		FSurvivorRewardChoice Choice;
		if (Pool.Num() > 0)
		{
			Choice = Pool[FMath::RandRange(0, Pool.Num() - 1)];
		}
		else
		{
			// 모두 최대 레벨: 새 무기/패시브 (칸이 남아 있으면), 없으면 회복
			const TArray<FSurvivorRewardChoice> NewItems = GenerateRewardChoices(1, false);
			Choice = NewItems.Num() > 0 ? NewItems[0] : MakeHealChoice();
			if (Choice.Type != ESurvivorRewardType::Heal)
			{
				Choice.NewLevel = 1; // 보물 상자는 1레벨씩
			}
		}

		// 설명은 받기 전에 (지금 → 다음)
		Results.Add(DescribeChoice(Choice));
		if (!ApplyReward(Choice))
		{
			UE_LOG(LogSurvivorWeapons, Warning, TEXT("Treasure chest reward %s could not be applied."), *Choice.Id.ToString());
		}
		AlreadyPicked.Add(Choice.Id);
	}
	return Results;
}

FName USurvivorWeaponComponent::GetRewardGrade(const FSurvivorRewardChoice& Choice)
{
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	switch (Choice.Type)
	{
	case ESurvivorRewardType::Weapon:
		if (const FSurvivorWeaponDefinition* Weapon = Database.FindWeapon(Choice.Id))
		{
			return Weapon->Grade;
		}
		break;

	case ESurvivorRewardType::Passive:
		if (const FSurvivorPassiveDefinition* Passive = Database.FindPassive(Choice.Id))
		{
			return Passive->Grade;
		}
		break;

	default:
		break;
	}
	return NAME_None;
}

bool USurvivorWeaponComponent::ConsumeReroll()
{
	if (RerollsLeft <= 0)
	{
		return false;
	}
	--RerollsLeft;
	return true;
}

bool USurvivorWeaponComponent::IsBanishable(const FSurvivorRewardChoice& Choice) const
{
	// 새로 얻는 것만 (처음부터 2/3레벨로 나온 카드 포함)
	return !IsUpgradeChoice(Choice) && Choice.Type != ESurvivorRewardType::Heal && !Choice.Id.IsNone();
}

bool USurvivorWeaponComponent::IsUpgradeChoice(const FSurvivorRewardChoice& Choice) const
{
	switch (Choice.Type)
	{
	case ESurvivorRewardType::Weapon:	return GetWeaponLevel(Choice.Id) > 0;
	case ESurvivorRewardType::Passive:	return GetPassiveLevel(Choice.Id) > 0;
	default:							return false;
	}
}

bool USurvivorWeaponComponent::Banish(const FSurvivorRewardChoice& Choice)
{
	if (BanishesLeft <= 0 || !IsBanishable(Choice) || BanishedIds.Contains(Choice.Id))
	{
		return false;
	}
	--BanishesLeft;
	BanishedIds.Add(Choice.Id);
	UE_LOG(LogSurvivorWeapons, Log, TEXT("Banished %s for this run (%d banish left)."), *Choice.Id.ToString(), BanishesLeft);
	return true;
}

FSurvivorRewardChoice USurvivorWeaponComponent::MakeHealChoice()
{
	FSurvivorRewardChoice Choice;
	Choice.Type = ESurvivorRewardType::Heal;
	Choice.Id = TEXT("Heal");
	Choice.NewLevel = 0;
	return Choice;
}

bool USurvivorWeaponComponent::ApplyReward(const FSurvivorRewardChoice& Choice)
{
	// 강화는 NewLevel 까지 (여러 레벨 강화 카드). 새로 얻는 것은 한 번
	const int32 MaxSteps = FMath::Max(Choice.NewLevel, 1);
	switch (Choice.Type)
	{
	case ESurvivorRewardType::Weapon:
	{
		bool bApplied = false;
		for (int32 Step = 0; Step < MaxSteps && (!bApplied || GetWeaponLevel(Choice.Id) < Choice.NewLevel); ++Step)
		{
			if (!AddWeapon(Choice.Id))
			{
				break;
			}
			bApplied = true;
		}
		return bApplied;
	}

	case ESurvivorRewardType::Passive:
	{
		bool bApplied = false;
		for (int32 Step = 0; Step < MaxSteps && (!bApplied || GetPassiveLevel(Choice.Id) < Choice.NewLevel); ++Step)
		{
			if (!AddPassive(Choice.Id))
			{
				break;
			}
			bApplied = true;
		}
		return bApplied;
	}

	case ESurvivorRewardType::Heal:
		if (Health)
		{
			Health->Heal(Health->GetMaxHealth() * USurvivorWeaponSettings::Get()->FallbackHealRatio);
		}
		return true;

	default:
		return false;
	}
}

FSurvivorRewardDisplay USurvivorWeaponComponent::DescribeChoice(const FSurvivorRewardChoice& Choice) const
{
	using namespace SurvivorWeaponPrivate;

	FSurvivorRewardDisplay Display;
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();

	switch (Choice.Type)
	{
	case ESurvivorRewardType::Weapon:
		if (const FSurvivorWeaponDefinition* Weapon = Database.FindWeapon(Choice.Id))
		{
			DescribeWeapon(*Weapon, Choice.NewLevel, Display);
		}
		break;

	case ESurvivorRewardType::Passive:
		if (const FSurvivorPassiveDefinition* Passive = Database.FindPassive(Choice.Id))
		{
			DescribePassive(*Passive, Choice.NewLevel, Display);
		}
		break;

	case ESurvivorRewardType::Heal:
		Display.Name = LOCTEXT("HealName", "응급 처치");
		Display.CategoryText = LOCTEXT("HealCategory", "회복");
		Display.EffectLines.Add(FText::Format(LOCTEXT("HealEffect", "체력 {0}% 회복"),
			FormatNumber(USurvivorWeaponSettings::Get()->FallbackHealRatio * 100.f, 0)));
		Display.AccentColor = FLinearColor(0.45f, 1.f, 0.5f, 1.f);
		break;
	}

	if (Display.Name.IsEmpty())
	{
		Display.Name = FText::FromName(Choice.Id);
	}
	return Display;
}

void USurvivorWeaponComponent::DescribeWeapon(const FSurvivorWeaponDefinition& Definition, int32 NewLevel, FSurvivorRewardDisplay& OutDisplay) const
{
	using namespace SurvivorWeaponPrivate;

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	OutDisplay.Name = Definition.Name;
	OutDisplay.Icon = Definition.Icon;
	OutDisplay.AccentColor = Settings->GetWeaponTypeColor(Definition.WeaponType);
	// 지금 레벨: 가지지 않았으면 0 (새로 얻기, 처음부터 2/3레벨일 수 있다). 여러 레벨 강화 카드면 NewLevel - 2 이하일 수 있다
	const int32 OwnedLevel = GetWeaponLevel(Definition.Id);
	const int32 CurrentLevel = OwnedLevel <= 0 ? 0 : (OwnedLevel < NewLevel ? OwnedLevel : FMath::Max(NewLevel - 1, 0));
	OutDisplay.bIsNew = CurrentLevel <= 0;
	OutDisplay.CategoryText = MakeWeaponCategoryText(Definition);
	OutDisplay.LevelText = MakeLevelText(CurrentLevel, NewLevel, GetMaxLevel(Definition));
	OutDisplay.GradeText = Settings->GetGradeName(Definition.Grade);
	OutDisplay.GradeColor = Settings->GetGradeColor(Definition.Grade);

	const FSurvivorWeaponNumbers After = ComputeWeaponNumbers(Definition, NewLevel);

	if (!OutDisplay.bIsNew)
	{
		// 강화: 지금 레벨 → 고른 뒤 레벨에서 바뀌는 수치 (지금 스탯 기준 실제 값)
		const FSurvivorWeaponNumbers Before = ComputeWeaponNumbers(Definition, CurrentLevel);
		if (Definition.Kind == ESurvivorWeaponKind::Aura)
		{
			// 오라는 가지고 있는 동안 스탯 자체가 바뀐다: 지금 스탯 → 고른 뒤 스탯
			AddStatPreviewLines(GetModifierSource(Definition.Id), After.Modifiers, OutDisplay.EffectLines);
		}
		else
		{
			AddWeaponChangeLines(Definition, Before, After, OutDisplay.EffectLines);
		}
		if (OutDisplay.EffectLines.Num() == 0)
		{
			OutDisplay.EffectLines.Add(LOCTEXT("BonusNone", "레벨 상승"));
		}
		return;
	}

	// 새 무기: 지금 스탯으로 낼 수 있는 성능
	const FSurvivorWeaponRuntimeStats& RuntimeStats = After.Runtime;
	const FText CooldownText = FormatSeconds(RuntimeStats.Cooldown);
	switch (Definition.Kind)
	{
	case ESurvivorWeaponKind::Attack:
	{
		FText ShapeLine;
		switch (Definition.Shape)
		{
		case ESurvivorAttackShape::AreaAtTarget:
			ShapeLine = FText::Format(LOCTEXT("ShapeAreaTarget", "적 위치에 범위 공격 (반경 {0}m, 최대 {1}명)"),
				FormatMeters(RuntimeStats.AreaRadius), FText::AsNumber(RuntimeStats.Count));
			break;
		case ESurvivorAttackShape::AreaAtSelf:
			ShapeLine = FText::Format(LOCTEXT("ShapeAreaSelf", "주변 범위 공격 (반경 {0}m, 최대 {1}명)"),
				FormatMeters(RuntimeStats.AreaRadius), FText::AsNumber(RuntimeStats.Count));
			break;
		case ESurvivorAttackShape::Projectile:
			ShapeLine = Definition.AreaRange > 0.f
				? FText::Format(LOCTEXT("ShapeProjectileArea", "투사체 {0}발 (폭발 반경 {1}m)"), FText::AsNumber(RuntimeStats.Count), FormatMeters(RuntimeStats.AreaRadius))
				: FText::Format(LOCTEXT("ShapeProjectile", "투사체 {0}발"), FText::AsNumber(RuntimeStats.Count));
			break;
		default:
			ShapeLine = RuntimeStats.Count > 1
				? FText::Format(LOCTEXT("ShapeSingleMulti", "가까운 적 {0}명 타격"), FText::AsNumber(RuntimeStats.Count))
				: LOCTEXT("ShapeSingle", "가장 가까운 적 타격");
			break;
		}
		if (Definition.bDirectHit)
		{
			OutDisplay.EffectLines.Add(ShapeLine);
			OutDisplay.EffectLines.Add(FText::Format(LOCTEXT("AttackDamage", "피해 {0} · 쿨타임 {1}초"), FormatAmount(After.Damage), CooldownText));
		}
		else
		{
			OutDisplay.EffectLines.Add(FText::Format(LOCTEXT("FieldOnlyCooldown", "쿨타임 {0}초"), CooldownText));
		}
		AddFieldCardLines(Definition, After, OutDisplay.EffectLines);
		if (After.Knockback > 0.f)
		{
			OutDisplay.EffectLines.Add(FText::Format(LOCTEXT("AttackKnockback", "넉백 {0}m"), FormatMeters(After.Knockback)));
		}
		break;
	}

	case ESurvivorWeaponKind::Buff:
	{
		TArray<FText> EffectTexts;
		for (const FSurvivorStatModifier& Modifier : After.Modifiers)
		{
			EffectTexts.Add(FormatModifier(Modifier));
		}
		OutDisplay.EffectLines.Add(FText::Format(LOCTEXT("BuffEffect", "{0}초마다 {1}초 동안"), CooldownText, FormatSeconds(RuntimeStats.BuffDuration)));
		OutDisplay.EffectLines.Add(JoinTexts(EffectTexts));
		AddFieldCardLines(Definition, After, OutDisplay.EffectLines);
		break;
	}

	case ESurvivorWeaponKind::Aura:
		OutDisplay.EffectLines.Add(LOCTEXT("AuraEffect", "가지고 있는 동안 계속"));
		AddStatPreviewLines(GetModifierSource(Definition.Id), After.Modifiers, OutDisplay.EffectLines);
		break;

	case ESurvivorWeaponKind::Heal:
		OutDisplay.EffectLines.Add(FText::Format(LOCTEXT("HealWeaponEffect", "{0}초마다 체력 {1} 회복"), CooldownText, FormatAmount(After.HealAmount)));
		break;
	}

	if (Settings->bShowWeaponDescription)
	{
		OutDisplay.FlavorText = Definition.Description;
	}
}

void USurvivorWeaponComponent::AddWeaponChangeLines(const FSurvivorWeaponDefinition& Definition, const FSurvivorWeaponNumbers& Before,
	const FSurvivorWeaponNumbers& After, TArray<FText>& OutLines) const
{
	using namespace SurvivorWeaponPrivate;

	switch (Definition.Kind)
	{
	case ESurvivorWeaponKind::Attack:
		if (HasChanged(Before.Damage, After.Damage))
		{
			OutLines.Add(MakeChangeLine(LOCTEXT("LabelDamage", "피해"), FormatAmount(Before.Damage), FormatAmount(After.Damage)));
		}
		if (Before.Runtime.Count != After.Runtime.Count)
		{
			OutLines.Add(MakeChangeLine(GetCountLabel(Definition), FText::AsNumber(Before.Runtime.Count), FText::AsNumber(After.Runtime.Count)));
		}
		if (HasChanged(Before.Runtime.AreaRadius, After.Runtime.AreaRadius) && After.Runtime.AreaRadius > 0.f)
		{
			OutLines.Add(MakeChangeLine(LOCTEXT("LabelAreaRadius", "범위 반경"),
				FText::Format(LOCTEXT("MetersValue", "{0}m"), FormatMeters(Before.Runtime.AreaRadius)),
				FText::Format(LOCTEXT("MetersValue", "{0}m"), FormatMeters(After.Runtime.AreaRadius))));
		}
		break;

	case ESurvivorWeaponKind::Buff:
	{
		// 버프 효과: 지금 레벨의 보너스 → 다음 레벨의 보너스 (스탯마다)
		for (const FSurvivorStatModifier& AfterModifier : After.Modifiers)
		{
			const FSurvivorStatModifier* BeforeModifier = Before.Modifiers.FindByPredicate([&AfterModifier](const FSurvivorStatModifier& Candidate)
			{
				return Candidate.StatId == AfterModifier.StatId && Candidate.Op == AfterModifier.Op;
			});
			if (!BeforeModifier || HasChanged(BeforeModifier->Value, AfterModifier.Value))
			{
				OutLines.Add(MakeChangeLine(GetStatLabel(AfterModifier.StatId, AfterModifier.WeaponType),
					BeforeModifier ? FormatModifierValue(*BeforeModifier) : LOCTEXT("NoValue", "-"), FormatModifierValue(AfterModifier)));
			}
		}
		if (HasChanged(Before.Runtime.BuffDuration, After.Runtime.BuffDuration))
		{
			OutLines.Add(MakeChangeLine(LOCTEXT("LabelBuffDuration", "지속 시간"),
				FText::Format(LOCTEXT("SecondsValue", "{0}초"), FormatSeconds(Before.Runtime.BuffDuration)),
				FText::Format(LOCTEXT("SecondsValue", "{0}초"), FormatSeconds(After.Runtime.BuffDuration))));
		}
		break;
	}

	case ESurvivorWeaponKind::Heal:
		if (HasChanged(Before.HealAmount, After.HealAmount))
		{
			OutLines.Add(MakeChangeLine(LOCTEXT("LabelHealAmount", "회복량"), FormatAmount(Before.HealAmount), FormatAmount(After.HealAmount)));
		}
		break;

	default:
		break;
	}

	if (Definition.Fields.Num() > 0)
	{
		if (HasChanged(Before.FieldTickDamage, After.FieldTickDamage))
		{
			OutLines.Add(MakeChangeLine(LOCTEXT("LabelFieldDamage", "장판 피해"), FormatAmount(Before.FieldTickDamage), FormatAmount(After.FieldTickDamage)));
		}
		if (HasChanged(Before.FieldRangeScale, After.FieldRangeScale))
		{
			const FSurvivorSkillFieldData& Field = Definition.Fields[0];
			OutLines.Add(MakeChangeLine(LOCTEXT("LabelFieldSize", "장판 크기"), MakeFieldShapeText(Field, Before.FieldRangeScale),
				MakeFieldShapeText(Field, After.FieldRangeScale)));
		}
	}

	if (Definition.Kind != ESurvivorWeaponKind::Aura && HasChanged(Before.Runtime.Cooldown, After.Runtime.Cooldown))
	{
		OutLines.Add(MakeChangeLine(LOCTEXT("LabelCooldown", "쿨타임"),
			FText::Format(LOCTEXT("SecondsValue", "{0}초"), FormatSeconds(Before.Runtime.Cooldown)),
			FText::Format(LOCTEXT("SecondsValue", "{0}초"), FormatSeconds(After.Runtime.Cooldown))));
	}
}

void USurvivorWeaponComponent::AddStatPreviewLines(FName Source, const TArray<FSurvivorStatModifier>& NewModifiers, TArray<FText>& OutLines) const
{
	using namespace SurvivorWeaponPrivate;

	const USurvivorStatSettings* StatSettings = USurvivorStatSettings::Get();
	if (!Stats)
	{
		// 스탯 컴포넌트가 없으면 미리 보기를 못 한다: 보너스 값만
		for (const FSurvivorStatModifier& Modifier : NewModifiers)
		{
			OutLines.Add(FormatModifier(Modifier));
		}
		return;
	}

	// 1) 바뀌는 스탯: 지금 값 → 고른 뒤 값. 계열 보너스(Modifier.WeaponType = 계열 묶음)는 그 묶음 무기가 쓰는 값
	TArray<TPair<FName, FName>> ChangedStats; // (스탯, 계열)
	TArray<FName> ChangedStatIds;
	TArray<FName> BonusWeaponTypes;
	for (const FSurvivorStatModifier& Modifier : NewModifiers)
	{
		ChangedStats.AddUnique(TPair<FName, FName>(Modifier.StatId, Modifier.WeaponType));
		ChangedStatIds.AddUnique(Modifier.StatId);
		if (!Modifier.WeaponType.IsNone())
		{
			BonusWeaponTypes.AddUnique(Modifier.WeaponType);
		}
	}
	for (const TPair<FName, FName>& Changed : ChangedStats)
	{
		const float Current = Stats->GetWeaponStat(Changed.Key, Changed.Value);
		const float Preview = Stats->PreviewWeaponStat(Changed.Key, Changed.Value, Source, NewModifiers);
		OutLines.Add(MakeChangeLine(GetStatLabel(Changed.Key, Changed.Value), StatSettings->FormatStatValue(Changed.Key, Current),
			StatSettings->FormatStatValue(Changed.Key, Preview)));
	}

	// 2) 그 스탯 때문에 달라지는 가진 공격 무기 (피해 / 쿨타임). 계열 보너스는 같은 묶음 계열 무기에서만 달라진다
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	const USurvivorWeaponSettings* WeaponSettings = USurvivorWeaponSettings::Get();
	TArray<FName> OwnedAttackTypes; // 가진 공격 무기의 묶음
	int32 NumShown = 0;
	int32 NumHidden = 0;
	for (const FSurvivorOwnedWeapon& Owned : Weapons)
	{
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Owned.Id);
		if (!Definition || Definition->Kind != ESurvivorWeaponKind::Attack)
		{
			continue;
		}
		OwnedAttackTypes.AddUnique(WeaponSettings->GetWeaponStatScope(Definition->WeaponType));

		// 이 무기 계열 기준으로 고른 뒤 값
		TMap<FName, float> Overrides;
		for (const FName& StatId : ChangedStatIds)
		{
			Overrides.Add(StatId, Stats->PreviewWeaponStat(StatId, Definition->WeaponType, Source, NewModifiers));
		}

		const FSurvivorWeaponNumbers Before = ComputeWeaponNumbers(*Definition, Owned.Level);
		const FSurvivorWeaponNumbers After = ComputeWeaponNumbers(*Definition, Owned.Level, &Overrides);
		const float BeforeDamage = GetHeadlineDamage(Before);
		const float AfterDamage = GetHeadlineDamage(After);
		const bool bDamageChanged = HasChanged(BeforeDamage, AfterDamage);
		const bool bCooldownChanged = HasChanged(Before.Runtime.Cooldown, After.Runtime.Cooldown);
		const bool bCountChanged = Before.Runtime.Count != After.Runtime.Count;
		if (!bDamageChanged && !bCooldownChanged && !bCountChanged)
		{
			continue;
		}
		if (NumShown >= MaxWeaponImpactLines)
		{
			++NumHidden;
			continue;
		}

		TArray<FText> Parts;
		if (bDamageChanged)
		{
			Parts.Add(MakeChangeLine(Before.Damage > 0.f ? LOCTEXT("LabelDamage", "피해") : LOCTEXT("LabelFieldDamage", "장판 피해"),
				FormatAmount(BeforeDamage), FormatAmount(AfterDamage)));
		}
		if (bCooldownChanged)
		{
			Parts.Add(MakeChangeLine(LOCTEXT("LabelCooldown", "쿨타임"),
				FText::Format(LOCTEXT("SecondsValue", "{0}초"), FormatSeconds(Before.Runtime.Cooldown)),
				FText::Format(LOCTEXT("SecondsValue", "{0}초"), FormatSeconds(After.Runtime.Cooldown))));
		}
		if (bCountChanged)
		{
			Parts.Add(MakeChangeLine(GetCountLabel(*Definition), FText::AsNumber(Before.Runtime.Count), FText::AsNumber(After.Runtime.Count)));
		}
		OutLines.Add(FText::Format(LOCTEXT("WeaponImpactLine", "· {0}: {1}"), Definition->Name, JoinTexts(Parts)));
		++NumShown;
	}
	if (NumHidden > 0)
	{
		OutLines.Add(FText::Format(LOCTEXT("WeaponImpactMore", "· 그 밖의 무기 {0}개도 강해짐"), FText::AsNumber(NumHidden)));
	}

	// 3) 계열 보너스인데 그 묶음 공격 무기가 없다
	for (const FName& WeaponType : BonusWeaponTypes)
	{
		const FName Scope = WeaponSettings->GetWeaponStatScope(WeaponType);
		if (!OwnedAttackTypes.Contains(Scope))
		{
			OutLines.Add(FText::Format(LOCTEXT("NoWeaponOfScope", "· 대상 무기({0})가 없어 무기 효과는 아직 없음"),
				WeaponSettings->GetWeaponScopeTypesText(Scope)));
		}
	}
}

void USurvivorWeaponComponent::DescribePassive(const FSurvivorPassiveDefinition& Definition, int32 NewLevel, FSurvivorRewardDisplay& OutDisplay) const
{
	using namespace SurvivorWeaponPrivate;

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	OutDisplay.Name = Definition.Name;
	OutDisplay.Icon = Definition.Icon;
	OutDisplay.AccentColor = Settings->GetWeaponTypeColor(Definition.WeaponType);
	OutDisplay.CategoryText = FText::Format(LOCTEXT("PassiveCategory", "패시브 · {0}"), Settings->GetWeaponTypeName(Definition.WeaponType));
	const int32 OwnedLevel = GetPassiveLevel(Definition.Id);
	const int32 CurrentLevel = OwnedLevel <= 0 ? 0 : (OwnedLevel < NewLevel ? OwnedLevel : FMath::Max(NewLevel - 1, 0));
	OutDisplay.bIsNew = CurrentLevel <= 0;
	OutDisplay.LevelText = MakeLevelText(CurrentLevel, NewLevel, Settings->PassiveMaxLevel);
	OutDisplay.GradeText = Settings->GetGradeName(Definition.Grade);
	OutDisplay.GradeColor = Settings->GetGradeColor(Definition.Grade);

	TArray<FSurvivorStatModifier> NewModifiers;
	GetPassiveModifiers(Definition, NewLevel, NewModifiers);

	const bool bCommonPassive = Definition.WeaponType == Settings->CommonPassiveType;
	if (bCommonPassive)
	{
		// 공용 패시브: 영향받는 무기/스탯이 많아서 패시브 자체의 보너스만 (새로: 공격력 +10%, 강화: 공격력 +10% → +20%)
		TArray<FSurvivorStatModifier> OldModifiers;
		if (CurrentLevel > 0)
		{
			GetPassiveModifiers(Definition, CurrentLevel, OldModifiers);
		}
		for (const FSurvivorStatModifier& Modifier : NewModifiers)
		{
			const FSurvivorStatModifier* Old = OldModifiers.FindByPredicate([&Modifier](const FSurvivorStatModifier& Candidate)
			{
				return Candidate.StatId == Modifier.StatId && Candidate.Op == Modifier.Op;
			});
			OutDisplay.EffectLines.Add(Old
				? MakeChangeLine(GetStatLabel(Modifier.StatId, Modifier.WeaponType), FormatModifierValue(*Old), FormatModifierValue(Modifier))
				: FormatModifier(Modifier));
		}
	}
	else
	{
		// 지금 스탯 → 이 레벨이 되면 스탯 (+ 그 때문에 바뀌는 무기 피해/쿨타임)
		AddStatPreviewLines(GetModifierSource(Definition.Id), NewModifiers, OutDisplay.EffectLines);
	}

	// 공용 패시브 설명은 직접 쓴 것이라 (무엇에 붙는지) 항상 보여준다
	if (Settings->bShowPassiveDescription || bCommonPassive)
	{
		OutDisplay.FlavorText = Definition.Description;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// 일시정지 화면 상세 (가진 무기/패시브의 지금 수치)
// ---------------------------------------------------------------------------------------------------------------------

FSurvivorRewardDisplay USurvivorWeaponComponent::DescribeOwned(ESurvivorRewardType Type, FName Id) const
{
	FSurvivorRewardDisplay Display;
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();

	if (Type == ESurvivorRewardType::Weapon)
	{
		const FSurvivorOwnedWeapon* Owned = Weapons.FindByPredicate([Id](const FSurvivorOwnedWeapon& Candidate) { return Candidate.Id == Id; });
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Id);
		if (Owned && Definition)
		{
			DescribeOwnedWeapon(*Definition, *Owned, Display);
		}
	}
	else if (Type == ESurvivorRewardType::Passive)
	{
		const FSurvivorOwnedPassive* Owned = Passives.FindByPredicate([Id](const FSurvivorOwnedPassive& Candidate) { return Candidate.Id == Id; });
		const FSurvivorPassiveDefinition* Definition = Database.FindPassive(Id);
		if (Owned && Definition)
		{
			DescribeOwnedPassive(*Definition, *Owned, Display);
		}
	}

	if (Display.Name.IsEmpty())
	{
		Display.Name = FText::FromName(Id);
	}
	return Display;
}

void USurvivorWeaponComponent::DescribeOwnedWeapon(const FSurvivorWeaponDefinition& Definition, const FSurvivorOwnedWeapon& Owned, FSurvivorRewardDisplay& OutDisplay) const
{
	using namespace SurvivorWeaponPrivate;

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const USurvivorStatSettings* StatSettings = USurvivorStatSettings::Get();

	OutDisplay.Name = Definition.Name;
	OutDisplay.Icon = Definition.Icon;
	OutDisplay.AccentColor = Settings->GetWeaponTypeColor(Definition.WeaponType);
	OutDisplay.CategoryText = MakeWeaponCategoryText(Definition);
	OutDisplay.LevelText = MakeOwnedLevelText(Owned.Level, GetMaxLevel(Definition));
	OutDisplay.GradeText = Settings->GetGradeName(Definition.Grade);
	OutDisplay.GradeColor = Settings->GetGradeColor(Definition.Grade);
	OutDisplay.FlavorText = Definition.Description;

	const FSurvivorWeaponNumbers Numbers = ComputeWeaponNumbers(Definition, Owned.Level);
	const FSurvivorWeaponRuntimeStats& RuntimeStats = Numbers.Runtime;
	TArray<FSurvivorDetailLine>& Lines = OutDisplay.DetailLines;
	auto AddLine = [&Lines](const FText& Label, const FText& Value)
	{
		FSurvivorDetailLine& Line = Lines.AddDefaulted_GetRef();
		Line.Label = Label;
		Line.Value = Value;
	};
	auto SecondsText = [](float Seconds)
	{
		return FText::Format(LOCTEXT("SecondsValue", "{0}초"), FormatSeconds(Seconds));
	};
	auto MetersText = [](float Centimeters)
	{
		return FText::Format(LOCTEXT("MetersValue", "{0}m"), FormatMeters(Centimeters));
	};

	switch (Definition.Kind)
	{
	case ESurvivorWeaponKind::Attack:
	{
		if (Definition.bDirectHit)
		{
			AddLine(LOCTEXT("LabelDamage", "피해"), FText::Format(LOCTEXT("DetailDamage", "{0}  (치명타 {1})"),
				FormatAmount(Numbers.Damage), FormatAmount(Numbers.CritHitDamage)));
		}
		AddLine(LOCTEXT("LabelCritChance", "치명타 확률"), StatSettings->FormatStatValue(SurvivorStats::CritChance(), Numbers.CritChance));
		AddLine(LOCTEXT("LabelDps", "초당 피해"), FText::Format(LOCTEXT("DetailDps", "약 {0}  (대상 하나, 치명타 포함)"), FormatAmount(Numbers.DamagePerSecond)));
		AddLine(LOCTEXT("LabelCooldown", "쿨타임"), SecondsText(RuntimeStats.Cooldown));
		if (!Definition.bDirectHit)
		{
			break; // 장판만 까는 무기: 장판 수치는 아래에서
		}

		FText ShapeText;
		switch (Definition.Shape)
		{
		case ESurvivorAttackShape::AreaAtTarget:	ShapeText = LOCTEXT("DetailShapeAreaTarget", "가까운 적 위치에 범위 공격"); break;
		case ESurvivorAttackShape::AreaAtSelf:		ShapeText = LOCTEXT("DetailShapeAreaSelf", "내 주변 범위 공격"); break;
		case ESurvivorAttackShape::Projectile:		ShapeText = LOCTEXT("DetailShapeProjectile", "가까운 적에게 투사체"); break;
		default:									ShapeText = LOCTEXT("DetailShapeSingle", "가까운 적 직접 타격"); break;
		}
		AddLine(LOCTEXT("LabelShape", "공격 방식"), ShapeText);
		AddLine(GetCountLabel(Definition), FText::AsNumber(RuntimeStats.Count));
		if (RuntimeStats.AreaRadius > 0.f)
		{
			AddLine(Definition.Shape == ESurvivorAttackShape::Projectile ? LOCTEXT("LabelExplosionRadius", "폭발 반경") : LOCTEXT("LabelAreaRadius", "범위 반경"),
				MetersText(RuntimeStats.AreaRadius));
		}
		// 내 주변 범위 공격은 범위 반경 안에 적이 있으면 발동한다 (사거리를 쓰지 않는다)
		if (Definition.Shape != ESurvivorAttackShape::AreaAtSelf)
		{
			AddLine(LOCTEXT("LabelAcquireRange", "사거리"), MetersText(RuntimeStats.AcquireRange));
		}
		AddLine(LOCTEXT("LabelKnockback", "넉백"), MetersText(Numbers.Knockback));

		const float Permil = Definition.DamagePermil > 0.f ? Definition.DamagePermil : Settings->DefaultDamagePermil;
		AddLine(LOCTEXT("LabelDamageScale", "피해 계수"), MakeDamageScaleText(Permil, RuntimeStats));
		if (Definition.HitTimes.Num() > 1)
		{
			AddLine(LOCTEXT("LabelHits", "타격"), FText::Format(LOCTEXT("DetailHits", "{0}회로 나눠서"), FText::AsNumber(Definition.HitTimes.Num())));
		}
		break;
	}

	case ESurvivorWeaponKind::Buff:
		AddLine(LOCTEXT("LabelCooldown", "쿨타임"), SecondsText(RuntimeStats.Cooldown));
		AddLine(LOCTEXT("LabelBuffDuration", "지속 시간"), SecondsText(RuntimeStats.BuffDuration));
		for (const FSurvivorStatModifier& Modifier : Numbers.Modifiers)
		{
			AddLine(GetStatLabel(Modifier.StatId, Modifier.WeaponType), FormatModifierValue(Modifier));
		}
		AddLine(LOCTEXT("LabelBuffState", "상태"), Owned.BuffRemaining > 0.f
			? FText::Format(LOCTEXT("BuffActive", "사용 중 ({0}초 남음)"), FormatNumber(Owned.BuffRemaining, 1))
			: FText::Format(LOCTEXT("BuffWaiting", "대기 ({0}초 뒤)"), FormatNumber(FMath::Max(Owned.CooldownRemaining, 0.f), 1)));
		break;

	case ESurvivorWeaponKind::Aura:
		AddLine(LOCTEXT("LabelAura", "효과"), LOCTEXT("AuraAlways", "가지고 있는 동안 계속"));
		for (const FSurvivorStatModifier& Modifier : Numbers.Modifiers)
		{
			AddLine(GetStatLabel(Modifier.StatId, Modifier.WeaponType), FormatModifierValue(Modifier));
		}
		break;

	case ESurvivorWeaponKind::Heal:
	{
		const float MaxHealthValue = Health ? Health->GetMaxHealth() : GetOwnerStat(SurvivorStats::MaxHealth());
		AddLine(LOCTEXT("LabelHealAmount", "회복량"), FText::Format(LOCTEXT("DetailHeal", "{0}  (최대 체력의 {1}%)"), FormatAmount(Numbers.HealAmount),
			FormatNumber(MaxHealthValue > 0.f ? Numbers.HealAmount / MaxHealthValue * 100.f : 0.f, 1)));
		AddLine(LOCTEXT("LabelCooldown", "쿨타임"), SecondsText(RuntimeStats.Cooldown));
		break;
	}
	}

	// 장판
	if (Definition.Fields.Num() > 0)
	{
		const FSurvivorSkillFieldData& Field = Definition.Fields[0];
		AddLine(LOCTEXT("LabelField", "장판"), FText::Format(LOCTEXT("DetailFieldShape", "{0} · {1}"),
			Field.AtTarget ? LOCTEXT("FieldAtTargetShort", "적 위치") : LOCTEXT("FieldAtSelfShort", "내 위치"),
			MakeFieldShapeText(Field, Numbers.FieldRangeScale)));
		if (Numbers.FieldTickDamage > 0.f)
		{
			AddLine(LOCTEXT("LabelFieldDamage", "장판 피해"), FText::Format(LOCTEXT("DetailFieldDamage", "{0} / {1}초  (치명타 {2})"),
				FormatAmount(Numbers.FieldTickDamage), FormatSeconds(Numbers.FieldTickInterval),
				FormatAmount(Numbers.FieldTickDamage * (1.f + FMath::Max(GetWeaponStat(SurvivorStats::CritDamage(), Definition.WeaponType), 0.f)))));
			AddLine(LOCTEXT("LabelFieldDamageScale", "장판 피해 계수"), MakeDamageScaleText(Field.TickDamagePermil * Settings->FieldDamageScale, RuntimeStats));
		}
		AddLine(LOCTEXT("LabelFieldDuration", "장판 지속"), SecondsText(Numbers.FieldDuration));
		if (GetFieldSlowPercent(Field) > 0.f)
		{
			AddLine(LOCTEXT("LabelFieldSlow", "이동 속도 감소"), FText::Format(LOCTEXT("DetailFieldSlow", "{0}%  (장판 안의 적)"),
				FormatNumber(GetFieldSlowPercent(Field), 0)));
		}
	}

	if (Definition.Kind != ESurvivorWeaponKind::Aura && Definition.Kind != ESurvivorWeaponKind::Buff)
	{
		AddLine(LOCTEXT("LabelNextFire", "다음 발동"), Owned.CooldownRemaining > 0.f
			? SecondsText(Owned.CooldownRemaining) : LOCTEXT("ReadyToFire", "준비됨"));
	}
}

void USurvivorWeaponComponent::DescribeOwnedPassive(const FSurvivorPassiveDefinition& Definition, const FSurvivorOwnedPassive& Owned, FSurvivorRewardDisplay& OutDisplay) const
{
	using namespace SurvivorWeaponPrivate;

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const USurvivorStatSettings* StatSettings = USurvivorStatSettings::Get();

	OutDisplay.Name = Definition.Name;
	OutDisplay.Icon = Definition.Icon;
	OutDisplay.AccentColor = Settings->GetWeaponTypeColor(Definition.WeaponType);
	OutDisplay.CategoryText = FText::Format(LOCTEXT("PassiveCategory", "패시브 · {0}"), Settings->GetWeaponTypeName(Definition.WeaponType));
	OutDisplay.LevelText = MakeOwnedLevelText(Owned.Level, Settings->PassiveMaxLevel);
	OutDisplay.GradeText = Settings->GetGradeName(Definition.Grade);
	OutDisplay.GradeColor = Settings->GetGradeColor(Definition.Grade);
	OutDisplay.FlavorText = Definition.Description;

	// 스탯마다: 이 패시브가 주는 보너스 (지금 스탯 값. 계열 보너스는 그 계열 무기가 쓰는 값)
	TArray<FSurvivorStatModifier> Modifiers;
	GetPassiveModifiers(Definition, Owned.Level, Modifiers);
	bool bHasWeaponBonus = false;
	for (const FSurvivorStatModifier& Modifier : Modifiers)
	{
		bHasWeaponBonus |= !Modifier.WeaponType.IsNone();
		FSurvivorDetailLine& Line = OutDisplay.DetailLines.AddDefaulted_GetRef();
		Line.Label = GetStatLabel(Modifier.StatId, Modifier.WeaponType);
		Line.Value = FText::Format(LOCTEXT("DetailPassiveValue", "{0}  (지금 {1})"), FormatModifierValue(Modifier),
			StatSettings->FormatStatValue(Modifier.StatId, GetWeaponStat(Modifier.StatId, Modifier.WeaponType)));
	}

	// 무기 스탯이 붙는 대상: 같은 묶음(WeaponGroups) 계열 공격 무기 수
	if (bHasWeaponBonus)
	{
		const FName Scope = Settings->GetWeaponStatScope(Definition.WeaponType);
		int32 NumMatching = 0;
		const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
		for (const FSurvivorOwnedWeapon& Weapon : Weapons)
		{
			const FSurvivorWeaponDefinition* WeaponDefinition = Database.FindWeapon(Weapon.Id);
			if (WeaponDefinition && WeaponDefinition->Kind == ESurvivorWeaponKind::Attack && Settings->GetWeaponStatScope(WeaponDefinition->WeaponType) == Scope)
			{
				++NumMatching;
			}
		}
		const FText TypesText = Settings->GetWeaponScopeTypesText(Scope);
		FSurvivorDetailLine& Line = OutDisplay.DetailLines.AddDefaulted_GetRef();
		Line.Label = LOCTEXT("LabelWeaponBonusTarget", "무기 효과 대상");
		Line.Value = NumMatching > 0
			? FText::Format(LOCTEXT("WeaponScopeTargetCount", "{0} (가진 것 {1}개)"), TypesText, FText::AsNumber(NumMatching))
			: FText::Format(LOCTEXT("WeaponScopeTargetNone", "{0} (가진 것 없음)"), TypesText);
	}

	if (Owned.Level < Settings->PassiveMaxLevel)
	{
		TArray<FSurvivorStatModifier> PerLevel;
		GetPassiveModifiers(Definition, 1, PerLevel);
		TArray<FText> PerLevelTexts;
		for (const FSurvivorStatModifier& Modifier : PerLevel)
		{
			PerLevelTexts.Add(FormatModifier(Modifier));
		}
		FSurvivorDetailLine& Line = OutDisplay.DetailLines.AddDefaulted_GetRef();
		Line.Label = LOCTEXT("LabelPerLevel", "레벨마다");
		Line.Value = JoinTexts(PerLevelTexts);
	}
}

FText USurvivorWeaponComponent::GetStatLabel(FName StatId, FName WeaponType) const
{
	const FText StatName = USurvivorStatSettings::Get()->GetStatDisplayName(StatId);
	if (WeaponType.IsNone())
	{
		return StatName;
	}
	// 계열 묶음 이름 (예: "한손 무기 공격력"), 묶음에 없는 계열이면 계열 이름
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	return FText::Format(LOCTEXT("WeaponTypeStatLabel", "{0} {1}"), Settings->GetWeaponScopeName(Settings->GetWeaponStatScope(WeaponType)), StatName);
}

FText USurvivorWeaponComponent::FormatModifier(const FSurvivorStatModifier& Modifier) const
{
	return FText::Format(LOCTEXT("ModifierFormat", "{0} {1}"), GetStatLabel(Modifier.StatId, Modifier.WeaponType), FormatModifierValue(Modifier));
}

FText USurvivorWeaponComponent::FormatModifierValue(const FSurvivorStatModifier& Modifier) const
{
	using namespace SurvivorWeaponPrivate;

	const FSurvivorStatDefinition* Definition = USurvivorStatSettings::Get()->FindStat(Modifier.StatId);
	const bool bPercent = Modifier.Op == ESurvivorStatModifierOp::Percent || (Definition && Definition->bDisplayAsPercent);
	return bPercent ? FormatSignedPercent(Modifier.Value) : FormatSigned(Modifier.Value, 2);
}

// ---------------------------------------------------------------------------------------------------------------------
// 스탯 보너스 (패시브 / 버프 / 오라)
// ---------------------------------------------------------------------------------------------------------------------

void USurvivorWeaponComponent::MapStatMods(const TArray<FSurvivorSkillStatMod>& StatMods, float Multiplier, FName WeaponType,
	TArray<FSurvivorStatModifier>& OutModifiers) const
{
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	for (const FSurvivorSkillStatMod& Mod : StatMods)
	{
		FName StatId;
		ESurvivorStatModifierOp Op = ESurvivorStatModifierOp::Add;
		float Scale = 0.f;
		if (!Settings->ResolveStatMod(Mod.Category, StatId, Op, Scale))
		{
			continue; // 모르는 스탯 이름
		}

		const float Value = Mod.Value * Scale * Multiplier;
		if (FMath::IsNearlyZero(Value))
		{
			continue;
		}

		// 무기 스탯은 이 패시브/버프의 계열 무기에만 (공용 스탯은 None)
		const FName BonusWeaponType = Settings->GetPassiveBonusWeaponType(StatId, WeaponType);
		FSurvivorStatModifier* Existing = OutModifiers.FindByPredicate([StatId, Op, BonusWeaponType](const FSurvivorStatModifier& Modifier)
		{
			return Modifier.StatId == StatId && Modifier.Op == Op && Modifier.WeaponType == BonusWeaponType;
		});
		if (Existing)
		{
			Existing->Value += Value;
		}
		else
		{
			FSurvivorStatModifier& Modifier = OutModifiers.AddDefaulted_GetRef();
			Modifier.StatId = StatId;
			Modifier.Op = Op;
			Modifier.Value = Value;
			Modifier.WeaponType = BonusWeaponType;
		}
	}
}

void USurvivorWeaponComponent::GetBuffModifiers(const FSurvivorWeaponDefinition& Definition, float Multiplier, TArray<FSurvivorStatModifier>& OutModifiers) const
{
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const float ScaledMultiplier = Multiplier * FMath::Max(Settings->PassiveEffectScale, 0.f);
	MapStatMods(Definition.StatMods, ScaledMultiplier, Definition.WeaponType, OutModifiers);
	if (OutModifiers.Num() > 0)
	{
		return;
	}

	// 서바이버 스탯으로 바꿀 수 있는 효과가 없으면 기본 효과 (피해 증가는 이 계열 무기에만)
	FSurvivorStatModifier Fallback = Settings->FallbackBuffModifier;
	if (!Fallback.StatId.IsNone())
	{
		Fallback.Value *= ScaledMultiplier;
		Fallback.Source = NAME_None;
		Fallback.WeaponType = Settings->GetPassiveBonusWeaponType(Fallback.StatId, Definition.WeaponType);
		OutModifiers.Add(Fallback);
	}
}

bool USurvivorWeaponComponent::GrantsWeaponStats(const FSurvivorWeaponDefinition& Definition) const
{
	switch (Definition.Kind)
	{
	case ESurvivorWeaponKind::Attack:
		return true;
	case ESurvivorWeaponKind::Heal:
		return false;
	default:
		break;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	TArray<FSurvivorStatModifier> Modifiers;
	GetBuffModifiers(Definition, 1.f, Modifiers);
	return Modifiers.ContainsByPredicate([Settings](const FSurvivorStatModifier& Modifier)
	{
		return Settings->IsWeaponTypeStat(Modifier.StatId);
	});
}

void USurvivorWeaponComponent::GetPassiveModifiers(const FSurvivorPassiveDefinition& Definition, int32 Level, TArray<FSurvivorStatModifier>& OutModifiers) const
{
	// 효과 배율 = PassiveEffectScale × 계열 묶음 배율 (양손/원거리 무기 패시브 × 1.2)
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const float Multiplier = static_cast<float>(Level) * Settings->GetPassiveEffectScale(Definition.WeaponType);
	MapStatMods(Definition.StatMods, Multiplier, Definition.WeaponType, OutModifiers);

	// 서바이버 스탯 직접 (공용 패시브: 기본은 PassiveEffectScale 없이 값 × 레벨)
	const bool bCommonPassive = Definition.WeaponType == Settings->CommonPassiveType;
	const float DirectMultiplier = (bCommonPassive && !Settings->bScaleCommonPassives) ? static_cast<float>(Level) : Multiplier;
	for (const FSurvivorStatModifier& PerLevel : Definition.StatModifiers)
	{
		if (PerLevel.StatId.IsNone() || FMath::IsNearlyZero(PerLevel.Value))
		{
			continue;
		}
		FSurvivorStatModifier& Modifier = OutModifiers.Add_GetRef(PerLevel);
		Modifier.Value *= DirectMultiplier;
		Modifier.Source = NAME_None;
		Modifier.WeaponType = Settings->GetPassiveBonusWeaponType(Modifier.StatId, Definition.WeaponType);
	}
}

void USurvivorWeaponComponent::RefreshPassiveModifiers(const FSurvivorOwnedPassive& Passive)
{
	const FSurvivorPassiveDefinition* Definition = FSurvivorSkillDatabase::Get().FindPassive(Passive.Id);
	if (!Stats || !Definition)
	{
		return;
	}

	TArray<FSurvivorStatModifier> Modifiers;
	GetPassiveModifiers(*Definition, Passive.Level, Modifiers);
	Stats->ReplaceModifiersFromSource(GetModifierSource(Passive.Id), Modifiers);
}

void USurvivorWeaponComponent::RefreshAuraModifiers(const FSurvivorOwnedWeapon& Weapon)
{
	const FSurvivorWeaponDefinition* Definition = FSurvivorSkillDatabase::Get().FindWeapon(Weapon.Id);
	if (!Stats || !Definition)
	{
		return;
	}

	const FSurvivorWeaponRuntimeStats RuntimeStats = ComputeWeaponStats(*Definition, Weapon.Level, false);
	TArray<FSurvivorStatModifier> Modifiers;
	GetBuffModifiers(*Definition, USurvivorWeaponSettings::Get()->AuraPotency * RuntimeStats.Power, Modifiers);
	Stats->ReplaceModifiersFromSource(GetModifierSource(Weapon.Id), Modifiers);
}

void USurvivorWeaponComponent::StartBuff(FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponDefinition& Definition, const FSurvivorWeaponRuntimeStats& RuntimeStats)
{
	// 장판이 있는 버프 (예: 자기 주변 감속 장판): 가장 가까운 적 쪽을 바라보고 깐다
	if (Definition.Fields.Num() > 0 && GetOwner())
	{
		const FVector Origin = GetOwner()->GetActorLocation();
		TArray<ASurvivorMonster*> Nearby;
		GatherMonsters(Origin, USurvivorWeaponSettings::Get()->GetMaxAcquireRange(), Nearby);
		ASurvivorMonster* FieldTarget = Nearby.Num() > 0 ? Nearby[0] : nullptr;
		PlaceFields(Definition, Weapon.Level, FieldTarget, FieldTarget ? FieldTarget->GetActorLocation() : Origin + GetOwner()->GetActorForwardVector() * 100.f);
	}

	if (!Stats)
	{
		return;
	}

	// 버프가 아직 남아 있을 때 다시 걸면 값이 같으므로 스탯 변화 없이 시간만 늘어난다
	TArray<FSurvivorStatModifier> Modifiers;
	GetBuffModifiers(Definition, USurvivorWeaponSettings::Get()->BuffPotency * RuntimeStats.Power, Modifiers);
	Stats->ReplaceModifiersFromSource(GetModifierSource(Weapon.Id), Modifiers);
	Weapon.BuffRemaining = RuntimeStats.BuffDuration;
}

void USurvivorWeaponComponent::EndBuff(FSurvivorOwnedWeapon& Weapon)
{
	Weapon.BuffRemaining = 0.f;
	if (Stats)
	{
		Stats->RemoveModifiersFromSource(GetModifierSource(Weapon.Id));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// 발동
// ---------------------------------------------------------------------------------------------------------------------

float USurvivorWeaponComponent::GetOwnerStat(FName StatId, const TMap<FName, float>* StatOverrides) const
{
	if (StatOverrides)
	{
		if (const float* Override = StatOverrides->Find(StatId))
		{
			return *Override;
		}
	}
	return GetOwnerStat(StatId);
}

float USurvivorWeaponComponent::GetOwnerStat(FName StatId) const
{
	if (Stats)
	{
		return Stats->GetStat(StatId);
	}
	const FSurvivorStatDefinition* Definition = USurvivorStatSettings::Get()->FindStat(StatId);
	return Definition ? Definition->Clamp(Definition->DefaultValue) : 0.f;
}

float USurvivorWeaponComponent::GetWeaponStat(FName StatId, FName WeaponType, const TMap<FName, float>* StatOverrides) const
{
	if (StatOverrides)
	{
		if (const float* Override = StatOverrides->Find(StatId))
		{
			return *Override;
		}
	}
	if (Stats)
	{
		return Stats->GetWeaponStat(StatId, WeaponType);
	}
	return GetOwnerStat(StatId);
}

FSurvivorWeaponRuntimeStats USurvivorWeaponComponent::ComputeWeaponStats(const FSurvivorWeaponDefinition& Definition, int32 Level, bool bIncludeOwnerStats,
	const TMap<FName, float>* StatOverrides) const
{
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const FSurvivorWeaponLevelBonus Bonus = Settings->GetAccumulatedLevelBonus(Level);

	FSurvivorWeaponRuntimeStats Result;
	Result.GradePower = Settings->GetGradePowerScale(Definition.Grade);
	Result.Power = FMath::Max(1.f + Bonus.DamagePercent, 0.f) * Result.GradePower;
	const float CooldownMultiplier = FMath::Max(1.f - Bonus.CooldownReduction, 0.2f);
	const float DataCooldownSeconds = Definition.CooldownMs / 1000.f;
	// 쿨타임 감소 스탯 (공용 패시브 등): 공격 무기·버프·회복 모두
	const float StatCooldownMultiplier = bIncludeOwnerStats
		? FMath::Clamp(1.f - GetWeaponStat(SurvivorStats::CooldownReduction(), Definition.WeaponType, StatOverrides), 0.1f, 1.f)
		: 1.f;

	switch (Definition.Kind)
	{
	case ESurvivorWeaponKind::Attack:
	{
		const float MinCooldown = FMath::Min(Settings->MinCooldown, Settings->MaxCooldown);
		Result.Cooldown = FMath::Clamp(DataCooldownSeconds * Settings->CooldownScale, MinCooldown, Settings->MaxCooldown) * CooldownMultiplier;
		if (bIncludeOwnerStats)
		{
			Result.Cooldown /= FMath::Max(1.f + GetWeaponStat(SurvivorStats::AttackSpeed(), Definition.WeaponType, StatOverrides), 0.1f);
		}
		Result.Cooldown *= StatCooldownMultiplier;

		// 발동 사거리 (적을 찾는 거리). 범위 공격 반경(AreaRadius) / 장판 크기와는 따로
		const float MinRange = FMath::Min(Settings->MinAcquireRange, Settings->MaxAcquireRange);
		Result.AcquireRange = FMath::Clamp(Definition.Range, MinRange, Settings->MaxAcquireRange) * Settings->AcquireRangeScale;

		if (Definition.AreaRange > 0.f)
		{
			const float MinRadius = FMath::Min(Settings->MinAreaRadius, Settings->MaxAreaRadius);
			const float GradeArea = Settings->GetGradeAreaScale(Definition.Grade);
			Result.AreaRadius = FMath::Clamp(Definition.AreaRange * Settings->AreaRangeScale * GradeArea, MinRadius, Settings->MaxAreaRadius) * (1.f + Bonus.AreaPercent);
			if (bIncludeOwnerStats)
			{
				// 범위 증가 스탯 (공용 패시브 등)
				Result.AreaRadius *= FMath::Max(1.f + GetWeaponStat(SurvivorStats::AreaSize(), Definition.WeaponType, StatOverrides), 0.1f);
			}
		}

		const int32 BaseCount = Definition.Shape == ESurvivorAttackShape::Projectile
			? (Definition.bMultiProjectile ? Definition.MaxTargets : 1)
			: Definition.MaxTargets;
		// + 패시브의 투사체·대상 수 (소수는 버림)
		const int32 StatExtraCount = bIncludeOwnerStats
			? FMath::FloorToInt(GetWeaponStat(SurvivorStats::ExtraCount(), Definition.WeaponType, StatOverrides) + KINDA_SMALL_NUMBER)
			: 0;
		Result.Count = FMath::Clamp(BaseCount + Bonus.ExtraCount + StatExtraCount, 1, FMath::Max(Settings->MaxTargetsLimit, 1));
		break;
	}

	case ESurvivorWeaponKind::Buff:
	case ESurvivorWeaponKind::Heal:
	{
		const float MinCooldown = FMath::Min(Settings->BuffMinCooldown, Settings->BuffMaxCooldown);
		Result.Cooldown = FMath::Clamp(DataCooldownSeconds * Settings->BuffCooldownScale, MinCooldown, Settings->BuffMaxCooldown) * CooldownMultiplier * StatCooldownMultiplier;
		Result.BuffDuration = Settings->BuffDuration * (1.f + 0.2f * Bonus.ExtraCount);
		break;
	}

	case ESurvivorWeaponKind::Aura:
		Result.Cooldown = 0.f;
		break;
	}

	Result.Cooldown = FMath::Max(Result.Cooldown, 0.1f);
	return Result;
}

bool USurvivorWeaponComponent::IsGameplayReady() const
{
	const ASurvivorCharacter* Character = Cast<ASurvivorCharacter>(GetOwner());
	if (Character && Character->IsWaitingForGround())
	{
		return false;
	}

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (const ASurvivorPlayerController* PlayerController = OwnerPawn ? Cast<ASurvivorPlayerController>(OwnerPawn->GetController()) : nullptr)
	{
		if (PlayerController->IsLoadingScreenActive())
		{
			return false;
		}
	}

	return !(Health && Health->IsDead());
}

void USurvivorWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Weapons.Num() == 0)
	{
		return;
	}

	// 버프 시간은 로딩 여부와 상관없이 흐른다
	for (FSurvivorOwnedWeapon& Weapon : Weapons)
	{
		if (Weapon.BuffRemaining > 0.f)
		{
			Weapon.BuffRemaining -= DeltaTime;
			if (Weapon.BuffRemaining <= 0.f)
			{
				EndBuff(Weapon);
			}
		}
	}

	TickTimedEffects(DeltaTime);

	if (!IsGameplayReady())
	{
		if (Health && Health->IsDead())
		{
			PendingCasts.Reset(); // 쓰러지면 시전 중이던 공격은 나가지 않는다
		}
		return;
	}

	// 시전 중인 공격 (연출 → Launch 시각에 공격)
	for (int32 CastIndex = 0; CastIndex < PendingCasts.Num();)
	{
		const float NewElapsed = FMath::Max(PendingCasts[CastIndex].Elapsed, 0.f) + DeltaTime;
		if (AdvanceCast(CastIndex, NewElapsed))
		{
			PendingCasts.RemoveAt(CastIndex);
		}
		else
		{
			++CastIndex;
		}
	}

	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	const float RetryDelay = USurvivorWeaponSettings::Get()->RetryDelay;
	for (int32 Index = 0; Index < Weapons.Num(); ++Index)
	{
		FSurvivorOwnedWeapon& Weapon = Weapons[Index];
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Weapon.Id);
		if (!Definition || Definition->Kind == ESurvivorWeaponKind::Aura)
		{
			continue;
		}

		Weapon.CooldownRemaining -= DeltaTime;
		if (Weapon.CooldownRemaining > 0.f)
		{
			continue;
		}

		// FX/사운드를 아직 불러오는 중이면 기다렸다가 다 불러오면 바로 쏜다 (연출 없는 공격이 나가지 않게)
		if (!AreWeaponAssetsLoaded(Weapon.Id))
		{
			Weapon.CooldownRemaining = 0.f;
			continue;
		}

		Weapon.CooldownRemaining = FireWeapon(Weapon, *Definition)
			? ComputeWeaponStats(*Definition, Weapon.Level, true).Cooldown
			: RetryDelay;
	}
}

bool USurvivorWeaponComponent::FireWeapon(FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponDefinition& Definition)
{
	const FSurvivorWeaponRuntimeStats RuntimeStats = ComputeWeaponStats(Definition, Weapon.Level, true);
	switch (Definition.Kind)
	{
	case ESurvivorWeaponKind::Attack:
		return FireAttack(Weapon, Definition, RuntimeStats);

	case ESurvivorWeaponKind::Buff:
		StartBuff(Weapon, Definition, RuntimeStats);
		return true;

	case ESurvivorWeaponKind::Heal:
		return FireHeal(Weapon, RuntimeStats);

	default:
		return false;
	}
}

bool USurvivorWeaponComponent::FireHeal(const FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponRuntimeStats& RuntimeStats)
{
	if (!Health || Health->IsDead())
	{
		return false;
	}

	// 체력이 가득이면 아껴 둔다 (RetryDelay 마다 다시 확인)
	const float MaxHealthValue = Health->GetMaxHealth();
	if (Health->GetHealth() >= MaxHealthValue - KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const float Ratio = (Settings->HealRatio + Settings->HealRatioPerLevel * (Weapon.Level - 1)) * RuntimeStats.Power;
	Health->Heal(MaxHealthValue * Ratio);
	return true;
}

bool USurvivorWeaponComponent::FireAttack(FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponDefinition& Definition, const FSurvivorWeaponRuntimeStats& RuntimeStats)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !GetWorld())
	{
		return false;
	}

	const FVector Origin = OwnerActor->GetActorLocation();
	const float SearchRange = Definition.Shape == ESurvivorAttackShape::AreaAtSelf ? RuntimeStats.AreaRadius : RuntimeStats.AcquireRange;

	TArray<ASurvivorMonster*> Nearby;
	GatherMonsters(Origin, SearchRange, Nearby);
	if (Nearby.Num() == 0)
	{
		return false;
	}

	// 시전 연출이 있으면 연출부터 (공격은 Launch 시각에)
	const FSurvivorCastData& CastData = Definition.CastData;
	if (USurvivorWeaponSettings::Get()->bPlayCastEffects && (CastData.HasEvents() || CastData.LaunchTime > 0.f))
	{
		StartCast(Weapon, Definition, Nearby[0]);
		return true;
	}

	return LaunchAttack(Weapon.Id, Weapon.Level, Definition, Nearby[0], Nearby[0]->GetBodyCenter(), nullptr);
}

bool USurvivorWeaponComponent::LaunchAttack(FName WeaponId, int32 Level, const FSurvivorWeaponDefinition& Definition, ASurvivorMonster* PreferredTarget,
	const FVector& FallbackTargetLocation, TArray<ASurvivorMonster*>* OutVictims, const FSurvivorLaunchOptions& Options)
{
	AActor* OwnerActor = GetOwner();
	UWorld* World = GetWorld();
	if (!OwnerActor || !World || (Health && Health->IsDead()))
	{
		return false;
	}

	const FSurvivorWeaponRuntimeStats RuntimeStats = ComputeWeaponStats(Definition, Level, true);
	const FVector Origin = OwnerActor->GetActorLocation();
	const float SearchRange = Definition.Shape == ESurvivorAttackShape::AreaAtSelf ? RuntimeStats.AreaRadius : RuntimeStats.AcquireRange;
	// 여러 번 때리는 스킬은 한 번에 1/N
	const float HitPower = RuntimeStats.Power * FMath::Max(Options.DamageScale, 0.f);
	const float FxScale = GetFxScale(Definition);

	// 넉백 방향 (여러 번 때리는 스킬은 마지막 타격에만 밀어낸다)
	auto Knockback = [&Options](const FVector& Direction)
	{
		return Options.bKnockback ? Direction : FVector::ZeroVector;
	};

	TArray<ASurvivorMonster*> Nearby;
	GatherMonsters(Origin, SearchRange, Nearby);

	// 시전하는 동안 겨눈 적이 아직 사거리 안에 살아 있으면 그 적부터
	if (IsValid(PreferredTarget) && PreferredTarget->IsAlive())
	{
		const int32 PreferredIndex = Nearby.Find(PreferredTarget);
		if (PreferredIndex > 0)
		{
			Nearby.RemoveAt(PreferredIndex);
			Nearby.Insert(PreferredTarget, 0);
		}
	}

	auto AddVictim = [OutVictims](ASurvivorMonster* Victim)
	{
		if (OutVictims)
		{
			OutVictims->Add(Victim);
		}
	};

	// 장판: 겨눈 적이 사라졌으면 마지막으로 본 자리에
	if (Definition.Fields.Num() > 0 && Options.bPlaceFields)
	{
		ASurvivorMonster* FieldTarget = Nearby.Num() > 0 ? Nearby[0] : nullptr;
		PlaceFields(Definition, Level, FieldTarget, FieldTarget ? FieldTarget->GetActorLocation() : FallbackTargetLocation);
	}

	if (!Definition.bDirectHit)
	{
		if (Nearby.Num() > 0)
		{
			AddVictim(Nearby[0]);
		}
		return Definition.Fields.Num() > 0;
	}

	if (Nearby.Num() == 0)
	{
		return false;
	}

	switch (Definition.Shape)
	{
	case ESurvivorAttackShape::Single:
	{
		const int32 NumTargets = FMath::Min(RuntimeStats.Count, Nearby.Num());
		for (int32 TargetIndex = 0; TargetIndex < NumTargets; ++TargetIndex)
		{
			ASurvivorMonster* Victim = Nearby[TargetIndex];
			AddVictim(Victim);
			DamageMonster(Victim, Definition, HitPower, TargetIndex == 0, Knockback(SurvivorKnockback::ComputeDirection(Origin, Victim)));
		}
		return true;
	}

	case ESurvivorAttackShape::AreaAtTarget:
	{
		// 피해보다 먼저 떨어진 대상 FX(운석/얼음 등)가 있으면 그 자리, 없으면 겨눈 적 위치
		const FVector Center = Options.bHasAreaCenter ? Options.AreaCenter : Nearby[0]->GetBodyCenter();
		TArray<ASurvivorMonster*> Victims;
		GatherMonsters(Center, RuntimeStats.AreaRadius, Victims);
		if (Victims.Num() == 0)
		{
			Victims.Add(Nearby[0]);
		}

		SpawnEffect(Definition.AreaFx, Center, FRotator::ZeroRotator, FxScale);
		const int32 NumTargets = FMath::Min(RuntimeStats.Count, Victims.Num());
		for (int32 TargetIndex = 0; TargetIndex < NumTargets; ++TargetIndex)
		{
			// 범위 중심에서 바깥쪽으로 (중심에 있던 적은 플레이어 반대쪽으로)
			ASurvivorMonster* Victim = Victims[TargetIndex];
			AddVictim(Victim);
			DamageMonster(Victim, Definition, HitPower, TargetIndex == 0, Knockback(SurvivorKnockback::ComputeDirection(Center, Victim, Center - Origin)));
		}
		return true;
	}

	case ESurvivorAttackShape::AreaAtSelf:
	{
		SpawnEffect(Definition.AreaFx, Origin, FRotator::ZeroRotator, FxScale);
		const int32 NumTargets = FMath::Min(RuntimeStats.Count, Nearby.Num());
		for (int32 TargetIndex = 0; TargetIndex < NumTargets; ++TargetIndex)
		{
			ASurvivorMonster* Victim = Nearby[TargetIndex];
			AddVictim(Victim);
			DamageMonster(Victim, Definition, HitPower, TargetIndex == 0, Knockback(SurvivorKnockback::ComputeDirection(Origin, Victim)));
		}
		return true;
	}

	case ESurvivorAttackShape::Projectile:
	{
		const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
		UFXSystemAsset* TrailEffect = SurvivorFxUtil::Resolve(Definition.ProjectileFx);
		const float Speed = Definition.ProjectileSpeed > 0.f
			? FMath::Max(Definition.ProjectileSpeed, Settings->MinProjectileSpeed)
			: Settings->DefaultProjectileSpeed;
		const FVector Muzzle = Origin + FVector(0.f, 0.f, 40.f);

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = OwnerActor;
		SpawnParams.Instigator = Cast<APawn>(OwnerActor);
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		for (int32 Shot = 0; Shot < RuntimeStats.Count; ++Shot)
		{
			ASurvivorMonster* ShotTarget = Nearby[Shot % Nearby.Num()];
			FVector ShotDirection = (ShotTarget->GetBodyCenter() - Muzzle).GetSafeNormal();
			if (Shot >= Nearby.Num())
			{
				// 대상보다 투사체가 많으면 첫 대상 방향으로 좌우로 번갈아 퍼뜨린다
				const int32 ExtraIndex = Shot - Nearby.Num() + 1;
				const float SpreadSign = (ExtraIndex % 2) ? 1.f : -1.f;
				const float SpreadAngle = Settings->ProjectileSpreadAngle * static_cast<float>((ExtraIndex + 1) / 2) * SpreadSign;
				ShotDirection = (Nearby[0]->GetBodyCenter() - Muzzle).GetSafeNormal().RotateAngleAxis(SpreadAngle, FVector::UpVector);
				ShotTarget = nullptr;
			}
			if (ShotDirection.IsNearlyZero())
			{
				ShotDirection = OwnerActor->GetActorForwardVector();
			}
			if (ShotTarget)
			{
				AddVictim(ShotTarget);
			}

			ASurvivorProjectile* Projectile = World->SpawnActor<ASurvivorProjectile>(ASurvivorProjectile::StaticClass(),
				Muzzle + ShotDirection * 30.f, ShotDirection.Rotation(), SpawnParams);
			if (!Projectile)
			{
				continue;
			}

			FSurvivorProjectileLaunchParams Params;
			Params.WeaponComponent = this;
			Params.WeaponId = WeaponId;
			Params.WeaponLevel = Level;
			Params.Target = ShotTarget;
			Params.Direction = ShotDirection;
			Params.Speed = Speed;
			Params.MaxDistance = FMath::Max(Settings->ProjectileMaxDistance, RuntimeStats.AcquireRange * 1.5f);
			Params.HitRadius = Settings->ProjectileHitRadius;
			Params.HomingRate = ShotTarget ? Settings->ProjectileHomingRate : 0.f;
			Params.TrailEffect = TrailEffect;
			Params.EffectScale = FxScale;
			Params.DamageScale = FMath::Max(Options.DamageScale, 0.f);
			Projectile->Launch(Params);
		}
		return true;
	}

	default:
		return false;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// 장판
// ---------------------------------------------------------------------------------------------------------------------

float USurvivorWeaponComponent::GetFieldRangeScale(const FSurvivorWeaponDefinition& Definition, int32 Level) const
{
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	// 장판 크기: 레벨 범위 보너스 × 범위 증가 스탯
	return Settings->FieldRangeScale * Settings->GetGradeAreaScale(Definition.Grade)
		* FMath::Max(1.f + Settings->GetAccumulatedLevelBonus(FMath::Max(Level, 1)).AreaPercent, 0.1f)
		* FMath::Max(1.f + GetWeaponStat(SurvivorStats::AreaSize(), Definition.WeaponType), 0.1f);
}

float USurvivorWeaponComponent::GetFxScale(const FSurvivorWeaponDefinition& Definition)
{
	// 데이터에 FX 크기가 따로 있으면 그것 (손으로 붙인 연출: 등급 배율 없이 원래 크기)
	return Definition.FxScale > 0.f ? Definition.FxScale : USurvivorWeaponSettings::Get()->GetGradeFxScale(Definition.Grade);
}

void USurvivorWeaponComponent::PlaceFields(const FSurvivorWeaponDefinition& Definition, int32 Level, ASurvivorMonster* Target, const FVector& TargetLocation)
{
	AActor* OwnerActor = GetOwner();
	UWorld* World = GetWorld();
	if (!OwnerActor || !World || Definition.Fields.Num() == 0)
	{
		return;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const FVector OwnerFeet = GetOwnerFeetLocation();

	// 장판 방향 = 시전자 → 대상 (대상이 없으면 바라보는 방향)
	const FVector ToTarget = (TargetLocation - OwnerFeet).GetSafeNormal2D();
	const float BaseYaw = ToTarget.IsNearlyZero() ? OwnerActor->GetActorRotation().Yaw : ToTarget.Rotation().Yaw;

	// 대상 장판은 대상 발밑 (몬스터가 없으면 그 자리 아래 지형)
	FVector TargetFeet = TargetLocation;
	if (IsValid(Target))
	{
		TargetFeet.Z -= Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	else
	{
		TargetFeet = ProjectToGround(TargetLocation, OwnerFeet.Z);
	}

	FSurvivorSkillFieldParams Params;
	Params.WeaponComponent = this;
	Params.WeaponId = Definition.Id;
	Params.Power = ComputeWeaponStats(Definition, Level, true).Power;
	Params.RangeScale = GetFieldRangeScale(Definition, Level);
	Params.DurationScale = Settings->FieldDurationScale;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = OwnerActor;
	SpawnParams.Instigator = Cast<APawn>(OwnerActor);
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (const FSurvivorSkillFieldData& Field : Definition.Fields)
	{
		// 위치 = 기준 위치 + (방향 + OffsetAngle) × OffsetDistance
		FVector Center = Field.AtTarget ? TargetFeet : OwnerFeet;
		if (!FMath::IsNearlyZero(Field.OffsetDistance))
		{
			Center += FRotator(0.f, BaseYaw + Field.OffsetAngle, 0.f).Vector() * Field.OffsetDistance * Params.RangeScale;
		}

		ASurvivorSkillField* FieldActor = World->SpawnActor<ASurvivorSkillField>(ASurvivorSkillField::StaticClass(), Center, FRotator(0.f, BaseYaw, 0.f), SpawnParams);
		if (FieldActor)
		{
			FieldActor->Init(Field, Params);
		}
	}
}

void USurvivorWeaponComponent::ApplyFieldDamage(const FSurvivorWeaponDefinition& Definition, float Power, float Permil, ASurvivorMonster* Monster,
	const FSoftObjectPath& HitFx)
{
	// 쓰러진 뒤에는 장판도 피해/처치/경험치를 주지 않는다 (결과 화면 수치 고정)
	if (!IsValid(Monster) || !Monster->IsAlive() || (Health && Health->IsDead()))
	{
		return;
	}

	bool bCritical = false;
	const float Damage = RollFromBaseDamage(ComputeScaledDamage(Definition, Permil, 0.f, Power), Definition.WeaponType, bCritical);
	const FVector HitLocation = Monster->GetBodyCenter();
	const float NumberHeight = Monster->GetBodyHalfHeight();

	const float AppliedDamage = Monster->ApplyWeaponDamage(Damage, GetOwner());
	TotalDamageDealt += AppliedDamage;
	RecordWeaponDamage(Definition.Id, AppliedDamage);
	if (!Monster->IsAlive())
	{
		++KillCount;
	}

	SpawnEffect(HitFx, HitLocation, FRotator::ZeroRotator, GetFxScale(Definition));
	OnDamageDealt.Broadcast(HitLocation + FVector(0.f, 0.f, NumberHeight), Damage, bCritical);
}

FVector USurvivorWeaponComponent::ProjectToGround(const FVector& Location, float FallbackZ) const
{
	UWorld* World = GetWorld();
	if (World)
	{
		FHitResult Hit;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SurvivorFieldGround), false, GetOwner());
		const FVector Start = Location + FVector(0.f, 0.f, 100.f);
		const FVector End = Location - FVector(0.f, 0.f, 800.f);
		if (World->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams))
		{
			return Hit.ImpactPoint;
		}
	}
	return FVector(Location.X, Location.Y, FallbackZ);
}

// ---------------------------------------------------------------------------------------------------------------------
// 시전 연출 (데이터의 Cast 시각표)
// ---------------------------------------------------------------------------------------------------------------------

FVector USurvivorWeaponComponent::GetOwnerFeetLocation() const
{
	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return FVector::ZeroVector;
	}

	FVector Feet = OwnerActor->GetActorLocation();
	if (const ACharacter* Character = Cast<ACharacter>(OwnerActor))
	{
		Feet.Z -= Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	return Feet;
}

FTransform USurvivorWeaponComponent::GetCastFrame(float AimYaw) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	const float MeshScale = Mesh ? FMath::Abs(Mesh->GetComponentScale().Z) : 1.f;

	// 시전 FX 좌표계: 발밑, 겨눈 방향 × 메시 회전(Yaw -90) × 메시 스케일.
	// 캐릭터는 이동 방향을 보므로 몸 방향 대신 겨눈 방향을 쓴다
	return FTransform(FRotator(0.f, AimYaw - 90.f, 0.f), GetOwnerFeetLocation(), FVector(MeshScale));
}

void USurvivorWeaponComponent::StartCast(const FSurvivorOwnedWeapon& Weapon, const FSurvivorWeaponDefinition& Definition, ASurvivorMonster* Target)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const float FirstHitTime = Definition.HitTimes.Num() > 0 ? Definition.HitTimes[0] : Definition.CastData.LaunchTime;

	FSurvivorPendingCast& Pending = PendingCasts.AddDefaulted_GetRef();
	Pending.WeaponId = Weapon.Id;
	Pending.Level = Weapon.Level;
	// 첫 피해가 너무 늦게 나가면 시각표 전체를 줄인다
	Pending.TimeScale = FirstHitTime > Settings->MaxCastDelay && FirstHitTime > KINDA_SMALL_NUMBER ? Settings->MaxCastDelay / FirstHitTime : 1.f;
	Pending.Target = Target;
	Pending.TargetLocation = IsValid(Target) ? Target->GetActorLocation() : OwnerActor->GetActorLocation();

	const FVector ToTarget = (Pending.TargetLocation - OwnerActor->GetActorLocation()).GetSafeNormal2D();
	Pending.AimYaw = ToTarget.IsNearlyZero() ? OwnerActor->GetActorRotation().Yaw : ToTarget.Rotation().Yaw;

	// 0 초 연출 (Launch 가 0 초면 공격까지)
	const int32 CastIndex = PendingCasts.Num() - 1;
	if (AdvanceCast(CastIndex, 0.f))
	{
		PendingCasts.RemoveAt(CastIndex);
	}
}

bool USurvivorWeaponComponent::AdvanceCast(int32 CastIndex, float NewElapsed)
{
	if (!PendingCasts.IsValidIndex(CastIndex))
	{
		return true;
	}

	const FSurvivorWeaponDefinition* Definition = FSurvivorSkillDatabase::Get().FindWeapon(PendingCasts[CastIndex].WeaponId);
	if (!Definition)
	{
		return true;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const FSurvivorCastData& CastData = Definition->CastData;
	const float FxScale = GetFxScale(*Definition);

	// 피해 시각: 보통 하나 (Launch, 대상 FX 가 더 늦으면 그 시각). 여럿이면 나눠서 때린다
	TArray<float> HitTimes = Definition->HitTimes;
	if (HitTimes.Num() == 0)
	{
		HitTimes.Add(CastData.LaunchTime);
	}
	const int32 NumHits = HitTimes.Num();
	const float FirstHitTime = HitTimes[0];

	// 공격하는 동안 배열이 바뀌어도 되게 값으로 들고 있는다
	const float PreviousElapsed = PendingCasts[CastIndex].Elapsed;
	const float TimeScale = PendingCasts[CastIndex].TimeScale;
	const float AimYaw = PendingCasts[CastIndex].AimYaw;
	PendingCasts[CastIndex].Elapsed = NewElapsed;

	auto IsDue = [PreviousElapsed, NewElapsed, TimeScale](float Time)
	{
		const float ScaledTime = Time * TimeScale;
		return ScaledTime > PreviousElapsed && ScaledTime <= NewElapsed;
	};

	for (const FSurvivorCastFx& Fx : CastData.Fx)
	{
		if (IsDue(Fx.Time))
		{
			SpawnCastFx(Fx, AimYaw, TimeScale, FxScale);
		}
	}
	for (const FSurvivorCastSound& Sound : CastData.Sounds)
	{
		if (IsDue(Sound.Time))
		{
			PlayCastSound(Sound.SoundPath);
		}
	}

	// 투사체 무기의 대상 FX 는 시각표가 아니라 투사체가 맞은 곳에 나온다 (HandleProjectileImpact)
	const bool bTargetFxOnTimeline = !Definition->IsTargetFxAtImpact();

	// 대상 FX 를 띄울 적: 피해 뒤면 맞은 적들, 피해 전(또는 아무도 안 맞았으면) 겨눈 적
	auto GatherFxTargets = [this, CastIndex](bool bUseVictims, TArray<ASurvivorMonster*>& OutTargets)
	{
		const FSurvivorPendingCast& Pending = PendingCasts[CastIndex];
		if (bUseVictims)
		{
			for (const TWeakObjectPtr<ASurvivorMonster>& Victim : Pending.Victims)
			{
				if (Victim.IsValid())
				{
					OutTargets.AddUnique(Victim.Get());
				}
			}
		}
		if (OutTargets.Num() == 0 && Pending.Target.IsValid())
		{
			OutTargets.Add(Pending.Target.Get());
		}
	};
	auto SpawnTargetFxList = [this, &Settings, FxScale](const FSurvivorTargetFx& TargetFx, const TArray<ASurvivorMonster*>& FxTargets)
	{
		const int32 NumTargets = TargetFx.AllTargets ? FMath::Min(FxTargets.Num(), FMath::Max(Settings->MaxTargetEffects, 1)) : FMath::Min(FxTargets.Num(), 1);
		for (int32 TargetIndex = 0; TargetIndex < NumTargets; ++TargetIndex)
		{
			SpawnTargetFx(TargetFx, FxTargets[TargetIndex], FxScale);
		}
		if (NumTargets > 0)
		{
			PlayTargetFxSound(TargetFx, FxTargets[0]->GetBodyCenter());
		}
	};

	// 1) 피해보다 먼저 나오는 대상 FX (떨어지는 운석/얼음, 마법진 등): 겨눈 적 자리에.
	//    처음 것의 자리를 기억해 두고 범위 공격(적 위치)은 그 자리를 때린다 (연출이 떨어진 곳 = 피해 범위)
	if (bTargetFxOnTimeline)
	{
		for (const FSurvivorTargetFx& TargetFx : CastData.TargetFx)
		{
			if (TargetFx.Time >= FirstHitTime || !IsDue(TargetFx.Time))
			{
				continue;
			}
			TArray<ASurvivorMonster*> FxTargets;
			GatherFxTargets(false, FxTargets);
			SpawnTargetFxList(TargetFx, FxTargets);

			FSurvivorPendingCast& Pending = PendingCasts[CastIndex];
			if (!Pending.bHasImpactLocation)
			{
				Pending.bHasImpactLocation = true;
				Pending.ImpactLocation = FxTargets.Num() > 0 ? FxTargets[0]->GetBodyCenter() : Pending.TargetLocation;
			}
		}
	}

	// 2) 피해 (시각마다 1/N, 장판은 처음에만, 넉백은 마지막에만)
	while (PendingCasts[CastIndex].HitsDone < NumHits && HitTimes[PendingCasts[CastIndex].HitsDone] * TimeScale <= NewElapsed)
	{
		const int32 HitIndex = PendingCasts[CastIndex].HitsDone++;
		const FName WeaponId = PendingCasts[CastIndex].WeaponId;
		const int32 Level = PendingCasts[CastIndex].Level;
		ASurvivorMonster* Target = PendingCasts[CastIndex].Target.Get();
		const FVector TargetLocation = IsValid(Target) ? Target->GetBodyCenter() : PendingCasts[CastIndex].TargetLocation;

		FSurvivorLaunchOptions Options;
		Options.DamageScale = 1.f / static_cast<float>(NumHits);
		Options.bKnockback = HitIndex == NumHits - 1;
		Options.bPlaceFields = HitIndex == 0;
		Options.bHasAreaCenter = PendingCasts[CastIndex].bHasImpactLocation;
		Options.AreaCenter = PendingCasts[CastIndex].ImpactLocation;

		TArray<ASurvivorMonster*> Victims;
		LaunchAttack(WeaponId, Level, *Definition, Target, TargetLocation, &Victims, Options);

		FSurvivorPendingCast& Pending = PendingCasts[CastIndex];
		for (ASurvivorMonster* Victim : Victims)
		{
			Pending.Victims.AddUnique(Victim);
		}
	}

	// 3) 피해와 같이 / 뒤에 나오는 대상 FX: 맞은 적들에게
	if (bTargetFxOnTimeline)
	{
		for (const FSurvivorTargetFx& TargetFx : CastData.TargetFx)
		{
			if (TargetFx.Time < FirstHitTime || !IsDue(TargetFx.Time))
			{
				continue;
			}
			TArray<ASurvivorMonster*> FxTargets;
			GatherFxTargets(true, FxTargets);
			SpawnTargetFxList(TargetFx, FxTargets);
		}
	}

	const float EndTime = FMath::Max(CastData.GetEndTime(), HitTimes.Last());
	return PendingCasts[CastIndex].HitsDone >= NumHits && NewElapsed >= EndTime * TimeScale;
}

void USurvivorWeaponComponent::TickTimedEffects(float DeltaTime)
{
	for (int32 Index = TimedEffects.Num() - 1; Index >= 0; --Index)
	{
		FSurvivorTimedEffect& Effect = TimedEffects[Index];
		Effect.Remaining -= DeltaTime;
		if (Effect.Remaining > 0.f && Effect.Component.IsValid())
		{
			continue;
		}

		if (UFXSystemComponent* Component = Effect.Component.Get())
		{
			Component->Deactivate();
		}
		TimedEffects.RemoveAtSwap(Index);
	}
}

void USurvivorWeaponComponent::SpawnCastFx(const FSurvivorCastFx& Fx, float AimYaw, float TimeScale, float FxScale)
{
	using namespace SurvivorWeaponPrivate;

	UFXSystemAsset* System = SurvivorFxUtil::Resolve(Fx.FxPath);
	AActor* OwnerActor = GetOwner();
	if (!System || !OwnerActor)
	{
		return;
	}

	// 반복 FX 는 재생하지 않는다 (Duration 이 있는 FX 는 그 뒤 끈다)
	const bool bTimed = Fx.Duration > 0.f;
	if (!bTimed && SurvivorFxUtil::IsLooping(System))
	{
		return;
	}

	const ACharacter* Character = Cast<ACharacter>(OwnerActor);
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	const FTransform Frame = GetCastFrame(AimYaw);
	const FVector MeshScale = Fx.AbsoluteScale ? FVector::OneVector : Frame.GetScale3D();
	const bool bPooled = !bTimed;
	const FName SocketName = Fx.Socket.IsEmpty() ? NAME_None : FName(*Fx.Socket);

	UFXSystemComponent* Component = nullptr;
	bool bSocketAttached = false;
	if (!SocketName.IsNone() && Mesh && Mesh->DoesSocketExist(SocketName))
	{
		if (Fx.Attached)
		{
			Component = SurvivorFxUtil::SpawnAttached(System, Mesh, SocketName, Fx.Location, Fx.Rotation, FVector(1.f),
				EAttachLocation::KeepRelativeOffset, true, false, bPooled);
			bSocketAttached = true;
			if (Component)
			{
				Component->SetUsingAbsoluteRotation(Fx.AbsoluteRotation);
			}
		}
		else
		{
			const FTransform SocketTransform = Mesh->GetSocketTransform(SocketName);
			Component = SurvivorFxUtil::SpawnAtLocation(this, System, SocketTransform.TransformPosition(Fx.Location),
				(SocketTransform.GetRotation() * Fx.Rotation.Quaternion()).Rotator(), FVector(1.f), true, false, bPooled);
		}
	}
	else
	{
		// 발밑 기준 (기본)
		const FVector Location = Frame.TransformPosition(Fx.Location);
		const FRotator Rotation = (Frame.GetRotation() * Fx.Rotation.Quaternion()).Rotator();
		if (Fx.Attached && OwnerActor->GetRootComponent())
		{
			Component = SurvivorFxUtil::SpawnAttached(System, OwnerActor->GetRootComponent(), NAME_None, Location, Rotation, FVector(1.f),
				EAttachLocation::KeepWorldPosition, true, false, bPooled);
			if (Component)
			{
				// 풀에서 꺼낸 컴포넌트일 수 있으므로 플래그를 정한 다음 월드 위치/방향을 다시 맞춘다.
				// AbsoluteRotation: 플레이어를 따라 움직이지만 플레이어가 돌아도 처음 방향 그대로
				Component->SetUsingAbsoluteRotation(Fx.AbsoluteRotation);
				Component->SetUsingAbsoluteScale(Fx.AbsoluteScale);
				Component->SetWorldLocationAndRotation(Location, Rotation);
			}
		}
		else
		{
			Component = SurvivorFxUtil::SpawnAtLocation(this, System, Location, Rotation, FVector(1.f), true, false, bPooled);
		}
	}

	if (!Component)
	{
		return;
	}

	// 등급 FX 배율 (Grades[].FxScale): 위치는 그대로 두고 크기만. 스프라이트 파라미터는 그 파라미터가 있는 나이아가라 FX 에만
	if (UNiagaraComponent* NiagaraComponent = Cast<UNiagaraComponent>(Component))
	{
		NiagaraComponent->SetVariableFloat(SpriteRotationParam, Fx.SpriteRotation);
		NiagaraComponent->SetVariableVec2(SpriteSizeParam, Fx.SpriteSize * FVector2D(MeshScale.X, MeshScale.Y) * FxScale);
	}
	Component->SetRelativeScale3D((bSocketAttached ? Fx.Scale : Fx.Scale * MeshScale) * FxScale);
	SurvivorFxUtil::ApplyParams(Component, Fx.Params);
	Component->Activate();

	if (bTimed)
	{
		FSurvivorTimedEffect& Timed = TimedEffects.AddDefaulted_GetRef();
		Timed.Component = Component;
		Timed.Remaining = Fx.Duration * TimeScale;
	}
}

void USurvivorWeaponComponent::SpawnTargetFx(const FSurvivorTargetFx& Fx, ASurvivorMonster* Target, float FxScale)
{
	if (!IsValid(Target))
	{
		return;
	}

	FVector TargetFeet = Target->GetActorLocation();
	TargetFeet.Z -= Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	SpawnTargetFxAt(Fx, TargetFeet, Target->GetActorRotation().Yaw, FxScale);
}

void USurvivorWeaponComponent::SpawnTargetFxAt(const FSurvivorTargetFx& Fx, const FVector& Feet, float Yaw, float FxScale)
{
	UFXSystemAsset* System = SurvivorFxUtil::Resolve(Fx.FxPath);
	AActor* OwnerActor = GetOwner();
	if (!System || !OwnerActor || SurvivorFxUtil::IsLooping(System))
	{
		return;
	}

	const FRotator TargetRotation(0.f, Yaw, 0.f);
	FRotator OffsetRotation = Fx.Rotation;
	if (Fx.RotateTo)
	{
		// RotateTo: 대상 기준으로 시전자 쪽을 보게 더한다
		const FVector ToCaster = (OwnerActor->GetActorLocation() - Feet).GetSafeNormal2D();
		OffsetRotation += TargetRotation.UnrotateVector(ToCaster).ToOrientationRotator();
	}

	const FTransform SpawnTransform = FTransform(OffsetRotation, Fx.Location) * FTransform(TargetRotation, Feet);
	UFXSystemComponent* Component = SurvivorFxUtil::SpawnAtLocation(this, System, SpawnTransform.GetLocation(), SpawnTransform.Rotator(),
		Fx.Scale * FxScale, true, false, true);
	if (Component)
	{
		SurvivorFxUtil::ApplyParams(Component, Fx.Params);
		Component->Activate();
	}
}

void USurvivorWeaponComponent::PlayTargetFxSound(const FSurvivorTargetFx& Fx, const FVector& Location)
{
	if (USoundBase* Sound = Cast<USoundBase>(Fx.SoundPath.ResolveObject()))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, USurvivorWeaponSettings::Get()->CastSoundVolume);
	}
}

void USurvivorWeaponComponent::PlayCastSound(const FSoftObjectPath& SoundPath)
{
	USoundBase* Sound = Cast<USoundBase>(SoundPath.ResolveObject());
	AActor* OwnerActor = GetOwner();
	if (!Sound || !OwnerActor || !OwnerActor->GetRootComponent())
	{
		return;
	}

	UGameplayStatics::SpawnSoundAttached(Sound, OwnerActor->GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
		true, USurvivorWeaponSettings::Get()->CastSoundVolume);
}

void USurvivorWeaponComponent::HandleProjectileImpact(FName WeaponId, int32 WeaponLevel, ASurvivorMonster* HitMonster, const FVector& ImpactLocation,
	const FVector& ProjectileDirection, float DamageScale)
{
	const FSurvivorWeaponDefinition* Definition = FSurvivorSkillDatabase::Get().FindWeapon(WeaponId);
	if (!Definition)
	{
		return;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const FSurvivorWeaponRuntimeStats RuntimeStats = ComputeWeaponStats(*Definition, WeaponLevel, true);
	const float HitPower = RuntimeStats.Power * FMath::Max(DamageScale, 0.f);
	const float FxScale = GetFxScale(*Definition);
	const float ImpactYaw = ProjectileDirection.IsNearlyZero() ? 0.f : ProjectileDirection.Rotation().Yaw;

	// 무기의 대상 FX (예: 수류탄 폭발): 맞은 곳에서 피해와 같은 순간에.
	// 모든 대상(AllTargets)이면 맞은 적마다, 아니면 맞은 자리 (발밑 지형) 하나
	auto SpawnImpactTargetFx = [&](const TArray<ASurvivorMonster*>& Victims)
	{
		if (!Definition->IsTargetFxAtImpact())
		{
			return;
		}
		for (const FSurvivorTargetFx& TargetFx : Definition->CastData.TargetFx)
		{
			if (TargetFx.AllTargets && Victims.Num() > 0)
			{
				const int32 NumEffects = FMath::Min(Victims.Num(), FMath::Max(Settings->MaxTargetEffects, 1));
				for (int32 Index = 0; Index < NumEffects; ++Index)
				{
					SpawnTargetFx(TargetFx, Victims[Index], FxScale);
				}
			}
			else if (IsValid(HitMonster) && Definition->AreaRange <= 0.f)
			{
				SpawnTargetFx(TargetFx, HitMonster, FxScale);
			}
			else
			{
				SpawnTargetFxAt(TargetFx, ProjectToGround(ImpactLocation, ImpactLocation.Z), ImpactYaw, FxScale);
			}
			PlayTargetFxSound(TargetFx, ImpactLocation);
		}
	};

	if (Definition->AreaRange > 0.f && RuntimeStats.AreaRadius > 0.f)
	{
		// 폭발: 맞은 지점 주변
		SpawnEffect(Definition->AreaFx, ImpactLocation, FRotator::ZeroRotator, FxScale);
		TArray<ASurvivorMonster*> Victims;
		GatherMonsters(ImpactLocation, RuntimeStats.AreaRadius, Victims);
		if (Victims.Num() == 0 && HitMonster && HitMonster->IsAlive())
		{
			Victims.Add(HitMonster);
		}

		const int32 NumTargets = FMath::Min(Victims.Num(), FMath::Max(Settings->MaxTargetsLimit, 1));
		Victims.SetNum(NumTargets);
		SpawnImpactTargetFx(Victims);
		for (int32 TargetIndex = 0; TargetIndex < NumTargets; ++TargetIndex)
		{
			// 폭발 지점에서 바깥쪽으로 (맞은 적은 투사체 진행 방향으로)
			ASurvivorMonster* Victim = Victims[TargetIndex];
			DamageMonster(Victim, *Definition, HitPower, TargetIndex == 0, SurvivorKnockback::ComputeDirection(ImpactLocation, Victim, ProjectileDirection));
		}
		if (NumTargets == 0)
		{
			SpawnEffect(Definition->HitFx, ImpactLocation, FRotator::ZeroRotator, FxScale);
		}
		return;
	}

	if (HitMonster && HitMonster->IsAlive())
	{
		TArray<ASurvivorMonster*> Victims;
		Victims.Add(HitMonster);
		SpawnImpactTargetFx(Victims);
		DamageMonster(HitMonster, *Definition, HitPower, true, ProjectileDirection.GetSafeNormal2D());
	}
	else
	{
		SpawnImpactTargetFx(TArray<ASurvivorMonster*>());
		SpawnEffect(Definition->HitFx, ImpactLocation, FRotator::ZeroRotator, FxScale); // 땅/벽에 맞음
	}
}

void USurvivorWeaponComponent::GatherMonsters(const FVector& Origin, float Range, TArray<ASurvivorMonster*>& OutMonsters) const
{
	OutMonsters.Reset();
	UWorld* World = GetWorld();
	if (!World || Range <= 0.f)
	{
		return;
	}

	// 수평 거리(몬스터 충돌체 가장자리까지)로 고르고, 높이 차이(몸 가운데 기준)는 언덕/계단 정도만 허용
	const float MaxHeightDifference = FMath::Max(Range, 300.f);

	TArray<TPair<float, ASurvivorMonster*>> Found;
	for (TActorIterator<ASurvivorMonster> It(World); It; ++It)
	{
		ASurvivorMonster* Monster = *It;
		if (!IsValid(Monster) || !Monster->IsAlive())
		{
			continue;
		}

		const FVector Delta = Monster->GetBodyCenter() - Origin;
		const float EdgeDistance = FMath::Max(Delta.Size2D() - Monster->GetCapsuleComponent()->GetScaledCapsuleRadius(), 0.f);
		if (EdgeDistance <= Range && FMath::Abs(Delta.Z) <= MaxHeightDifference)
		{
			Found.Emplace(EdgeDistance, Monster);
		}
	}

	Found.Sort([](const TPair<float, ASurvivorMonster*>& A, const TPair<float, ASurvivorMonster*>& B)
	{
		return A.Key < B.Key;
	});

	OutMonsters.Reserve(Found.Num());
	for (const TPair<float, ASurvivorMonster*>& Entry : Found)
	{
		OutMonsters.Add(Entry.Value);
	}
}

float USurvivorWeaponComponent::ComputeBaseDamage(const FSurvivorWeaponDefinition& Definition, float Power, const TMap<FName, float>* StatOverrides) const
{
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const float Permil = Definition.DamagePermil > 0.f ? Definition.DamagePermil : Settings->DefaultDamagePermil;
	return ComputeScaledDamage(Definition, Permil, Definition.DamageAdd * Settings->FlatDamageScale, Power, StatOverrides);
}

float USurvivorWeaponComponent::ComputeScaledDamage(const FSurvivorWeaponDefinition& Definition, float Permil, float FlatDamage, float Power,
	const TMap<FName, float>* StatOverrides) const
{
	// 공격력 / 피해 증가는 이 무기 계열 기준 (캐릭터 전체 + 같은 계열 패시브 보너스)
	const FName WeaponType = Definition.WeaponType;
	const float BaseDamage = GetWeaponStat(SurvivorStats::Attack(), WeaponType, StatOverrides) * Permil / 1000.f + FlatDamage;
	const float Bonus = GetWeaponStat(SurvivorStats::DamageBonus(), WeaponType, StatOverrides)
		+ GetWeaponStat(SurvivorStats::WeaponDamage(WeaponType), WeaponType, StatOverrides);
	return BaseDamage * Power * FMath::Max(1.f + Bonus, 0.1f);
}

FSurvivorWeaponNumbers USurvivorWeaponComponent::ComputeWeaponNumbers(const FSurvivorWeaponDefinition& Definition, int32 Level, const TMap<FName, float>* StatOverrides) const
{
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	FSurvivorWeaponNumbers Numbers;
	Numbers.Runtime = ComputeWeaponStats(Definition, FMath::Max(Level, 1), true, StatOverrides);
	const float Power = Numbers.Runtime.Power;

	// 장판 (첫 번째 장판 기준, ASurvivorSkillField 와 같은 식)
	if (Definition.Fields.Num() > 0)
	{
		const FSurvivorSkillFieldData& Field = Definition.Fields[0];
		Numbers.FieldRangeScale = GetFieldRangeScale(Definition, Level);
		Numbers.FieldTickInterval = FMath::Max(Field.TickMs / 1000.f, 0.1f);
		Numbers.FieldDuration = FMath::Max(Field.LifeTimeMs / 1000.f * Settings->FieldDurationScale, 0.1f);
		if (Field.TickDamagePermil > 0)
		{
			Numbers.FieldTickDamage = FMath::Max(ComputeScaledDamage(Definition, Field.TickDamagePermil * Settings->FieldDamageScale, 0.f, Power, StatOverrides), 1.f);
		}
	}

	switch (Definition.Kind)
	{
	case ESurvivorWeaponKind::Attack:
	{
		// RollDamage 와 같은 식 (치명타/흔들림 전, 최소 1). 장판만 까는 무기는 바로 맞히는 피해가 없다
		Numbers.CritChance = FMath::Clamp(GetWeaponStat(SurvivorStats::CritChance(), Definition.WeaponType, StatOverrides), 0.f, 1.f);
		const float CritMultiplier = 1.f + FMath::Max(GetWeaponStat(SurvivorStats::CritDamage(), Definition.WeaponType, StatOverrides), 0.f);
		const float AverageMultiplier = FMath::Lerp(1.f, CritMultiplier, Numbers.CritChance);
		const float Cooldown = FMath::Max(Numbers.Runtime.Cooldown, 0.1f);
		if (Definition.bDirectHit)
		{
			Numbers.Damage = FMath::Max(ComputeBaseDamage(Definition, Power, StatOverrides), 1.f);
			Numbers.CritHitDamage = Numbers.Damage * CritMultiplier;
			Numbers.DamagePerSecond = Numbers.Damage * AverageMultiplier / Cooldown;
			Numbers.Knockback = SurvivorKnockback::ApplyPower(Settings->GetWeaponKnockback(Definition),
				GetWeaponStat(SurvivorStats::KnockbackPower(), Definition.WeaponType, StatOverrides));
		}
		if (Definition.Fields.Num() > 0)
		{
			// 장판 위에 계속 있는 대상 하나 기준
			const float NumTicks = Numbers.FieldTickInterval > 0.f ? FMath::FloorToFloat(Numbers.FieldDuration / Numbers.FieldTickInterval + 0.001f) : 0.f;
			Numbers.DamagePerSecond += Numbers.FieldTickDamage * AverageMultiplier * NumTicks / Cooldown;
			if (!Definition.bDirectHit)
			{
				Numbers.CritHitDamage = Numbers.FieldTickDamage * CritMultiplier;
			}
		}
		break;
	}

	case ESurvivorWeaponKind::Buff:
		GetBuffModifiers(Definition, Settings->BuffPotency * Power, Numbers.Modifiers);
		break;

	case ESurvivorWeaponKind::Aura:
		GetBuffModifiers(Definition, Settings->AuraPotency * Power, Numbers.Modifiers);
		break;

	case ESurvivorWeaponKind::Heal:
	{
		// FireHeal 과 같은 식
		const float MaxHealthValue = (Health && !StatOverrides) ? Health->GetMaxHealth() : GetOwnerStat(SurvivorStats::MaxHealth(), StatOverrides);
		Numbers.HealAmount = MaxHealthValue * (Settings->HealRatio + Settings->HealRatioPerLevel * (FMath::Max(Level, 1) - 1)) * Power;
		break;
	}
	}
	return Numbers;
}

float USurvivorWeaponComponent::RollDamage(const FSurvivorWeaponDefinition& Definition, float Power, bool& bOutCritical) const
{
	return RollFromBaseDamage(ComputeBaseDamage(Definition, Power), Definition.WeaponType, bOutCritical);
}

float USurvivorWeaponComponent::RollFromBaseDamage(float BaseDamage, FName WeaponType, bool& bOutCritical) const
{
	float Damage = BaseDamage;

	bOutCritical = FMath::FRand() < GetWeaponStat(SurvivorStats::CritChance(), WeaponType);
	if (bOutCritical)
	{
		Damage *= 1.f + FMath::Max(GetWeaponStat(SurvivorStats::CritDamage(), WeaponType), 0.f);
	}

	// ±10% 흔들림
	Damage *= FMath::FRandRange(0.9f, 1.1f);
	return FMath::Max(Damage, 1.f);
}

float USurvivorWeaponComponent::GetWeaponKnockback(const FSurvivorWeaponDefinition& Definition) const
{
	return SurvivorKnockback::ApplyPower(USurvivorWeaponSettings::Get()->GetWeaponKnockback(Definition),
		GetWeaponStat(SurvivorStats::KnockbackPower(), Definition.WeaponType));
}

void USurvivorWeaponComponent::DamageMonster(ASurvivorMonster* Monster, const FSurvivorWeaponDefinition& Definition, float Power, bool bPlayHitSound,
	const FVector& KnockbackDirection)
{
	// 쓰러진 뒤 날아가던 투사체는 피해/처치/경험치를 주지 않는다 (결과 화면 수치 고정)
	if (!IsValid(Monster) || !Monster->IsAlive() || (Health && Health->IsDead()))
	{
		return;
	}

	bool bCritical = false;
	const float Damage = RollDamage(Definition, Power, bCritical);
	const FVector HitLocation = Monster->GetBodyCenter();
	const float NumberHeight = Monster->GetBodyHalfHeight();

	const float AppliedDamage = Monster->ApplyWeaponDamage(Damage, GetOwner());
	TotalDamageDealt += AppliedDamage;
	RecordWeaponDamage(Definition.Id, AppliedDamage);
	if (!Monster->IsAlive())
	{
		++KillCount;
	}
	else if (!KnockbackDirection.IsNearlyZero())
	{
		// 살아남으면 밀려난다 (몬스터의 넉백 저항은 몬스터 쪽에서 적용. 여러 번 때리는 스킬은 마지막 타격에만)
		Monster->ApplyKnockback(KnockbackDirection, GetWeaponKnockback(Definition));
	}

	SpawnEffect(Definition.HitFx, HitLocation, FRotator::ZeroRotator, GetFxScale(Definition));
	if (bPlayHitSound)
	{
		PlayHitSound(Definition, HitLocation);
	}
	OnDamageDealt.Broadcast(HitLocation + FVector(0.f, 0.f, NumberHeight), Damage, bCritical);
}

void USurvivorWeaponComponent::RecordWeaponDamage(FName WeaponId, float AppliedDamage)
{
	const UWorld* World = GetWorld();
	if (!World || AppliedDamage <= 0.f)
	{
		return;
	}
	DamageHistories.FindOrAdd(WeaponId).Add(FMath::Max(FMath::FloorToInt(World->GetTimeSeconds()), 0), AppliedDamage);
}

void USurvivorWeaponComponent::PlayHitSound(const FSurvivorWeaponDefinition& Definition, const FVector& Location)
{
	USoundBase* Sound = Cast<USoundBase>(Definition.HitSound.ResolveObject());
	UWorld* World = GetWorld();
	if (!Sound || !World)
	{
		return;
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	const float Now = World->GetTimeSeconds();
	if (const float* LastTime = LastHitSoundTimes.Find(Definition.Id))
	{
		if (Now - *LastTime < Settings->MinHitSoundInterval)
		{
			return;
		}
	}
	LastHitSoundTimes.Add(Definition.Id, Now);

	UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, Settings->HitSoundVolume);
}

void USurvivorWeaponComponent::SpawnEffect(const FSoftObjectPath& EffectPath, const FVector& Location, const FRotator& Rotation, float Scale) const
{
	if (!EffectPath.IsValid())
	{
		return;
	}

	// 무기를 얻을 때 비동기로 불러 두므로 (다 불러오기 전에는 쏘지 않는다) 여기서는 이미 메모리에 있는 것만 쓴다
	SurvivorFxUtil::SpawnAtLocation(this, SurvivorFxUtil::Resolve(EffectPath), Location, Rotation, FVector(Scale), true, true, true);
}

void USurvivorWeaponComponent::LogInventory() const
{
	const FSurvivorSkillDatabase& Database = FSurvivorSkillDatabase::Get();
	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	UE_LOG(LogSurvivorWeapons, Display, TEXT("무기 칸 %d / %d, 패시브 칸 %d / %d (버프/오라/회복 스킬은 패시브 칸). 무기 데이터:"),
		GetUsedWeaponSlots(), Settings->MaxWeaponSlots, GetUsedPassiveSlots(), Settings->MaxPassiveSlots);
	for (const FSurvivorOwnedWeapon& Weapon : Weapons)
	{
		const FSurvivorWeaponDefinition* Definition = Database.FindWeapon(Weapon.Id);
		const FSurvivorWeaponRuntimeStats RuntimeStats = Definition ? ComputeWeaponStats(*Definition, Weapon.Level, true) : FSurvivorWeaponRuntimeStats();
		UE_LOG(LogSurvivorWeapons, Display, TEXT("  %-8s Lv%d %-14s %s  (쿨타임 %.2fs, 다음 %.2fs%s)"),
			*Weapon.Id.ToString(), Weapon.Level,
			Definition ? *Definition->WeaponType.ToString() : TEXT("?"),
			Definition ? *Definition->Name.ToString() : TEXT("?"),
			RuntimeStats.Cooldown, FMath::Max(Weapon.CooldownRemaining, 0.f),
			Weapon.BuffRemaining > 0.f ? *FString::Printf(TEXT(", 버프 %.1fs"), Weapon.BuffRemaining) : TEXT(""));
	}

	UE_LOG(LogSurvivorWeapons, Display, TEXT("패시브 데이터:"));
	for (const FSurvivorOwnedPassive& Passive : Passives)
	{
		const FSurvivorPassiveDefinition* Definition = Database.FindPassive(Passive.Id);
		TArray<FSurvivorStatModifier> Modifiers;
		if (Definition)
		{
			GetPassiveModifiers(*Definition, Passive.Level, Modifiers);
		}
		TArray<FText> EffectTexts;
		for (const FSurvivorStatModifier& Modifier : Modifiers)
		{
			EffectTexts.Add(FormatModifier(Modifier));
		}
		UE_LOG(LogSurvivorWeapons, Display, TEXT("  %-8s Lv%d %s  [%s]"), *Passive.Id.ToString(), Passive.Level,
			Definition ? *Definition->Name.ToString() : TEXT("?"), *SurvivorWeaponPrivate::JoinTexts(EffectTexts).ToString());
	}
}

#undef LOCTEXT_NAMESPACE
