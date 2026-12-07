// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorWeaponSettings.h"

#include "Stats/SurvivorStatSettings.h"
#include "Weapons/SurvivorSkillDatabase.h"

#define LOCTEXT_NAMESPACE "SurvivorWeapons"

namespace SurvivorWeaponSettingsPrivate
{
	FSurvivorWeaponLevelBonus MakeBonus(float DamagePercent, float CooldownReduction, float AreaPercent, int32 ExtraCount)
	{
		FSurvivorWeaponLevelBonus Bonus;
		Bonus.DamagePercent = DamagePercent;
		Bonus.CooldownReduction = CooldownReduction;
		Bonus.AreaPercent = AreaPercent;
		Bonus.ExtraCount = ExtraCount;
		return Bonus;
	}

	FSurvivorWeaponTypeInfo MakeType(const TCHAR* Type, const FText& Name, const FLinearColor& Color, float Knockback)
	{
		FSurvivorWeaponTypeInfo Info;
		Info.Type = Type;
		Info.DisplayName = Name;
		Info.Color = Color;
		Info.Knockback = Knockback;
		return Info;
	}

	FSurvivorWeaponGroupInfo MakeGroup(const TCHAR* Group, const FText& Name, std::initializer_list<const TCHAR*> Types, float PassiveScale = 1.f)
	{
		FSurvivorWeaponGroupInfo Info;
		Info.Group = Group;
		Info.DisplayName = Name;
		for (const TCHAR* Type : Types)
		{
			Info.Types.Add(FName(Type));
		}
		Info.PassiveEffectScale = PassiveScale;
		return Info;
	}

	FSurvivorGradeInfo MakeGrade(const TCHAR* Grade, const FText& Name, const FLinearColor& Color, float Weight,
		float PowerScale = 1.f, float AreaScale = 1.f, float FxScale = 1.f)
	{
		FSurvivorGradeInfo Info;
		Info.Grade = Grade;
		Info.DisplayName = Name;
		Info.Color = Color;
		Info.Weight = Weight;
		Info.PowerScale = PowerScale;
		Info.AreaScale = AreaScale;
		Info.FxScale = FxScale;
		return Info;
	}

	FSurvivorStatModifier MakeModifier(FName StatId, ESurvivorStatModifierOp Op, float Value)
	{
		FSurvivorStatModifier Modifier;
		Modifier.StatId = StatId;
		Modifier.Op = Op;
		Modifier.Value = Value;
		return Modifier;
	}
}

USurvivorWeaponSettings::USurvivorWeaponSettings()
{
	using namespace SurvivorWeaponSettingsPrivate;

	CategoryName = TEXT("Game");
	SectionName = TEXT("SurvivorWeapons");

	// 레벨 2 ~ 8
	WeaponLevelBonuses.Add(MakeBonus(0.2f, 0.f, 0.f, 0));		// 2: 피해 +20%
	WeaponLevelBonuses.Add(MakeBonus(0.f, 0.f, 0.f, 1));		// 3: 대상/투사체 +1
	WeaponLevelBonuses.Add(MakeBonus(0.f, 0.1f, 0.f, 0));		// 4: 쿨타임 -10%
	WeaponLevelBonuses.Add(MakeBonus(0.2f, 0.f, 0.2f, 0));		// 5: 피해 +20%, 범위 +20%
	WeaponLevelBonuses.Add(MakeBonus(0.f, 0.f, 0.f, 1));		// 6: 대상/투사체 +1
	WeaponLevelBonuses.Add(MakeBonus(0.f, 0.1f, 0.f, 0));		// 7: 쿨타임 -10%
	WeaponLevelBonuses.Add(MakeBonus(0.4f, 0.f, 0.2f, 0));		// 8: 피해 +40%, 범위 +20%

	FallbackBuffModifier = MakeModifier(SurvivorStats::DamageBonus(), ESurvivorStatModifierOp::Add, 0.1f);

	// 스탯 보정 이름 매핑(StatMappings)은 비워 둔다: 데이터가 서바이버 스탯 이름을 그대로 쓴다

	// 패시브 칸 효과 중 같은 계열 무기에만 붙는 스탯 (나머지는 캐릭터 공용)
	WeaponTypeStats = { SurvivorStats::Attack(), SurvivorStats::DamageBonus(), SurvivorStats::AttackSpeed(), SurvivorStats::CritChance(),
		SurvivorStats::CritDamage(), SurvivorStats::KnockbackPower(), SurvivorStats::ExtraCount(), SurvivorStats::CooldownReduction(), SurvivorStats::AreaSize() };

	// 공용 패시브: 캐릭터 스탯마다 하나 + 투사체·대상 수 + 경험치/공격력/이동 속도/쿨타임 감소/범위.
	// 아이콘은 /Game/Art/Common/Icons/Skills/T_Icon_<Id> (Tools/Common/make_skill_icons.py)
	auto AddCommonPassive = [this](const TCHAR* Id, const FText& Name, const FText& Description, const TCHAR* Icon, FName StatId, float ValuePerLevel,
		ESurvivorStatModifierOp Op = ESurvivorStatModifierOp::Add)
	{
		FSurvivorCommonPassive& Passive = CommonPassives.AddDefaulted_GetRef();
		Passive.Id = Id;
		Passive.Name = Name;
		Passive.Description = Description;
		Passive.Icon = FSoftObjectPath(Icon);
		Passive.Grade = TEXT("Uncommon");
		Passive.PerLevel = MakeModifier(StatId, Op, ValuePerLevel);
	};
	AddCommonPassive(TEXT("PC_MaxHealth"), LOCTEXT("CommonPassiveMaxHealth", "강인한 체력"), LOCTEXT("CommonPassiveMaxHealthDesc", "최대 체력이 늘어납니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_MaxHealth.T_Icon_PC_MaxHealth"), SurvivorStats::MaxHealth(), 10.f);
	AddCommonPassive(TEXT("PC_Defense"), LOCTEXT("CommonPassiveDefense", "단단한 피부"), LOCTEXT("CommonPassiveDefenseDesc", "방어력이 늘어납니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_Defense.T_Icon_PC_Defense"), SurvivorStats::Defense(), 3.f);
	AddCommonPassive(TEXT("PC_Dodge"), LOCTEXT("CommonPassiveDodge", "날렵한 몸놀림"), LOCTEXT("CommonPassiveDodgeDesc", "공격을 피할 확률이 늘어납니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_Dodge.T_Icon_PC_Dodge"), SurvivorStats::Dodge(), 0.03f);
	AddCommonPassive(TEXT("PC_HealthRegen"), LOCTEXT("CommonPassiveRegen", "회복의 숨결"), LOCTEXT("CommonPassiveRegenDesc", "초당 체력 재생이 늘어납니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_HealthRegen.T_Icon_PC_HealthRegen"), SurvivorStats::HealthRegen(), 0.2f);
	AddCommonPassive(TEXT("PC_KnockbackResistance"), LOCTEXT("CommonPassiveKnockbackResist", "흔들리지 않는 자세"), LOCTEXT("CommonPassiveKnockbackResistDesc", "밀려나는 거리가 줄어듭니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_KnockbackResistance.T_Icon_PC_KnockbackResistance"), SurvivorStats::KnockbackResistance(), 0.05f);
	AddCommonPassive(TEXT("PC_ExtraCount"), LOCTEXT("CommonPassiveExtraCount", "넘치는 탄창"),
		LOCTEXT("CommonPassiveExtraCountDesc", "모든 공격 무기의 투사체가 하나씩 늘어납니다. 투사체가 아닌 무기는 공격 대상이 늘어납니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_ExtraCount.T_Icon_PC_ExtraCount"), SurvivorStats::ExtraCount(), 1.f);
	AddCommonPassive(TEXT("PC_ExpGain"), LOCTEXT("CommonPassiveExpGain", "성장의 씨앗"), LOCTEXT("CommonPassiveExpGainDesc", "얻는 경험치가 늘어납니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_ExpGain.T_Icon_PC_ExpGain"), SurvivorStats::ExpGain(), 0.1f);
	AddCommonPassive(TEXT("PC_Attack"), LOCTEXT("CommonPassiveAttack", "불굴의 투지"), LOCTEXT("CommonPassiveAttackDesc", "모든 무기의 공격력이 늘어납니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_Attack.T_Icon_PC_Attack"), SurvivorStats::Attack(), 0.1f,
		ESurvivorStatModifierOp::Percent);
	AddCommonPassive(TEXT("PC_MoveSpeed"), LOCTEXT("CommonPassiveMoveSpeed", "가벼운 발걸음"), LOCTEXT("CommonPassiveMoveSpeedDesc", "이동 속도가 빨라집니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_MoveSpeed.T_Icon_PC_MoveSpeed"), SurvivorStats::MoveSpeed(), 0.05f,
		ESurvivorStatModifierOp::Percent);
	AddCommonPassive(TEXT("PC_CooldownReduction"), LOCTEXT("CommonPassiveCooldown", "시간의 가속"),
		LOCTEXT("CommonPassiveCooldownDesc", "모든 공격 무기와 버프·회복 스킬의 쿨타임이 줄어듭니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_CooldownReduction.T_Icon_PC_CooldownReduction"), SurvivorStats::CooldownReduction(), 0.08f);
	AddCommonPassive(TEXT("PC_AreaSize"), LOCTEXT("CommonPassiveArea", "퍼져나가는 힘"),
		LOCTEXT("CommonPassiveAreaDesc", "모든 공격 무기의 범위 공격·폭발 반경과 장판 크기가 늘어납니다."),
		TEXT("/Game/Art/Common/Icons/Skills/T_Icon_PC_AreaSize.T_Icon_PC_AreaSize"), SurvivorStats::AreaSize(), 0.1f);

	// 보상 후보: 데이터(SurvivorSkills.json)에 있는 것 전부 (ExcludedRewardIds / Offered*Ids 는 비워 둔다)

	// 무기 계열. 마지막 값 = 기본 넉백 거리 (cm): 무거운 무기일수록 멀리
	WeaponTypes.Add(MakeType(TEXT("OneHandSword"), LOCTEXT("OneHandSword", "한손검"), FLinearColor(0.55f, 0.75f, 1.f), 60.f));
	WeaponTypes.Add(MakeType(TEXT("TwoHandSword"), LOCTEXT("TwoHandSword", "양손검"), FLinearColor(1.f, 0.45f, 0.35f), 90.f));
	WeaponTypes.Add(MakeType(TEXT("TwoHandMace"), LOCTEXT("TwoHandMace", "양손 둔기"), FLinearColor(0.95f, 0.65f, 0.3f), 120.f));
	WeaponTypes.Add(MakeType(TEXT("Dagger"), LOCTEXT("Dagger", "단검"), FLinearColor(0.7f, 0.95f, 0.45f), 30.f));
	WeaponTypes.Add(MakeType(TEXT("Bow"), LOCTEXT("Bow", "활"), FLinearColor(0.45f, 0.9f, 0.7f), 50.f));
	WeaponTypes.Add(MakeType(TEXT("Staff"), LOCTEXT("Staff", "지팡이"), FLinearColor(1.f, 0.92f, 0.5f), 50.f));
	WeaponTypes.Add(MakeType(TEXT("Tome"), LOCTEXT("Tome", "마법서"), FLinearColor(0.78f, 0.55f, 1.f), 40.f));
	WeaponTypes.Add(MakeType(TEXT("Shotgun"), LOCTEXT("Shotgun", "총"), FLinearColor(0.85f, 0.85f, 0.85f), 100.f));
	WeaponTypes.Add(MakeType(TEXT("Scimitar"), LOCTEXT("Scimitar", "곡도"), FLinearColor(1.f, 0.55f, 0.75f), 50.f));
	WeaponTypes.Add(MakeType(TEXT("ElementalStone"), LOCTEXT("ElementalStone", "정령석"), FLinearColor(0.4f, 0.85f, 1.f), 50.f));
	// 공용 패시브 (CommonPassiveType). 무기는 없다
	WeaponTypes.Add(MakeType(TEXT("Common"), LOCTEXT("CommonType", "공용"), FLinearColor(0.85f, 0.8f, 0.68f), 50.f));

	// 계열 아이콘 = /Game/Art/Common/Icons/Types/T_Icon_Type_<계열> (투명 배경 흰 그림, Tools/Common/make_skill_icons.py)
	for (FSurvivorWeaponTypeInfo& Info : WeaponTypes)
	{
		if (Info.Type != FName(TEXT("Common")))
		{
			const FString Name = FString::Printf(TEXT("T_Icon_Type_%s"), *Info.Type.ToString());
			Info.Icon = FSoftObjectPath(FString::Printf(TEXT("/Game/Art/Common/Icons/Types/%s.%s"), *Name, *Name));
		}
	}

	// 계열 묶음: 패시브 칸 효과의 무기 스탯이 묶음 안 계열 무기 모두에 붙는다 (서로의 패시브를 같이 쓴다).
	// 두 계열뿐인 양손/원거리는 시너지가 적어서 패시브 효과 × 1.2
	WeaponGroups.Add(MakeGroup(TEXT("OneHandGroup"), LOCTEXT("OneHandGroup", "한손 무기"), { TEXT("OneHandSword"), TEXT("Dagger"), TEXT("Scimitar") }));
	WeaponGroups.Add(MakeGroup(TEXT("TwoHandGroup"), LOCTEXT("TwoHandGroup", "양손 무기"), { TEXT("TwoHandSword"), TEXT("TwoHandMace") }, 1.2f));
	WeaponGroups.Add(MakeGroup(TEXT("RangedGroup"), LOCTEXT("RangedGroup", "원거리 무기"), { TEXT("Bow"), TEXT("Shotgun") }, 1.2f));
	WeaponGroups.Add(MakeGroup(TEXT("MagicGroup"), LOCTEXT("MagicGroup", "마법 무기"), { TEXT("Staff"), TEXT("Tome"), TEXT("ElementalStone") }));

	// 등급. 가중치 합 100 = 새로 얻는 선택지의 등급 확률(%): 고급 45 / 희귀 33.8 / 영웅 19.1 / 전설 2 / 신화 0.1 (신화는 공격 무기만)
	Grades.Add(MakeGrade(TEXT("Uncommon"), LOCTEXT("GradeUncommon", "고급"), FLinearColor(0.45f, 0.9f, 0.45f), 45.f));
	Grades.Add(MakeGrade(TEXT("Rare"), LOCTEXT("GradeRare", "희귀"), FLinearColor(0.35f, 0.65f, 1.f), 33.8f));
	Grades.Add(MakeGrade(TEXT("Heroic"), LOCTEXT("GradeHeroic", "영웅"), FLinearColor(0.75f, 0.45f, 1.f), 19.1f));
	Grades.Add(MakeGrade(TEXT("Legendary"), LOCTEXT("GradeLegendary", "전설"), FLinearColor(1.f, 0.62f, 0.2f), 2.f));
	Grades.Add(MakeGrade(TEXT("Mythic"), LOCTEXT("GradeMythic", "신화"), FLinearColor(1.f, 0.32f, 0.38f), 0.1f));

	// 상태이상(데이터 CrowdControls 의 이름) → 넉백 배율
	CrowdControlKnockbackScale.Add(TEXT("FallDown"), 2.f);
	CrowdControlKnockbackScale.Add(TEXT("Floating"), 2.f);
	CrowdControlKnockbackScale.Add(TEXT("Pushed"), 2.f);
	CrowdControlKnockbackScale.Add(TEXT("Stun"), 1.5f);
	CrowdControlKnockbackScale.Add(TEXT("Paralysis"), 1.3f);
}

const FSurvivorGradeInfo* USurvivorWeaponSettings::FindGrade(FName Grade) const
{
	return Grades.FindByPredicate([Grade](const FSurvivorGradeInfo& Info)
	{
		return Info.Grade == Grade;
	});
}

float USurvivorWeaponSettings::GetGradeWeight(FName Grade) const
{
	const FSurvivorGradeInfo* Info = FindGrade(Grade);
	return FMath::Max(Info ? Info->Weight : UnknownGradeWeight, 0.f);
}

float USurvivorWeaponSettings::GetGradePowerScale(FName Grade) const
{
	const FSurvivorGradeInfo* Info = FindGrade(Grade);
	return Info ? FMath::Max(Info->PowerScale, 0.f) : 1.f;
}

float USurvivorWeaponSettings::GetGradeAreaScale(FName Grade) const
{
	const FSurvivorGradeInfo* Info = FindGrade(Grade);
	return Info ? FMath::Max(Info->AreaScale, 0.01f) : 1.f;
}

float USurvivorWeaponSettings::GetGradeFxScale(FName Grade) const
{
	const FSurvivorGradeInfo* Info = FindGrade(Grade);
	return Info ? FMath::Max(Info->FxScale, 0.01f) : 1.f;
}

FText USurvivorWeaponSettings::GetGradeName(FName Grade) const
{
	const FSurvivorGradeInfo* Info = FindGrade(Grade);
	return Info ? Info->DisplayName : FText::GetEmpty();
}

FLinearColor USurvivorWeaponSettings::GetGradeColor(FName Grade) const
{
	const FSurvivorGradeInfo* Info = FindGrade(Grade);
	return Info ? Info->Color : FLinearColor::White;
}

float USurvivorWeaponSettings::GetWeaponKnockback(const FSurvivorWeaponDefinition& Definition) const
{
	if (Definition.Kind != ESurvivorWeaponKind::Attack)
	{
		return 0.f;
	}
	if (const float* Override = KnockbackOverrides.Find(Definition.Id))
	{
		return FMath::Max(*Override, 0.f);
	}

	const FSurvivorWeaponTypeInfo* TypeInfo = FindWeaponType(Definition.WeaponType);
	const float BaseKnockback = TypeInfo ? TypeInfo->Knockback : DefaultKnockback;

	float Scale = Definition.bLeap ? LeapKnockbackScale : 1.f;
	for (const FString& CrowdControl : Definition.CrowdControls)
	{
		if (const float* CrowdControlScale = CrowdControlKnockbackScale.Find(CrowdControl))
		{
			Scale = FMath::Max(Scale, *CrowdControlScale);
		}
	}
	return FMath::Max(BaseKnockback * Scale, 0.f);
}

const FSurvivorWeaponTypeInfo* USurvivorWeaponSettings::FindWeaponType(FName Type) const
{
	return WeaponTypes.FindByPredicate([Type](const FSurvivorWeaponTypeInfo& Info)
	{
		return Info.Type == Type;
	});
}

bool USurvivorWeaponSettings::IsWeaponTypeStat(FName StatId) const
{
	return bPassiveWeaponStatsMatchType && WeaponTypeStats.Contains(StatId);
}

FName USurvivorWeaponSettings::GetPassiveBonusWeaponType(FName StatId, FName SourceWeaponType) const
{
	return (IsWeaponTypeStat(StatId) && SourceWeaponType != CommonPassiveType) ? GetWeaponStatScope(SourceWeaponType) : NAME_None;
}

const FSurvivorWeaponGroupInfo* USurvivorWeaponSettings::FindWeaponGroup(FName Group) const
{
	if (Group.IsNone())
	{
		return nullptr;
	}
	return WeaponGroups.FindByPredicate([Group](const FSurvivorWeaponGroupInfo& Info)
	{
		return Info.Group == Group;
	});
}

const FSurvivorWeaponGroupInfo* USurvivorWeaponSettings::FindGroupOfWeaponType(FName Type) const
{
	if (Type.IsNone())
	{
		return nullptr;
	}
	return WeaponGroups.FindByPredicate([Type](const FSurvivorWeaponGroupInfo& Info)
	{
		return Info.Types.Contains(Type);
	});
}

FName USurvivorWeaponSettings::GetWeaponStatScope(FName TypeOrGroup) const
{
	if (TypeOrGroup.IsNone() || FindWeaponGroup(TypeOrGroup))
	{
		return TypeOrGroup;
	}
	const FSurvivorWeaponGroupInfo* Group = FindGroupOfWeaponType(TypeOrGroup);
	return Group ? Group->Group : TypeOrGroup;
}

FText USurvivorWeaponSettings::GetWeaponScopeName(FName Scope) const
{
	const FSurvivorWeaponGroupInfo* Group = FindWeaponGroup(Scope);
	if (Group)
	{
		return Group->DisplayName.IsEmpty() ? FText::FromName(Group->Group) : Group->DisplayName;
	}
	return GetWeaponTypeName(Scope);
}

FText USurvivorWeaponSettings::GetWeaponScopeTypesText(FName Scope) const
{
	const FSurvivorWeaponGroupInfo* Group = FindWeaponGroup(Scope);
	if (!Group)
	{
		return GetWeaponTypeName(Scope);
	}
	FString Joined;
	for (const FName& Type : Group->Types)
	{
		if (!Joined.IsEmpty())
		{
			Joined += TEXT("·");
		}
		Joined += GetWeaponTypeName(Type).ToString();
	}
	return FText::FromString(Joined);
}

float USurvivorWeaponSettings::GetPassiveEffectScale(FName Type) const
{
	const FSurvivorWeaponGroupInfo* Group = Type != CommonPassiveType ? FindGroupOfWeaponType(Type) : nullptr;
	return FMath::Max(PassiveEffectScale, 0.f) * (Group ? FMath::Max(Group->PassiveEffectScale, 0.f) : 1.f);
}

bool USurvivorWeaponSettings::HasOnlyCommonStats(const TArray<FSurvivorSkillStatMod>& StatMods) const
{
	bool bHasMappedStat = false;
	for (const FSurvivorSkillStatMod& Mod : StatMods)
	{
		FName StatId;
		ESurvivorStatModifierOp Op;
		float Scale = 0.f;
		if (!ResolveStatMod(Mod.Category, StatId, Op, Scale) || FMath::IsNearlyZero(Mod.Value * Scale))
		{
			continue; // 서바이버에 없는 스탯
		}
		if (WeaponTypeStats.Contains(StatId))
		{
			return false;
		}
		bHasMappedStat = true;
	}
	return bHasMappedStat;
}

bool USurvivorWeaponSettings::ResolveStatMod(const FString& Category, FName& OutStatId, ESurvivorStatModifierOp& OutOp, float& OutScale) const
{
	const FSurvivorStatMapping* Mapping = StatMappings.FindByPredicate([&Category](const FSurvivorStatMapping& Candidate)
	{
		return Candidate.Name == Category;
	});
	if (Mapping)
	{
		OutStatId = Mapping->StatId;
		OutOp = Mapping->Op;
		OutScale = Mapping->Scale;
		return !OutStatId.IsNone();
	}

	// 서바이버 스탯 이름 그대로 (끝에 % = 퍼센트 보정)
	const bool bPercent = Category.EndsWith(TEXT("%"));
	const FName StatId(*(bPercent ? Category.LeftChop(1) : Category));
	if (StatId.IsNone() || !USurvivorStatSettings::Get()->FindStat(StatId))
	{
		return false;
	}
	OutStatId = StatId;
	OutOp = bPercent ? ESurvivorStatModifierOp::Percent : ESurvivorStatModifierOp::Add;
	OutScale = 1.f;
	return true;
}

FText USurvivorWeaponSettings::GetWeaponTypeName(FName Type) const
{
	const FSurvivorWeaponTypeInfo* Info = FindWeaponType(Type);
	return Info && !Info->DisplayName.IsEmpty() ? Info->DisplayName : FText::FromName(Type);
}

FLinearColor USurvivorWeaponSettings::GetWeaponTypeColor(FName Type) const
{
	const FSurvivorWeaponTypeInfo* Info = FindWeaponType(Type);
	return Info ? Info->Color : FLinearColor(1.f, 0.78f, 0.38f, 1.f);
}

FSurvivorWeaponLevelBonus USurvivorWeaponSettings::GetLevelBonus(int32 Level) const
{
	const int32 Index = Level - 2;
	return WeaponLevelBonuses.IsValidIndex(Index) ? WeaponLevelBonuses[Index] : FSurvivorWeaponLevelBonus();
}

FSurvivorWeaponLevelBonus USurvivorWeaponSettings::GetAccumulatedLevelBonus(int32 Level) const
{
	FSurvivorWeaponLevelBonus Total;
	for (int32 CurrentLevel = 2; CurrentLevel <= Level; ++CurrentLevel)
	{
		const FSurvivorWeaponLevelBonus Bonus = GetLevelBonus(CurrentLevel);
		Total.DamagePercent += Bonus.DamagePercent;
		Total.CooldownReduction += Bonus.CooldownReduction;
		Total.AreaPercent += Bonus.AreaPercent;
		Total.ExtraCount += Bonus.ExtraCount;
	}
	return Total;
}

#undef LOCTEXT_NAMESPACE
