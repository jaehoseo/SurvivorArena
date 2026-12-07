// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "UObject/SoftObjectPtr.h"
#include "SurvivorMinimapWidget.generated.h"

class ASurvivorMonsterSpawner;
class UTexture2D;
class UWorld;

/** 미니맵 표시 종류 */
enum class ESurvivorMinimapMarker : uint8
{
	Magnet,
	Food,
	Chest,
	Altar,
	DormantAltar,
	Boss,
};

/** 미니맵 표시 하나 (이번 프레임) */
struct FSurvivorMinimapMarker
{
	FVector Location = FVector::ZeroVector;
	ESurvivorMinimapMarker Kind = ESurvivorMinimapMarker::Magnet;
};

/**
 * 맵 하나의 미리 만든 미니맵 지형 그림. 맵 스크립트(Tools/ArtImport/lowpoly_map.py, realistic_map.py)가 위에서 찍고
 * WorldMin / WorldSize 와 함께 아트 스타일 파일에 적는다 (맵이 바뀌면 다시 찍는다).
 */
USTRUCT(BlueprintType)
struct SURVIVORARENA_API FSurvivorMinimapImage
{
	GENERATED_BODY()

	/** 이 그림을 쓰는 맵 (퍼시스턴트 레벨) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	TSoftObjectPtr<UWorld> Map;

	/** 지형 그림. 위쪽 = 월드 +X, 오른쪽 = 월드 +Y */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	TSoftObjectPtr<UTexture2D> Texture;

	/** 그림이 덮는 월드 범위의 최소 모서리 (cm): 그림 아래쪽 가장자리 = X, 왼쪽 가장자리 = Y. 월드 원점 이동 전 좌표 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	FVector2D WorldMin = FVector2D::ZeroVector;

	/** 그림 한 변이 덮는 월드 길이 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap", meta = (ClampMin = "1.0"))
	float WorldSize = 0.f;
};

/**
 * 미니맵 (HUD 오른쪽 아래). 플레이어가 가운데, 카메라가 보는 쪽이 위 (bRotateWithCamera).
 * - 표시 범위: 가운데에서 가장자리까지 = 몬스터 최대 스폰 거리(Survivor Monsters > MaxSpawnDistance) × DisplayRangeScale
 * - 지형: 맵별로 미리 구운 그림(MapImages, 높낮이 명암 = 낮은 곳 어두운 회색 → 높은 곳 밝은 회색 + 비탈 음영)을
 *   플레이어 위치에 맞춰 통째로 놓고 돌린다 (위젯 밖은 잘림). 게임 중에는 지형을 재지 않는다.
 * - 표시: 플레이어(바라보는 쪽 삼각형), 아이템(자석/음식, 열지 않은 보물 상자. 경험치 보석은 빼고), 제단(보스 성소), 보스
 * - 제단/보스/열지 않은 보물 상자가 미니맵 밖이어도 최대 스폰 거리 × ArrowRangeScale 안이면 가장자리에 그쪽 방향 화살표
 * 그리기는 NativePaint 에서 직접 한다 (자식 위젯 없음).
 */
UCLASS()
class SURVIVORARENA_API USurvivorMinimapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorMinimapWidget(const FObjectInitializer& ObjectInitializer);

	float GetMapSize() const { return MapSize; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	// --- 범위 ---
	/** 미니맵 한 변 (px) */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = "64.0"))
	float MapSize = 240.f;

	/** 가운데에서 가장자리까지 = 몬스터 최대 스폰 거리 × 이 값 */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = "0.05"))
	float DisplayRangeScale = 0.7f;

	/** 제단/보스/열지 않은 보물 상자가 미니맵 밖이어도 몬스터 최대 스폰 거리 × 이 값 안이면 가장자리에 화살표 */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = "0.0"))
	float ArrowRangeScale = 1.5f;

	/** true 면 카메라가 보는 쪽이 위 (카메라를 돌리면 지도가 돈다). false 면 월드 +X 가 위 */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap")
	bool bRotateWithCamera = true;

	// --- 지형 ---
	/** 맵별 미리 구운 지형 그림. 지금 맵이 없으면 지형 없이 바탕만 그린다 */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Terrain", meta = (TitleProperty = "Map"))
	TArray<FSurvivorMinimapImage> MapImages;

	/** 지형 그림에 곱하는 색 (밝기/투명도를 다시 굽지 않고 조절) */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Terrain")
	FLinearColor TerrainTint = FLinearColor::White;

	// --- 색 / 크기 ---
	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor BackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.55f);

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor FrameColor = FLinearColor(1.f, 0.78f, 0.38f, 0.8f);

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor PlayerColor = FLinearColor(1.f, 1.f, 1.f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor MagnetColor = FLinearColor(0.35f, 0.85f, 1.f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor FoodColor = FLinearColor(0.45f, 1.f, 0.4f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor ChestColor = FLinearColor(1.f, 0.8f, 0.2f, 1.f);

	/** 깨어난 제단 (다음 보스가 나올 곳) */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor AltarColor = FLinearColor(1.f, 0.9f, 0.35f, 1.f);

	/** 잠든 제단 (맵에 배치만 되어 있는 것, 보스를 잡은 뒤 사라지기 전) */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor DormantAltarColor = FLinearColor(0.65f, 0.6f, 0.45f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor BossColor = FLinearColor(1.f, 0.15f, 0.12f, 1.f);

	/** 표시 아래에 까는 테두리 색 */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style")
	FLinearColor OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.85f);

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style", meta = (ClampMin = "1.0"))
	float PlayerMarkerSize = 9.f;

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style", meta = (ClampMin = "1.0"))
	float ItemMarkerSize = 4.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style", meta = (ClampMin = "1.0"))
	float AltarMarkerSize = 7.f;

	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style", meta = (ClampMin = "1.0"))
	float BossMarkerSize = 7.5f;

	/** 가장자리 화살표 크기 (밑변에서 끝까지) */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap|Style", meta = (ClampMin = "1.0"))
	float ArrowSize = 11.f;

private:
	/** 몬스터 최대 스폰 거리 × DisplayRangeScale (cm) */
	float GetDisplayRadius() const;
	float GetArrowRange() const;

	void GatherMarkers();

	// --- 지형 ---
	/** 지금 맵의 지형 그림을 찾아 불러온다 (월드가 바뀌었을 때만) */
	void UpdateTerrainImage();

	// --- 그리기 ---
	/** 월드 위치 → 미니맵 위젯 좌표 (가운데 = 플레이어) */
	FVector2D WorldToMap(const FVector& WorldLocation, const FVector2D& MapCenter, float PixelsPerCm) const;
	void DrawPolygon(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry, const TArray<FVector2D>& Points,
		const FLinearColor& Color) const;
	void DrawMarker(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry, const FVector2D& Position,
		ESurvivorMinimapMarker Kind, float Pulse) const;
	/** Direction(위젯 좌표 단위 벡터) 쪽을 가리키는 삼각형 */
	void DrawTriangle(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry, const FVector2D& Tip,
		const FVector2D& Direction, float Length, float HalfWidth, const FLinearColor& Color) const;
	FLinearColor GetMarkerColor(ESurvivorMinimapMarker Kind) const;

	// --- 이번 프레임 상태 (NativeTick 에서 채우고 NativePaint 에서 읽는다) ---
	bool bHasPlayer = false;
	FVector PlayerLocation = FVector::ZeroVector;
	float PlayerYaw = 0.f;
	/** 지도 위쪽이 가리키는 월드 방향 (Yaw, 도) */
	float ViewYaw = 0.f;
	float PulseTime = 0.f;
	TArray<FSurvivorMinimapMarker> Markers;

	/** 월드 원점 이동(월드 컴포지션) 보정: 그림 좌표 = 액터 위치 + 이 값 */
	FVector WorldOriginOffset = FVector::ZeroVector;

	// --- 지형 그림 ---
	UPROPERTY(Transient)
	UTexture2D* TerrainTexture = nullptr;

	FSlateBrush TerrainBrush;
	FSlateBrush WhiteBrush;
	/** 지형 그림이 덮는 월드 범위 (FSurvivorMinimapImage 와 같음) */
	FVector2D TerrainWorldMin = FVector2D::ZeroVector;
	float TerrainWorldSize = 0.f;
	/** 지형 그림을 찾아본 월드 */
	TWeakObjectPtr<UWorld> TerrainWorld;

	TWeakObjectPtr<ASurvivorMonsterSpawner> CachedSpawner;
	float NextSpawnerSearchTime = 0.f;
};
