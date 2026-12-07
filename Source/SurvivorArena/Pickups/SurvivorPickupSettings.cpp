// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorPickupSettings.h"

USurvivorPickupSettings::USurvivorPickupSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("SurvivorPickups");

	SpriteMaterial = FSoftObjectPath(TEXT("/Paper2D/TranslucentUnlitSpriteMaterial.TranslucentUnlitSpriteMaterial"));

	// 경험치 보석 그림 (Tools/Common/make_pickup_icons.py): 파랑 / 초록 / 보라. 그림에 테두리(어두운 윤곽 + 밝은 선 + 빛무리)가 있고
	// 보석은 판의 약 80% → 보석 자체는 약 45/55/75cm
	auto AddTier = [this](int32 MinExp, const TCHAR* Texture, float Size)
	{
		FSurvivorExpGemTier& Tier = ExpGemTiers.AddDefaulted_GetRef();
		Tier.MinExp = MinExp;
		Tier.Texture = FSoftObjectPath(Texture);
		Tier.Size = Size;
	};
	AddTier(1, TEXT("/Game/Art/Common/Icons/Pickups/T_Pickup_Gem_1.T_Pickup_Gem_1"), 55.f);
	AddTier(5, TEXT("/Game/Art/Common/Icons/Pickups/T_Pickup_Gem_2.T_Pickup_Gem_2"), 67.f);
	AddTier(50, TEXT("/Game/Art/Common/Icons/Pickups/T_Pickup_Gem_3.T_Pickup_Gem_3"), 92.f);

	ExpPickupSound = FSoftObjectPath(TEXT("/Game/Art/Common/Sounds/SFX/S_Pickup_Gem.S_Pickup_Gem"));

	MagnetTexture = FSoftObjectPath(TEXT("/Game/Art/Common/Icons/Pickups/T_Pickup_Magnet.T_Pickup_Magnet"));
	MagnetPickupSound = FSoftObjectPath(TEXT("/Game/Art/Common/Sounds/SFX/S_Pickup_Magnet.S_Pickup_Magnet"));

	FoodTexture = FSoftObjectPath(TEXT("/Game/Art/Common/Icons/Pickups/T_Pickup_Food.T_Pickup_Food"));
	FoodPickupSound = FSoftObjectPath(TEXT("/Game/Art/Common/Sounds/SFX/S_Pickup_Food.S_Pickup_Food"));

	// 보물 상자: KayKit Dungeon 금 상자 (CC0, 160 x 125 x 104cm, Tools/ArtImport/import_lowpoly.py dungeon) × ChestMeshScale
	ChestMesh = FSoftObjectPath(TEXT("/Game/Art/LowPoly/KayKit/Dungeon/chest_gold.chest_gold"));

	auto MakeEffect = [](const TCHAR* Path, float Scale, const FVector& Offset)
	{
		FSurvivorChestEffect Effect;
		Effect.Effect = FSoftObjectPath(Path);
		Effect.Scale = Scale;
		Effect.Offset = Offset;
		return Effect;
	};
	// 빛기둥 (보스 성소와 같은 것) + 별 반짝이 + 금빛 빛무리
	ChestIdleEffects.Add(MakeEffect(TEXT("/Game/ParagonMinions/FX/Particles/PlayerBuffs/P_CarriedBuff_GroundPickup_Gold.P_CarriedBuff_GroundPickup_Gold"), 1.f, FVector::ZeroVector));
	ChestIdleEffects.Add(MakeEffect(TEXT("/Game/ParagonSparrow/FX/Particles/Sparrow/Skins/Rogue/P_GoldEnergy.P_GoldEnergy"), 2.f, FVector(0.f, 0.f, 80.f)));
	ChestIdleEffects.Add(MakeEffect(TEXT("/Game/ParagonMinions/FX/Particles/PlayerBuffs/P_DroppedBuff_GoldBuff.P_DroppedBuff_GoldBuff"), 2.f, FVector(0.f, 0.f, 60.f)));
	// 튀어나올 때 / 열 때: 금빛 섬광
	ChestAppearEffects.Add(MakeEffect(TEXT("/Game/ParagonMinions/FX/Particles/PlayerBuffs/P_CarriedBuff_Received_Gold.P_CarriedBuff_Received_Gold"), 2.5f, FVector(0.f, 0.f, 80.f)));
	ChestOpenEffects.Add(MakeEffect(TEXT("/Game/ParagonShinbi/FX/Particles/Abilities/CirclingWolves/FX/P_Mudang_Lens_Flares.P_Mudang_Lens_Flares"), 2.5f, FVector(0.f, 0.f, 80.f)));
	ChestOpenEffects.Add(MakeEffect(TEXT("/Game/ParagonMinions/FX/Particles/PlayerBuffs/P_CarriedBuff_Received_Gold.P_CarriedBuff_Received_Gold"), 3.5f, FVector(0.f, 0.f, 100.f)));

	ChestAppearSound = FSoftObjectPath(TEXT("/Game/Art/Common/Sounds/SFX/S_Chest_Appear.S_Chest_Appear"));
	ChestOpenSound = FSoftObjectPath(TEXT("/Game/Art/Common/Sounds/SFX/S_Chest_Open.S_Chest_Open"));
	ChestRewardRevealSound = FSoftObjectPath(TEXT("/Game/Art/Common/Sounds/SFX/S_Reward_Card.S_Reward_Card"));
	ChestRewardCompleteSound = FSoftObjectPath(TEXT("/Game/Art/Common/Sounds/SFX/S_Reward_Complete.S_Reward_Complete"));
}

const FSurvivorExpGemTier* USurvivorPickupSettings::FindExpGemTier(int32 Amount) const
{
	const FSurvivorExpGemTier* Best = nullptr;
	const FSurvivorExpGemTier* Smallest = nullptr;
	for (const FSurvivorExpGemTier& Tier : ExpGemTiers)
	{
		if (!Smallest || Tier.MinExp < Smallest->MinExp)
		{
			Smallest = &Tier;
		}
		if (Tier.MinExp <= Amount && (!Best || Tier.MinExp > Best->MinExp))
		{
			Best = &Tier;
		}
	}
	return Best ? Best : Smallest;
}
