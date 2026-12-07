// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorStatSettings.h"

#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "SurvivorStats"

namespace SurvivorStatSettingsPrivate
{
	FSurvivorStatDefinition MakeStat(FName Id, const FText& DisplayName, float DefaultValue, float MinValue, bool bPercent = false)
	{
		FSurvivorStatDefinition Definition;
		Definition.Id = Id;
		Definition.DisplayName = DisplayName;
		Definition.DefaultValue = DefaultValue;
		Definition.MinValue = MinValue;
		Definition.bDisplayAsPercent = bPercent;
		return Definition;
	}

	FSurvivorStatDefinition MakeCappedStat(FName Id, const FText& DisplayName, float DefaultValue, float MinValue, float MaxValue, bool bPercent)
	{
		FSurvivorStatDefinition Definition = MakeStat(Id, DisplayName, DefaultValue, MinValue, bPercent);
		Definition.bHasMaxValue = true;
		Definition.MaxValue = MaxValue;
		return Definition;
	}
}

USurvivorStatSettings::USurvivorStatSettings()
{
	using namespace SurvivorStatSettingsPrivate;

	CategoryName = TEXT("Game");
	SectionName = TEXT("SurvivorStats");

	// --- 스탯 종류 ---
	StatDefinitions.Add(MakeStat(SurvivorStats::MaxHealth(), LOCTEXT("MaxHealth", "체력"), 100.f, 1.f));
	StatDefinitions.Add(MakeStat(SurvivorStats::Defense(), LOCTEXT("Defense", "방어력"), 0.f, 0.f));
	StatDefinitions.Add(MakeStat(SurvivorStats::MoveSpeed(), LOCTEXT("MoveSpeed", "이동 속도"), 500.f, 0.f));
	StatDefinitions.Add(MakeStat(SurvivorStats::ExpGain(), LOCTEXT("ExpGain", "경험치 획득"), 1.f, 0.f, true));
	StatDefinitions.Add(MakeStat(SurvivorStats::HealthRegen(), LOCTEXT("HealthRegen", "초당 체력 재생"), 0.f, 0.f));

	// 무기/패시브 용
	StatDefinitions.Add(MakeStat(SurvivorStats::Attack(), LOCTEXT("Attack", "공격력"), 10.f, 0.f));
	StatDefinitions.Add(MakeStat(SurvivorStats::DamageBonus(), LOCTEXT("DamageBonus", "피해"), 0.f, -0.9f, true));
	StatDefinitions.Add(MakeStat(SurvivorStats::AttackSpeed(), LOCTEXT("AttackSpeed", "공격 속도"), 0.f, -0.5f, true));
	StatDefinitions.Add(MakeCappedStat(SurvivorStats::CritChance(), LOCTEXT("CritChance", "치명타 확률"), 0.05f, 0.f, 1.f, true));
	StatDefinitions.Add(MakeStat(SurvivorStats::CritDamage(), LOCTEXT("CritDamage", "치명타 피해"), 0.5f, 0.f, true));
	StatDefinitions.Add(MakeStat(SurvivorStats::ExtraCount(), LOCTEXT("ExtraCount", "투사체·대상 수"), 0.f, 0.f));
	StatDefinitions.Add(MakeCappedStat(SurvivorStats::CooldownReduction(), LOCTEXT("CooldownReduction", "쿨타임 감소"), 0.f, 0.f, 0.6f, true));
	StatDefinitions.Add(MakeStat(SurvivorStats::AreaSize(), LOCTEXT("AreaSize", "범위 증가"), 0.f, -0.5f, true));
	StatDefinitions.Add(MakeCappedStat(SurvivorStats::DamageReduction(), LOCTEXT("DamageReduction", "받는 피해 감소"), 0.f, 0.f, 0.9f, true));
	StatDefinitions.Add(MakeCappedStat(SurvivorStats::Dodge(), LOCTEXT("Dodge", "회피 확률"), 0.f, 0.f, 0.75f, true));
	// 넉백 (몬스터는 FSurvivorMonsterDefinition 의 KnockbackPower / KnockbackResistance)
	StatDefinitions.Add(MakeStat(SurvivorStats::KnockbackPower(), LOCTEXT("KnockbackPower", "넉백 강도"), 0.f, -1.f, true));
	StatDefinitions.Add(MakeCappedStat(SurvivorStats::KnockbackResistance(), LOCTEXT("KnockbackResistance", "넉백 저항"), 0.f, -1.f, 1.f, true));

	// 무기 계열별 피해 (계열 패시브가 같은 계열 무기 피해를 올린다)
	struct FWeaponTypeName
	{
		const TCHAR* Type;
		FText Name;
	};
	const FWeaponTypeName WeaponTypes[] =
	{
		{ TEXT("OneHandSword"),		LOCTEXT("WeaponDamage_OneHandSword", "한손검 무기 피해") },
		{ TEXT("TwoHandSword"),		LOCTEXT("WeaponDamage_TwoHandSword", "양손검 무기 피해") },
		{ TEXT("TwoHandMace"),		LOCTEXT("WeaponDamage_TwoHandMace", "양손 둔기 무기 피해") },
		{ TEXT("Dagger"),			LOCTEXT("WeaponDamage_Dagger", "단검 무기 피해") },
		{ TEXT("Bow"),				LOCTEXT("WeaponDamage_Bow", "활 무기 피해") },
		{ TEXT("Staff"),			LOCTEXT("WeaponDamage_Staff", "지팡이 무기 피해") },
		{ TEXT("Tome"),				LOCTEXT("WeaponDamage_Tome", "마법서 무기 피해") },
		{ TEXT("Shotgun"),			LOCTEXT("WeaponDamage_Shotgun", "총 무기 피해") },
		{ TEXT("Scimitar"),			LOCTEXT("WeaponDamage_Scimitar", "곡도 무기 피해") },
		{ TEXT("ElementalStone"),	LOCTEXT("WeaponDamage_ElementalStone", "정령석 무기 피해") },
	};
	for (const FWeaponTypeName& WeaponType : WeaponTypes)
	{
		StatDefinitions.Add(MakeStat(SurvivorStats::WeaponDamage(WeaponType.Type), WeaponType.Name, 0.f, 0.f, true));
	}

	// --- 캐릭터 ---
	// 무기 계열마다 한 명. 순서 = 선택 화면 타일 순서: 윗줄 근접 (한손검/단검/곡도/양손검/양손 둔기), 아랫줄 원거리·마법 (활/총/지팡이/마법서/정령석).
	// 여기에는 게임 데이터(이름, 설명, 시작 스탯, 시작 무기)만 있다. 초상화/모델/애니메이션은 아트 스타일 파일
	// (Content/Data/ArtSets/<스타일>.json 의 Objects.SurvivorStatSettings.Characters, Id 로 찾음)이 정한다.
	// 시작 무기 = 그 계열의 첫 공격 무기 (A_<계열>_1)
	using FStat = TPair<FName, float>;
	auto AddCharacter = [this](const TCHAR* Id, const FText& Name, const FText& Subtitle, const FText& Description,
		const TCHAR* StartingWeapon, std::initializer_list<FStat> InStats) -> FSurvivorCharacterDefinition&
	{
		FSurvivorCharacterDefinition& Character = Characters.AddDefaulted_GetRef();
		Character.Id = Id;
		Character.DisplayName = Name;
		Character.Subtitle = Subtitle;
		Character.Description = Description;
		Character.StartingWeapons.Add(StartingWeapon);
		for (const FStat& Stat : InStats)
		{
			Character.Stats.Add(Stat.Key, Stat.Value);
		}
		return Character;
	};

	// ===== 윗줄: 근접 =====

	AddCharacter(TEXT("Knight"), LOCTEXT("Knight", "기사"), LOCTEXT("KnightSub", "근접 · 균형"),
		LOCTEXT("KnightDesc", "균형 잡힌 기사. 체력과 방어력이 조금 높고 체력이 천천히 회복된다."), TEXT("A_OneHandSword_1"),
		{ FStat(SurvivorStats::MaxHealth(), 110.f), FStat(SurvivorStats::Defense(), 1.f), FStat(SurvivorStats::MoveSpeed(), 500.f),
		  FStat(SurvivorStats::HealthRegen(), 0.3f) });

	AddCharacter(TEXT("Assassin"), LOCTEXT("Assassin", "암살자"), LOCTEXT("AssassinSub", "근접 · 속도"),
		LOCTEXT("AssassinDesc", "재빠른 암살자. 가장 빠르고 공격 속도와 회피가 높지만 체력이 낮다."), TEXT("A_Dagger_1"),
		{ FStat(SurvivorStats::MaxHealth(), 80.f), FStat(SurvivorStats::MoveSpeed(), 560.f), FStat(SurvivorStats::AttackSpeed(), 0.1f),
		  FStat(SurvivorStats::Dodge(), 0.1f) });

	AddCharacter(TEXT("Duelist"), LOCTEXT("Duelist", "검객"), LOCTEXT("DuelistSub", "근접 · 치명타"),
		LOCTEXT("DuelistDesc", "날랜 검객. 공격 속도와 치명타 피해가 높지만 조금 느리다."), TEXT("A_Scimitar_1"),
		{ FStat(SurvivorStats::MaxHealth(), 105.f), FStat(SurvivorStats::MoveSpeed(), 490.f), FStat(SurvivorStats::AttackSpeed(), 0.08f),
		  FStat(SurvivorStats::CritDamage(), 0.7f) });

	AddCharacter(TEXT("Mercenary"), LOCTEXT("Mercenary", "용병"), LOCTEXT("MercenarySub", "근접 · 방어"),
		LOCTEXT("MercenaryDesc", "단단한 용병. 느리지만 체력과 방어력이 높고 잘 밀리지 않는다."), TEXT("A_TwoHandSword_1"),
		{ FStat(SurvivorStats::MaxHealth(), 135.f), FStat(SurvivorStats::Defense(), 2.f), FStat(SurvivorStats::MoveSpeed(), 460.f),
		  FStat(SurvivorStats::HealthRegen(), 0.2f), FStat(SurvivorStats::KnockbackResistance(), 0.3f) });

	AddCharacter(TEXT("Berserker"), LOCTEXT("Berserker", "광전사"), LOCTEXT("BerserkerSub", "근접 · 공격"),
		LOCTEXT("BerserkerDesc", "거친 광전사. 공격력과 치명타 피해가 높지만 조금 느리다."), TEXT("A_TwoHandMace_1"),
		{ FStat(SurvivorStats::MaxHealth(), 120.f), FStat(SurvivorStats::Attack(), 12.f), FStat(SurvivorStats::CritDamage(), 0.75f),
		  FStat(SurvivorStats::MoveSpeed(), 480.f) });

	// ===== 아랫줄: 원거리 · 마법 =====

	AddCharacter(TEXT("Archer"), LOCTEXT("Archer", "궁수"), LOCTEXT("ArcherSub", "원거리 · 치명타"),
		LOCTEXT("ArcherDesc", "날렵한 궁수. 체력은 낮지만 빠르고 치명타가 잘 터진다."), TEXT("A_Bow_1"),
		{ FStat(SurvivorStats::MaxHealth(), 85.f), FStat(SurvivorStats::MoveSpeed(), 530.f), FStat(SurvivorStats::CritChance(), 0.12f),
		  FStat(SurvivorStats::AttackSpeed(), 0.05f) });

	AddCharacter(TEXT("Gunner"), LOCTEXT("Gunner", "총잡이"), LOCTEXT("GunnerSub", "원거리 · 넉백"),
		LOCTEXT("GunnerDesc", "거친 총잡이. 적을 멀리 밀어내고 치명타가 잘 터지지만 체력이 낮다."), TEXT("A_Shotgun_1"),
		{ FStat(SurvivorStats::MaxHealth(), 90.f), FStat(SurvivorStats::MoveSpeed(), 510.f), FStat(SurvivorStats::CritChance(), 0.1f),
		  FStat(SurvivorStats::KnockbackPower(), 0.3f) });

	AddCharacter(TEXT("Sorcerer"), LOCTEXT("Sorcerer", "마법사"), LOCTEXT("SorcererSub", "마법 · 범위"),
		LOCTEXT("SorcererDesc", "범위 마법사. 공격 범위가 넓고 쿨타임이 짧으며 경험치를 더 얻는다."), TEXT("A_Staff_1"),
		{ FStat(SurvivorStats::MaxHealth(), 90.f), FStat(SurvivorStats::AreaSize(), 0.15f), FStat(SurvivorStats::CooldownReduction(), 0.05f),
		  FStat(SurvivorStats::ExpGain(), 1.1f) });

	AddCharacter(TEXT("Warlock"), LOCTEXT("Warlock", "흑마법사"), LOCTEXT("WarlockSub", "마법 · 피해"),
		LOCTEXT("WarlockDesc", "어둠의 마법사. 피해가 높고 쿨타임이 짧지만 체력이 조금 낮다."), TEXT("A_Tome_1"),
		{ FStat(SurvivorStats::MaxHealth(), 90.f), FStat(SurvivorStats::DamageBonus(), 0.1f), FStat(SurvivorStats::CooldownReduction(), 0.08f) });

	AddCharacter(TEXT("Elementalist"), LOCTEXT("Elementalist", "원소술사"), LOCTEXT("ElementalistSub", "마법 · 회복"),
		LOCTEXT("ElementalistDesc", "원소술사. 공격 범위가 넓고 체력이 빨리 회복되지만 조금 느리다."), TEXT("A_ElementalStone_1"),
		{ FStat(SurvivorStats::MaxHealth(), 100.f), FStat(SurvivorStats::MoveSpeed(), 490.f), FStat(SurvivorStats::AreaSize(), 0.12f),
		  FStat(SurvivorStats::HealthRegen(), 0.4f) });
}

float FSurvivorCharacterDefinition::GetStartingStat(FName StatId) const
{
	const FSurvivorStatDefinition* Definition = USurvivorStatSettings::Get()->FindStat(StatId);
	const float* Value = Stats.Find(StatId);
	const float Raw = Value ? *Value : (Definition ? Definition->DefaultValue : 0.f);
	return Definition ? Definition->Clamp(Raw) : Raw;
}

const FSurvivorStatDefinition* USurvivorStatSettings::FindStat(FName StatId) const
{
	return StatDefinitions.FindByPredicate([StatId](const FSurvivorStatDefinition& Definition)
	{
		return Definition.Id == StatId;
	});
}

FText USurvivorStatSettings::GetStatDisplayName(FName StatId) const
{
	const FSurvivorStatDefinition* Definition = FindStat(StatId);
	return Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName : FText::FromName(StatId);
}

FText USurvivorStatSettings::FormatStatValue(FName StatId, float Value) const
{
	const FSurvivorStatDefinition* Definition = FindStat(StatId);
	FNumberFormattingOptions Options;
	Options.UseGrouping = false;
	Options.MinimumFractionalDigits = 0;
	if (Definition && Definition->bDisplayAsPercent)
	{
		Options.MaximumFractionalDigits = 1;
		return FText::Format(LOCTEXT("StatPercentValue", "{0}%"), FText::AsNumber(Value * 100.f, &Options));
	}
	Options.MaximumFractionalDigits = 2;
	return FText::AsNumber(Value, &Options);
}

const FSurvivorCharacterDefinition* USurvivorStatSettings::FindCharacter(FName CharacterId) const
{
	return Characters.FindByPredicate([CharacterId](const FSurvivorCharacterDefinition& Definition)
	{
		return Definition.Id == CharacterId;
	});
}

#undef LOCTEXT_NAMESPACE
