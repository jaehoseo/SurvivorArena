// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPath.h"
#include "SurvivorPickupSettings.generated.h"

/** 경험치 보석 한 단계. 보석에 든 경험치 양에 따라 그림/크기가 다르다 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorExpGemTier
{
	GENERATED_BODY()

	/** 경험치가 이 양 이상이면 이 단계 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "1"))
	int32 MinExp = 1;

	/** 그림 (Texture2D, 늘 카메라를 향하는 판으로 그린다) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (AllowedClasses = "Texture2D"))
	FSoftObjectPath Texture;

	/** 화면에 보이는 크기 (그림 한 변, cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "1.0", Units = "cm"))
	float Size = 45.f;
};

/** 보물 상자에 붙이는 이펙트 하나 (나이아가라 또는 캐스케이드) */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorChestEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chest", meta = (AllowedClasses = "NiagaraSystem,ParticleSystem"))
	FSoftObjectPath Effect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chest", meta = (ClampMin = "0.01"))
	float Scale = 1.f;

	/** 상자 바닥 가운데 기준 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chest")
	FVector Offset = FVector::ZeroVector;
};

/**
 * 몬스터가 떨어뜨리는 아이템 (경험치 보석 / 자석 / 음식) 과 보스의 보물 상자. 에디터의 [프로젝트 세팅 > 게임 > Survivor Pickups] 에서 바꿀 수 있고,
 * Config/DefaultGame.ini 의 [/Script/SurvivorArena.SurvivorPickupSettings] 섹션에 저장된다.
 *
 * - 몬스터를 잡으면 그 자리에 경험치 보석 (몬스터 경험치만큼, 양에 따라 ExpGemTiers 그림). 확률로 자석 / 음식도 떨어진다.
 * - 플레이어가 AttractRadius 안으로 들어오면 아이템이 살짝 튀었다가 플레이어에게 빨려 오고, CollectRadius 안에 닿으면 얻는다.
 * - 자석: 맵에 있는 모든 경험치 보석이 빨려 온다. 음식: 체력 FoodHealAmount 회복.
 * - 그림(/Game/Art/Common/Icons/Pickups, Tools/Common/make_pickup_icons.py)을 Paper2D 반투명 스프라이트 머티리얼(SpriteMaterial)로 카메라를 향하는 판에 그린다.
 * - 보물 상자 (ASurvivorTreasureChest): 스테이지를 끝내지 않는 보스를 잡으면 그 자리에 나타난다. 빨려 오지 않고 플레이어가 닿아야 열리며,
 *   열면 게임을 멈추고 무작위 강화 ChestRewardCount 개를 받는다 (ASurvivorPlayerController::OpenTreasureChest).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Survivor Pickups"))
class SURVIVORARENA_API USurvivorPickupSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USurvivorPickupSettings();

	static const USurvivorPickupSettings* Get() { return GetDefault<USurvivorPickupSettings>(); }

	/** 경험치 양에 맞는 보석 단계 (MinExp 가 가장 큰 것 중 Amount 이하). 없으면 nullptr */
	const FSurvivorExpGemTier* FindExpGemTier(int32 Amount) const;

	// --- 줍기 ---
	/** 플레이어(캡슐 가운데)와의 수평 거리가 이 안이면 아이템이 플레이어에게 빨려 온다 */
	UPROPERTY(Config, EditAnywhere, Category = "Collect", meta = (ClampMin = "0.0", Units = "cm"))
	float AttractRadius = 300.f;

	/** 플레이어와의 수평 거리가 이 안이면 닿은 것 (얻는다) */
	UPROPERTY(Config, EditAnywhere, Category = "Collect", meta = (ClampMin = "1.0", Units = "cm"))
	float CollectRadius = 70.f;

	/** 플레이어와 높이 차이가 이보다 크면 빨려 오지도, 닿지도 않는다 (다른 층/절벽 아래) */
	UPROPERTY(Config, EditAnywhere, Category = "Collect", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxHeightDifference = 400.f;

	/** 빨려 오기 시작할 때 플레이어 반대쪽으로 튀는 속도 (cm/s) */
	UPROPERTY(Config, EditAnywhere, Category = "Collect", meta = (ClampMin = "0.0"))
	float AttractKickSpeed = 400.f;

	/** 빨려 오는 가속도 (cm/s²) */
	UPROPERTY(Config, EditAnywhere, Category = "Collect", meta = (ClampMin = "1.0"))
	float AttractAcceleration = 5000.f;

	/** 빨려 오는 최고 속도 (cm/s) */
	UPROPERTY(Config, EditAnywhere, Category = "Collect", meta = (ClampMin = "1.0"))
	float MaxAttractSpeed = 3500.f;

	// --- 놓기 ---
	/** 떨어질 때 몬스터 자리에서 흩어지는 거리 (최대) */
	UPROPERTY(Config, EditAnywhere, Category = "Drop", meta = (ClampMin = "0.0", Units = "cm"))
	float DropScatter = 50.f;

	/** 그림 아래쪽과 땅 사이 */
	UPROPERTY(Config, EditAnywhere, Category = "Drop", meta = (ClampMin = "0.0", Units = "cm"))
	float GroundClearance = 10.f;

	/** 자석/음식이 위아래로 떠다니는 폭 (경험치 보석은 가만히 있다) */
	UPROPERTY(Config, EditAnywhere, Category = "Drop", meta = (ClampMin = "0.0", Units = "cm"))
	float ItemBobHeight = 8.f;

	/** 자석/음식이 떠다니는 주기 */
	UPROPERTY(Config, EditAnywhere, Category = "Drop", meta = (ClampMin = "0.1", Units = "s"))
	float ItemBobPeriod = 2.f;

	/** 아이템 그림을 그리는 머티리얼과 텍스처 파라미터 이름 (기본: Paper2D 반투명 스프라이트 머티리얼의 SpriteTexture) */
	UPROPERTY(Config, EditAnywhere, Category = "Drop", meta = (AllowedClasses = "MaterialInterface"))
	FSoftObjectPath SpriteMaterial;

	UPROPERTY(Config, EditAnywhere, Category = "Drop")
	FName SpriteTextureParameter = TEXT("SpriteTexture");

	// --- 경험치 보석 ---
	/** 경험치 양에 따른 그림/크기 (MinExp 순서 상관없음) */
	UPROPERTY(Config, EditAnywhere, Category = "Experience")
	TArray<FSurvivorExpGemTier> ExpGemTiers;

	/**
	 * 맵에 둘 수 있는 경험치 보석 수. 넘으면 새 경험치는 떨어진 자리 ExpGemMergeRadius 안의 보석에 더하고 (보석이 커진다),
	 * 그런 보석이 없으면 플레이어에게서 가장 먼 보석을 거둬 그 경험치까지 떨어진 자리에 새 보석으로 놓는다
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Experience", meta = (ClampMin = "1"))
	int32 MaxExpGems = 400;

	/** 보석이 MaxExpGems 개를 넘었을 때 새 경험치를 합칠 수 있는 거리 (cm, 떨어진 자리에서 수평) */
	UPROPERTY(Config, EditAnywhere, Category = "Experience", meta = (ClampMin = "0.0", Units = "cm"))
	float ExpGemMergeRadius = 500.f;

	UPROPERTY(Config, EditAnywhere, Category = "Experience", meta = (AllowedClasses = "SoundBase"))
	FSoftObjectPath ExpPickupSound;

	UPROPERTY(Config, EditAnywhere, Category = "Experience", meta = (ClampMin = "0.0"))
	float ExpPickupSoundVolume = 0.6f;

	/** 보석을 한꺼번에 먹을 때 소리가 겹치지 않게 (이 간격보다 자주 내지 않는다) */
	UPROPERTY(Config, EditAnywhere, Category = "Experience", meta = (ClampMin = "0.0", Units = "s"))
	float MinExpPickupSoundInterval = 0.06f;

	// --- 자석 ---
	/** 몬스터 한 마리를 잡을 때 자석이 떨어질 확률 (0~1, 0.001 = 0.1%) */
	UPROPERTY(Config, EditAnywhere, Category = "Magnet", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MagnetDropChance = 0.001f;

	UPROPERTY(Config, EditAnywhere, Category = "Magnet", meta = (AllowedClasses = "Texture2D"))
	FSoftObjectPath MagnetTexture;

	UPROPERTY(Config, EditAnywhere, Category = "Magnet", meta = (ClampMin = "1.0", Units = "cm"))
	float MagnetSize = 75.f;

	UPROPERTY(Config, EditAnywhere, Category = "Magnet", meta = (AllowedClasses = "SoundBase"))
	FSoftObjectPath MagnetPickupSound;

	// --- 음식 ---
	/** 몬스터 한 마리를 잡을 때 음식이 떨어질 확률 (0~1, 0.001 = 0.1%) */
	UPROPERTY(Config, EditAnywhere, Category = "Food", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FoodDropChance = 0.001f;

	/** 먹으면 회복하는 체력 */
	UPROPERTY(Config, EditAnywhere, Category = "Food", meta = (ClampMin = "0.0"))
	float FoodHealAmount = 50.f;

	UPROPERTY(Config, EditAnywhere, Category = "Food", meta = (AllowedClasses = "Texture2D"))
	FSoftObjectPath FoodTexture;

	UPROPERTY(Config, EditAnywhere, Category = "Food", meta = (ClampMin = "1.0", Units = "cm"))
	float FoodSize = 80.f;

	UPROPERTY(Config, EditAnywhere, Category = "Food", meta = (AllowedClasses = "SoundBase"))
	FSoftObjectPath FoodPickupSound;

	// --- 보물 상자 (보스) ---
	/** 열면 받는 무작위 강화 수 */
	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "1", ClampMax = "20"))
	int32 ChestRewardCount = 5;

	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (AllowedClasses = "StaticMesh"))
	FSoftObjectPath ChestMesh;

	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.01"))
	float ChestMeshScale = 1.2f;

	/** 보스가 쓰러진 뒤 상자가 튀어나오기까지 (죽는 모션을 먼저 보여준다) */
	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.0", Units = "s"))
	float ChestAppearDelay = 0.8f;

	/** 튀어나오는 연출 시간 (땅에서 솟으며 커졌다가 제 크기로) */
	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.05", Units = "s"))
	float ChestAppearTime = 0.6f;

	/** 상자 바닥이 땅에서 뜬 높이 (위아래로 떠다니는 가운데) */
	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.0", Units = "cm"))
	float ChestHoverHeight = 25.f;

	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.0", Units = "cm"))
	float ChestBobHeight = 12.f;

	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.1", Units = "s"))
	float ChestBobPeriod = 2.4f;

	/** 제자리에서 도는 속도 (도/초) */
	UPROPERTY(Config, EditAnywhere, Category = "Chest")
	float ChestSpinSpeed = 30.f;

	/** 플레이어(캡슐 가운데)와 상자 가운데의 수평 거리가 이 안이면 닿은 것 */
	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "1.0", Units = "cm"))
	float ChestContactRadius = 170.f;

	/** 닿은 뒤 보상 창이 뜨기까지 (여는 연출, 그동안 플레이어 무적) */
	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.0", Units = "s"))
	float ChestOpenDelay = 0.6f;

	/** 상자를 비추는 빛 (밝기가 맥박처럼 오르내린다) */
	UPROPERTY(Config, EditAnywhere, Category = "Chest")
	FLinearColor ChestLightColor = FLinearColor(1.f, 0.72f, 0.3f, 1.f);

	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.0"))
	float ChestLightIntensity = 8000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.0", Units = "cm"))
	float ChestLightRadius = 900.f;

	/** 빛 밝기가 흔들리는 비율 (0 = 일정) */
	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ChestLightPulse = 0.35f;

	/** 놓여 있는 동안 계속 도는 이펙트 (빛기둥, 반짝이, 빛무리). 한 번 재생하고 끝나는 이펙트는 다시 켠다 */
	UPROPERTY(Config, EditAnywhere, Category = "Chest")
	TArray<FSurvivorChestEffect> ChestIdleEffects;

	/** 상자가 튀어나올 때 */
	UPROPERTY(Config, EditAnywhere, Category = "Chest")
	TArray<FSurvivorChestEffect> ChestAppearEffects;

	/** 상자를 열 때 */
	UPROPERTY(Config, EditAnywhere, Category = "Chest")
	TArray<FSurvivorChestEffect> ChestOpenEffects;

	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (AllowedClasses = "SoundBase"))
	FSoftObjectPath ChestAppearSound;

	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (AllowedClasses = "SoundBase"))
	FSoftObjectPath ChestOpenSound;

	/** 보상 창에서 강화가 한 줄씩 나타날 때 */
	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (AllowedClasses = "SoundBase"))
	FSoftObjectPath ChestRewardRevealSound;

	/** 보상 창에서 모두 나타났을 때 */
	UPROPERTY(Config, EditAnywhere, Category = "Chest", meta = (AllowedClasses = "SoundBase"))
	FSoftObjectPath ChestRewardCompleteSound;
};
