// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorSkillDatabase.h"

#include "Art/SurvivorArtStyle.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Weapons/SurvivorWeaponSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorSkillData, Log, All);

namespace SurvivorSkillDatabasePrivate
{
	FSurvivorSkillDatabase& Instance()
	{
		static FSurvivorSkillDatabase Database;
		return Database;
	}

	bool bLoadRequested = false;

	ESurvivorWeaponKind ParseKind(const FString& Text)
	{
		if (Text == TEXT("Buff"))	{ return ESurvivorWeaponKind::Buff; }
		if (Text == TEXT("Aura"))	{ return ESurvivorWeaponKind::Aura; }
		if (Text == TEXT("Heal"))	{ return ESurvivorWeaponKind::Heal; }
		return ESurvivorWeaponKind::Attack;
	}

	ESurvivorAttackShape ParseShape(const FString& Text)
	{
		if (Text == TEXT("AreaAtTarget"))	{ return ESurvivorAttackShape::AreaAtTarget; }
		if (Text == TEXT("AreaAtSelf"))		{ return ESurvivorAttackShape::AreaAtSelf; }
		if (Text == TEXT("Projectile"))		{ return ESurvivorAttackShape::Projectile; }
		return ESurvivorAttackShape::Single;
	}

	FSoftObjectPath ToPath(const FString& Text)
	{
		return Text.IsEmpty() ? FSoftObjectPath() : FSoftObjectPath(Text);
	}

	/** JSON 문자열 경로 -> FSoftObjectPath (한 번만 파싱해 둔다) */
	void ResolveCastPaths(FSurvivorCastData& CastData)
	{
		for (FSurvivorCastFx& Fx : CastData.Fx)
		{
			Fx.FxPath = ToPath(Fx.Fx);
		}
		for (FSurvivorCastSound& Sound : CastData.Sounds)
		{
			Sound.SoundPath = ToPath(Sound.Sound);
		}
		for (FSurvivorTargetFx& TargetFx : CastData.TargetFx)
		{
			TargetFx.FxPath = ToPath(TargetFx.Fx);
			TargetFx.SoundPath = ToPath(TargetFx.Sound);
		}
	}

	void ResolveFieldPaths(TArray<FSurvivorSkillFieldData>& Fields)
	{
		for (FSurvivorSkillFieldData& Field : Fields)
		{
			Field.TickHitFxPath = ToPath(Field.TickHitFx);
			Field.TickHitSoundPath = ToPath(Field.TickHitSound);
			Field.FxPath = ToPath(Field.Fx);
			Field.SoundPath = ToPath(Field.Sound);
		}
	}

	void AddValidPath(const FSoftObjectPath& Path, TArray<FSoftObjectPath>& OutPaths)
	{
		if (Path.IsValid())
		{
			OutPaths.AddUnique(Path);
		}
	}

	/** 피해 시각 (FSurvivorWeaponDefinition::HitTimes 설명 참고) */
	void ComputeHitTimes(FSurvivorWeaponDefinition& Weapon)
	{
		const FSurvivorCastData& CastData = Weapon.CastData;
		Weapon.HitTimes = CastData.LaunchTimes;
		if (Weapon.HitTimes.Num() == 0)
		{
			Weapon.HitTimes.Add(CastData.LaunchTime);
		}
		Weapon.HitTimes.Sort();

		// 한 번 때리는 스킬인데 대상 FX 가 Launch 보다 늦게 나오면 (폭발/균열이 대상에서 터지는 시각) 그때 피해를 준다.
		// 대상 FX 가 먼저 나오는 스킬(떨어지는 운석/얼음 등)은 Launch 가 착지 시각이므로 그대로
		if (Weapon.HitTimes.Num() == 1 && !Weapon.IsTargetFxAtImpact() && CastData.TargetFx.Num() > 0
			&& CastData.TargetFx[0].Time > Weapon.HitTimes[0])
		{
			Weapon.HitTimes[0] = CastData.TargetFx[0].Time;
		}
	}
}

float FSurvivorCastData::GetEndTime() const
{
	float EndTime = LaunchTime;
	for (const float Time : LaunchTimes)
	{
		EndTime = FMath::Max(EndTime, Time);
	}
	for (const FSurvivorCastFx& Item : Fx)
	{
		EndTime = FMath::Max(EndTime, Item.Time + Item.Duration);
	}
	for (const FSurvivorCastSound& Item : Sounds)
	{
		EndTime = FMath::Max(EndTime, Item.Time);
	}
	for (const FSurvivorTargetFx& Item : TargetFx)
	{
		EndTime = FMath::Max(EndTime, Item.Time);
	}
	return EndTime;
}

float FSurvivorSkillFieldData::GetOuterRadius() const
{
	if (Shape == TEXT("Box"))
	{
		return FVector2D(GetRange(0), GetRange(1)).Size();
	}
	float Radius = 0.f;
	for (float Value : Range)
	{
		Radius = FMath::Max(Radius, Value);
	}
	return Radius;
}

void FSurvivorWeaponDefinition::GetEffectAssetPaths(TArray<FSoftObjectPath>& OutPaths) const
{
	using namespace SurvivorSkillDatabasePrivate;

	for (const FSoftObjectPath& Path : { HitFx, HitSound, ProjectileFx, AreaFx })
	{
		AddValidPath(Path, OutPaths);
	}

	for (const FSurvivorCastFx& Fx : CastData.Fx)
	{
		AddValidPath(Fx.FxPath, OutPaths);
	}
	for (const FSurvivorCastSound& Sound : CastData.Sounds)
	{
		AddValidPath(Sound.SoundPath, OutPaths);
	}
	for (const FSurvivorTargetFx& TargetFx : CastData.TargetFx)
	{
		AddValidPath(TargetFx.FxPath, OutPaths);
		AddValidPath(TargetFx.SoundPath, OutPaths);
	}
	for (const FSurvivorSkillFieldData& Field : Fields)
	{
		AddValidPath(Field.FxPath, OutPaths);
		AddValidPath(Field.SoundPath, OutPaths);
		AddValidPath(Field.TickHitFxPath, OutPaths);
		AddValidPath(Field.TickHitSoundPath, OutPaths);
	}
}

const FSurvivorSkillDatabase& FSurvivorSkillDatabase::Get()
{
	FSurvivorSkillDatabase& Database = SurvivorSkillDatabasePrivate::Instance();
	if (!SurvivorSkillDatabasePrivate::bLoadRequested)
	{
		SurvivorSkillDatabasePrivate::bLoadRequested = true;
		Database.Load();
	}
	return Database;
}

void FSurvivorSkillDatabase::Reload()
{
	SurvivorSkillDatabasePrivate::bLoadRequested = true;
	SurvivorSkillDatabasePrivate::Instance().Load();
}

const FSurvivorWeaponDefinition* FSurvivorSkillDatabase::FindWeapon(FName Id) const
{
	const int32* Index = WeaponIndexById.Find(Id);
	return Index ? &Weapons[*Index] : nullptr;
}

const FSurvivorPassiveDefinition* FSurvivorSkillDatabase::FindPassive(FName Id) const
{
	const int32* Index = PassiveIndexById.Find(Id);
	return Index ? &Passives[*Index] : nullptr;
}

void FSurvivorSkillDatabase::Load()
{
	using namespace SurvivorSkillDatabasePrivate;

	Weapons.Reset();
	Passives.Reset();
	WeaponIndexById.Reset();
	PassiveIndexById.Reset();
	bLoaded = false;

	SourcePath = FPaths::Combine(FPaths::ProjectContentDir(), USurvivorWeaponSettings::Get()->DataFile);

	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *SourcePath))
	{
		UE_LOG(LogSurvivorSkillData, Error, TEXT("Weapon data file not found: %s"), *SourcePath);
		return;
	}

	FSurvivorSkillJsonFile File;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &File, 0, 0))
	{
		UE_LOG(LogSurvivorSkillData, Error, TEXT("Failed to parse weapon data: %s"), *SourcePath);
		return;
	}

	// 아트 스타일: 행 덮어쓰기("Weapons"/"Passives") + 에셋 경로 바꾸기 (Content/Data/ArtSets/<스타일>.json)
	USurvivorArtStyleSubsystem::ApplyToSkillData(FSurvivorSkillJsonFile::StaticStruct(), &File);

	Weapons.Reserve(File.Weapons.Num());
	for (const FSurvivorWeaponJson& Row : File.Weapons)
	{
		const FName Id(*Row.Id);
		if (Id.IsNone() || WeaponIndexById.Contains(Id))
		{
			UE_LOG(LogSurvivorSkillData, Warning, TEXT("Skipping weapon row with empty or duplicate id '%s'."), *Row.Id);
			continue;
		}

		FSurvivorWeaponDefinition& Weapon = Weapons.AddDefaulted_GetRef();
		Weapon.Id = Id;
		Weapon.WeaponType = FName(*Row.WeaponType);
		Weapon.SortOrder = Row.SortOrder;
		Weapon.Kind = ParseKind(Row.Kind);
		Weapon.Grade = FName(*Row.Grade);
		Weapon.Name = FText::FromString(Row.Name);
		Weapon.Description = FText::FromString(Row.Description);
		Weapon.Icon = ToPath(Row.Icon);
		Weapon.CooldownMs = Row.CooldownMs;
		Weapon.Range = Row.Range;
		Weapon.Shape = ParseShape(Row.Shape);
		Weapon.AreaRange = Row.AreaRange;
		Weapon.MaxTargets = FMath::Max(Row.MaxTargets, 1);
		Weapon.DamagePermil = Row.DamagePermil;
		Weapon.DamageAdd = Row.DamageAdd;
		Weapon.DamageType = Row.DamageType;
		Weapon.Element = Row.Element;
		Weapon.HitFx = ToPath(Row.HitFx);
		Weapon.HitSound = ToPath(Row.HitSound);
		Weapon.ProjectileFx = ToPath(Row.ProjectileFx);
		Weapon.AreaFx = ToPath(Row.AreaFx);
		Weapon.ProjectileSpeed = Row.ProjectileSpeed;
		Weapon.bMultiProjectile = Row.MultiProjectile;
		Weapon.StatMods = Row.StatMods;
		Weapon.BuffDurationMs = Row.BuffDurationMs;
		Weapon.CrowdControls = Row.CrowdControls;
		Weapon.bLeap = Row.Leap;
		Weapon.bDirectHit = Row.DirectHit || Row.Fields.Num() == 0;
		Weapon.Fields = Row.Fields;
		Weapon.CastData = Row.Cast;
		Weapon.FxScale = FMath::Max(Row.FxScale, 0.f);
		ResolveFieldPaths(Weapon.Fields);
		ResolveCastPaths(Weapon.CastData);
		ComputeHitTimes(Weapon);

		WeaponIndexById.Add(Id, Weapons.Num() - 1);
	}

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	int32 NumMergedPassives = 0;
	Passives.Reserve(File.Passives.Num() + Settings->CommonPassives.Num());
	for (const FSurvivorPassiveJson& Row : File.Passives)
	{
		const FName Id(*Row.Id);
		if (Id.IsNone() || PassiveIndexById.Contains(Id))
		{
			UE_LOG(LogSurvivorSkillData, Warning, TEXT("Skipping passive row with empty or duplicate id '%s'."), *Row.Id);
			continue;
		}

		// 공용 스탯만 있는 패시브는 아래 공용 패시브(스탯마다 하나)로 대신한다
		if (Settings->bMergeCommonPassives && Settings->HasOnlyCommonStats(Row.StatMods))
		{
			++NumMergedPassives;
			continue;
		}

		FSurvivorPassiveDefinition& Passive = Passives.AddDefaulted_GetRef();
		Passive.Id = Id;
		Passive.Grade = FName(*Row.Grade);
		Passive.WeaponType = FName(*Row.WeaponType);
		Passive.SortOrder = Row.SortOrder;
		Passive.Name = FText::FromString(Row.Name);
		Passive.Description = FText::FromString(Row.Description);
		Passive.Icon = ToPath(Row.Icon);
		Passive.StatMods = Row.StatMods;

		PassiveIndexById.Add(Id, Passives.Num() - 1);
	}

	// 공용 패시브 (설정)
	if (Settings->bMergeCommonPassives)
	{
		int32 SortOrder = 0;
		for (const FSurvivorCommonPassive& Common : Settings->CommonPassives)
		{
			if (Common.Id.IsNone() || PassiveIndexById.Contains(Common.Id) || Common.PerLevel.StatId.IsNone())
			{
				UE_LOG(LogSurvivorSkillData, Warning, TEXT("Skipping common passive with empty or duplicate id / no stat '%s'."), *Common.Id.ToString());
				continue;
			}

			FSurvivorPassiveDefinition& Passive = Passives.AddDefaulted_GetRef();
			Passive.Id = Common.Id;
			Passive.Grade = Common.Grade;
			Passive.WeaponType = Settings->CommonPassiveType;
			Passive.SortOrder = ++SortOrder;
			Passive.Name = Common.Name;
			Passive.Description = Common.Description;
			Passive.Icon = Common.Icon;
			FSurvivorStatModifier& Modifier = Passive.StatModifiers.Add_GetRef(Common.PerLevel);
			Modifier.Source = NAME_None;
			Modifier.WeaponType = NAME_None;

			PassiveIndexById.Add(Passive.Id, Passives.Num() - 1);
		}
	}

	bLoaded = true;
	UE_LOG(LogSurvivorSkillData, Log, TEXT("Loaded %d weapons and %d passives from %s (common-stat passives merged: %d)"),
		Weapons.Num(), Passives.Num(), *SourcePath, NumMergedPassives);
}
