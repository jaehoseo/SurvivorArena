// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SurvivorCameraOcclusionComponent.generated.h"

class UMaterial;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMaterialParameterCollection;
class UStaticMeshComponent;

/** 반투명으로 바꿔 둔 장애물 하나 */
USTRUCT()
struct FSurvivorFadedOccluder
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TWeakObjectPtr<UStaticMeshComponent> Component;

	/** 바꾸기 전 머티리얼 (칸마다). 되돌릴 때 쓴다 */
	UPROPERTY(Transient)
	TArray<UMaterialInterface*> OriginalMaterials;

	/** 칸마다 반투명 머티리얼. nullptr = 그 칸은 그대로 둔다 (스스로 뚫는 나무/풀 머티리얼) */
	UPROPERTY(Transient)
	TArray<UMaterialInstanceDynamic*> FadeMaterials;

	/** 0 = 원래 머티리얼, 1 = 완전히 흐려짐 */
	float Fade = 0.f;

	/** 마지막으로 머티리얼에 넣은 Fade (같으면 다시 넣지 않는다) */
	float AppliedFade = -1.f;

	/** 이번 프레임에 카메라를 가렸는지 */
	bool bOccluding = false;

	/** 반투명 머티리얼을 끼워 둔 상태인지 */
	bool bApplied = false;
};

/**
 * 카메라와 플레이어 사이를 가리는 장애물을 투명하게 한다 (플레이어 캐릭터에 붙는다). 카메라가 갱신된 뒤(TG_PostUpdateWork) 매 프레임.
 *
 * - (선택) 스스로 뚫는 나무/풀 머티리얼 (SelfDitheringMaterials 를 바탕으로 한 것): 머티리얼이 직접 카메라→플레이어 선 근처를 디더로 뚫는다.
 *   PlayerParameterCollection 을 정하면 매 프레임 PlayerPosition(카메라 기준 플레이어 위치, a = -1/거리²) / AbsolutePlayerPosition 을 넣고,
 *   처음에 FoliageDissolveDistance / CharacterDissolveDistance 를 넣는다. 기본값은 비어 있다 (그런 머티리얼이 없다).
 * - 그 밖의 정적 메시 (바위, 폐허, 벽 ...): 카메라→플레이어 구 스윕(WorldStatic / WorldDynamic)에 걸리면 그 메시의 머티리얼을
 *   OccluderMaterial(M_Occluder: 반투명, 라이팅 받음) 동적 인스턴스로 바꾸고 FadeTime 동안 OccluderOpacity 까지 흐려지게 한다.
 *   스윕은 플레이어 몸 앞(캡슐 반경 + ProbeRadius + PlayerClearance)에서 멈춘다: 플레이어가 닿아 있는 옆/앞의 벽은 가리는 게 아니다.
 *   원래 머티리얼의 무늬/노멀 2D 텍스처 파라미터(AlbedoParameterPrefixes / NormalParameterPrefixes 로 시작하는 이름)를 옮겨 넣어
 *   모양과 무늬는 그대로 보인다 (인스턴스가 바꾼 값 먼저, 엔진 기본 텍스처는 건너뜀, 층 이름 G/B 는 버텍스 페인트 층).
 *   같은 층의 "<무늬 이름> Color" 또는 Tint 를 Tint 에 곱한다. 무늬 텍스처가 없으면 OccluderFallbackColor.
 *   더 이상 가리지 않으면 다시 FadeTime 동안 돌아오고 원래 머티리얼로 되돌린다.
 * - 대상이 아닌 것: 충돌이 없는 메시(스윕에 안 걸림), 인스턴스 메시/폴리지(한 컴포넌트가 여러 개를 그린다), 폰(플레이어/몬스터)
 */
UCLASS(ClassGroup = (Survivor), meta = (BlueprintSpawnableComponent))
class SURVIVORARENA_API USurvivorCameraOcclusionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USurvivorCameraOcclusionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- (선택) 스스로 뚫는 나무/풀 ---
	/** 플레이어 MPC (PlayerPosition / AbsolutePlayerPosition / FoliageDissolveDistance / CharacterDissolveDistance). 비우면 쓰지 않는다 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion|Foliage")
	TSoftObjectPtr<UMaterialParameterCollection> PlayerParameterCollection;

	/** 나무/풀이 카메라→플레이어 선에서 이 거리 안을 뚫는다 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion|Foliage", meta = (ClampMin = "0.0", Units = "cm"))
	float FoliageDissolveDistance = 300.f;

	/** 카메라에 이 거리보다 가까운 캐릭터는 디더로 흐려진다 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion|Foliage", meta = (ClampMin = "0.0", Units = "cm"))
	float CharacterDissolveDistance = 150.f;

	/** 이 머티리얼들을 바탕으로 한 칸은 머티리얼이 스스로 뚫으므로 반투명으로 바꾸지 않는다 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion|Foliage")
	TArray<TSoftObjectPtr<UMaterialInterface>> SelfDitheringMaterials;

	// --- 그 밖의 장애물 ---
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion")
	bool bFadeOccluders = true;

	/**
	 * 가린 메시에 씌울 반투명 머티리얼. 쓰는 파라미터: Albedo / Normal (텍스처), Tint, Opacity, Roughness
	 * (기본 M_Occluder, Tools/Common/import_common_art.py 가 만든다: 색 = Albedo × Tint, 불투명도 = Opacity)
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion")
	TSoftObjectPtr<UMaterialInterface> OccluderMaterial;

	/** 원래 머티리얼에서 무늬 텍스처 파라미터를 찾을 이름 앞부분 (앞에 있는 것부터) */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion")
	TArray<FString> AlbedoParameterPrefixes;

	/** 원래 머티리얼에서 노멀 텍스처 파라미터를 찾을 이름 앞부분 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion")
	TArray<FString> NormalParameterPrefixes;

	/** 다 흐려졌을 때 불투명도 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OccluderOpacity = 0.25f;

	/** 흐려진 메시의 색 (Tint, 원래 색에 곱한다) */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion")
	FLinearColor OccluderTint = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, Category = "Occlusion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OccluderRoughness = 0.8f;

	/** 흐려지거나 돌아오는 데 걸리는 시간 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion", meta = (ClampMin = "0.0", Units = "s"))
	float FadeTime = 0.2f;

	/** 카메라→플레이어 검사 구의 반지름. 플레이어 캡슐 반경(30)보다 작아야 몸에 닿은 옆 벽이 걸리지 않는다 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion", meta = (ClampMin = "0.0", Units = "cm"))
	float ProbeRadius = 20.f;

	/** 검사를 플레이어 몸(캡슐 반경 + ProbeRadius)에서 이만큼 더 앞에서 멈춘다. 플레이어가 닿아 있는 벽은 가리는 것으로 보지 않는다 */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion", meta = (ClampMin = "0.0", Units = "cm"))
	float PlayerClearance = 10.f;

	/** 원래 머티리얼에서 무늬 텍스처를 못 찾았을 때 흐려진 메시의 색 (반투명 머티리얼의 기본 텍스처가 흰색이라 그대로면 하얗게 보인다) */
	UPROPERTY(EditDefaultsOnly, Category = "Occlusion")
	FLinearColor OccluderFallbackColor = FLinearColor(0.35f, 0.35f, 0.35f, 1.f);

private:
	/** 지금 카메라 위치와 플레이어(캡슐 가운데) 위치. 로컬 플레이어가 조종하지 않으면 false */
	bool GetViewPoints(FVector& OutCameraLocation, FVector& OutPlayerLocation) const;

	/** PlayerParameterCollection 에 플레이어 위치를 넣는다 */
	void UpdateParameterCollection(const FVector& CameraLocation, const FVector& PlayerLocation) const;

	/** 지금 가리는 메시에 bOccluding 표시 (처음 가리는 메시는 Occluders 에 넣는다) */
	void FindOccluders(const FVector& CameraLocation, const FVector& PlayerLocation);

	/** 흐려짐을 진행하고, 다 돌아온 메시는 원래 머티리얼로 되돌려 뺀다 */
	void UpdateFades(float DeltaTime);

	/** 칸마다 반투명 머티리얼을 만든다. 바꿀 칸이 하나도 없으면 false */
	bool InitOccluder(FSurvivorFadedOccluder& Occluder, UStaticMeshComponent* Mesh);

	bool IsSelfDithering(const UMaterialInterface* Material) const;
	void ApplyFade(FSurvivorFadedOccluder& Occluder);
	void Restore(FSurvivorFadedOccluder& Occluder);
	void RestoreAll();

	UPROPERTY(Transient)
	UMaterialParameterCollection* LoadedCollection = nullptr;

	UPROPERTY(Transient)
	UMaterialInterface* LoadedOccluderMaterial = nullptr;

	UPROPERTY(Transient)
	TArray<UMaterial*> SelfDitheringBaseMaterials;

	UPROPERTY(Transient)
	TArray<FSurvivorFadedOccluder> Occluders;

	/** 걸렸지만 바꿀 칸이 없던 메시 (매번 다시 살피지 않게) */
	TSet<TWeakObjectPtr<UStaticMeshComponent>> IgnoredMeshes;
};
