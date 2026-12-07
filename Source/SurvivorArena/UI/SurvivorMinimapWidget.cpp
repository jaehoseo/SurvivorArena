// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorMinimapWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SizeBox.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Monster/SurvivorBossSanctuary.h"
#include "Monster/SurvivorMonster.h"
#include "Monster/SurvivorMonsterSettings.h"
#include "Monster/SurvivorMonsterSpawner.h"
#include "Pickups/SurvivorPickup.h"
#include "Pickups/SurvivorPickupSubsystem.h"
#include "Pickups/SurvivorTreasureChest.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorMinimap, Log, All);

namespace SurvivorMinimapPrivate
{
	/** 스포너가 없을 때 다시 찾아보는 간격 (초) */
	const float SearchInterval = 2.f;

	/** 가운데가 Center 이고 꼭짓점이 Count 개인 정다각형 (첫 꼭짓점이 위) */
	void MakeRegularPolygon(const FVector2D& Center, float Radius, int32 Count, float StartAngle, TArray<FVector2D>& OutPoints)
	{
		OutPoints.Reset(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Angle = StartAngle + 2.f * PI * Index / Count;
			OutPoints.Add(Center + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius);
		}
	}
}

USurvivorMinimapWidget::USurvivorMinimapWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetClipping(EWidgetClipping::ClipToBounds);

	// 맵마다의 미니맵 그림(MapImages)은 아트 스타일 파일이 넣는다 (Tools/ArtImport/lowpoly_map.py, realistic_map.py 가 위에서 찍어 적음)
}

TSharedRef<SWidget> USurvivorMinimapWidget::RebuildWidget()
{
	if (!bInitialized)
	{
		Initialize();
	}

	// 디자이너 레이아웃 없이 쓴다: 크기만 정하는 빈 상자 (그리기는 NativePaint)
	if (WidgetTree && !WidgetTree->RootWidget && !IsDesignTime())
	{
		USizeBox* Root = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MinimapRoot"));
		Root->SetWidthOverride(MapSize);
		Root->SetHeightOverride(MapSize);
		WidgetTree->RootWidget = Root;
	}
	return Super::RebuildWidget();
}

void USurvivorMinimapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);

	// 흰 텍스처 브러시 (단색 상자와 다각형에 색을 곱해서 쓴다)
	if (const FSlateBrush* GenericWhite = FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox")))
	{
		WhiteBrush = *GenericWhite;
	}

	UpdateTerrainImage();
}

float USurvivorMinimapWidget::GetDisplayRadius() const
{
	return FMath::Max(USurvivorMonsterSettings::Get()->MaxSpawnDistance * DisplayRangeScale, 500.f);
}

float USurvivorMinimapWidget::GetArrowRange() const
{
	return USurvivorMonsterSettings::Get()->MaxSpawnDistance * ArrowRangeScale;
}

// -----------------------------------------------------------------------------------------------------------------
// 상태 갱신
// -----------------------------------------------------------------------------------------------------------------

void USurvivorMinimapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	PulseTime += InDeltaTime;

	APlayerController* PlayerController = GetOwningPlayer();
	const APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	bHasPlayer = PlayerPawn != nullptr;
	if (!PlayerPawn)
	{
		Markers.Reset();
		return;
	}

	PlayerLocation = PlayerPawn->GetActorLocation();
	PlayerYaw = PlayerPawn->GetActorRotation().Yaw;
	ViewYaw = 0.f;
	if (bRotateWithCamera)
	{
		ViewYaw = PlayerController->PlayerCameraManager ? PlayerController->PlayerCameraManager->GetCameraRotation().Yaw : PlayerController->GetControlRotation().Yaw;
	}

	if (const UWorld* World = GetWorld())
	{
		WorldOriginOffset = FVector(World->OriginLocation);
	}

	GatherMarkers();
	UpdateTerrainImage();
}

void USurvivorMinimapWidget::GatherMarkers()
{
	Markers.Reset();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 아이템: 자석 / 음식 (경험치 보석은 빼고)
	if (const USurvivorPickupSubsystem* Pickups = World->GetSubsystem<USurvivorPickupSubsystem>())
	{
		for (const ASurvivorPickup* Pickup : Pickups->GetPickups())
		{
			if (!IsValid(Pickup) || Pickup->GetPickupType() == ESurvivorPickupType::Experience)
			{
				continue;
			}
			FSurvivorMinimapMarker& Marker = Markers.AddDefaulted_GetRef();
			Marker.Location = Pickup->GetActorLocation();
			Marker.Kind = Pickup->GetPickupType() == ESurvivorPickupType::Magnet ? ESurvivorMinimapMarker::Magnet : ESurvivorMinimapMarker::Food;
		}
	}

	// 열지 않은 보물 상자
	for (TActorIterator<ASurvivorTreasureChest> It(World); It; ++It)
	{
		if (It->IsClosed())
		{
			FSurvivorMinimapMarker& Marker = Markers.AddDefaulted_GetRef();
			Marker.Location = It->GetActorLocation();
			Marker.Kind = ESurvivorMinimapMarker::Chest;
		}
	}

	// 제단 (보스 성소)
	for (TActorIterator<ASurvivorBossSanctuary> It(World); It; ++It)
	{
		FSurvivorMinimapMarker& Marker = Markers.AddDefaulted_GetRef();
		Marker.Location = It->GetActorLocation();
		Marker.Kind = It->IsAwake() ? ESurvivorMinimapMarker::Altar : ESurvivorMinimapMarker::DormantAltar;
	}

	// 보스
	if (!CachedSpawner.IsValid() && World->GetRealTimeSeconds() >= NextSpawnerSearchTime)
	{
		NextSpawnerSearchTime = World->GetRealTimeSeconds() + SurvivorMinimapPrivate::SearchInterval;
		CachedSpawner = ASurvivorMonsterSpawner::Find(World);
	}
	if (const ASurvivorMonsterSpawner* Spawner = CachedSpawner.Get())
	{
		const ASurvivorMonster* Boss = Spawner->GetCurrentBoss();
		if (Boss && Boss->IsAlive())
		{
			FSurvivorMinimapMarker& Marker = Markers.AddDefaulted_GetRef();
			Marker.Location = Boss->GetActorLocation();
			Marker.Kind = ESurvivorMinimapMarker::Boss;
		}
	}
}

// -----------------------------------------------------------------------------------------------------------------
// 지형 그림
// -----------------------------------------------------------------------------------------------------------------

void USurvivorMinimapWidget::UpdateTerrainImage()
{
	UWorld* World = GetWorld();
	if (!World || TerrainWorld.Get() == World)
	{
		return;
	}
	TerrainWorld = World;
	TerrainTexture = nullptr;
	TerrainWorldSize = 0.f;

	// 지금 맵 = 퍼시스턴트 레벨 패키지 (PIE 접두사 뺀 것)
	const FString MapName = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	for (const FSurvivorMinimapImage& Image : MapImages)
	{
		if (Image.Map.IsNull() || Image.Texture.IsNull() || Image.WorldSize <= 0.f
			|| Image.Map.ToSoftObjectPath().GetLongPackageName() != MapName)
		{
			continue;
		}
		UTexture2D* Texture = Image.Texture.LoadSynchronous();
		if (!Texture)
		{
			UE_LOG(LogSurvivorMinimap, Warning, TEXT("%s: 지형 그림 %s 을 불러오지 못했다"), *MapName, *Image.Texture.ToString());
			return;
		}
		TerrainTexture = Texture;
		TerrainBrush = FSlateBrush();
		TerrainBrush.SetResourceObject(Texture);
		TerrainBrush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
		TerrainBrush.DrawAs = ESlateBrushDrawType::Image;
		TerrainWorldMin = Image.WorldMin;
		TerrainWorldSize = Image.WorldSize;
		UE_LOG(LogSurvivorMinimap, Log, TEXT("%s: 지형 그림 %s (%dx%d, 한 변 %.0fm)"), *MapName, *Texture->GetName(), Texture->GetSizeX(), Texture->GetSizeY(), TerrainWorldSize / 100.f);
		return;
	}
}

// -----------------------------------------------------------------------------------------------------------------
// 그리기
// -----------------------------------------------------------------------------------------------------------------

FVector2D USurvivorMinimapWidget::WorldToMap(const FVector& WorldLocation, const FVector2D& MapCenter, float PixelsPerCm) const
{
	// 지도 위쪽 = ViewYaw 방향, 오른쪽 = 그 오른쪽
	const float Radians = FMath::DegreesToRadians(ViewYaw);
	const float Cos = FMath::Cos(Radians);
	const float Sin = FMath::Sin(Radians);
	const float DeltaX = WorldLocation.X - PlayerLocation.X;
	const float DeltaY = WorldLocation.Y - PlayerLocation.Y;
	const float Forward = DeltaX * Cos + DeltaY * Sin;
	const float Right = -DeltaX * Sin + DeltaY * Cos;
	return MapCenter + FVector2D(Right, -Forward) * PixelsPerCm;
}

FLinearColor USurvivorMinimapWidget::GetMarkerColor(ESurvivorMinimapMarker Kind) const
{
	switch (Kind)
	{
	case ESurvivorMinimapMarker::Magnet:		return MagnetColor;
	case ESurvivorMinimapMarker::Food:			return FoodColor;
	case ESurvivorMinimapMarker::Chest:		return ChestColor;
	case ESurvivorMinimapMarker::Altar:		return AltarColor;
	case ESurvivorMinimapMarker::DormantAltar:	return DormantAltarColor;
	case ESurvivorMinimapMarker::Boss:			return BossColor;
	default:						return FLinearColor::White;
	}
}

void USurvivorMinimapWidget::DrawPolygon(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry,
	const TArray<FVector2D>& Points, const FLinearColor& Color) const
{
	if (Points.Num() < 3 || !FSlateApplication::IsInitialized())
	{
		return;
	}

	// 볼록 다각형 = 첫 점 기준 부채꼴 삼각형들 (흰 텍스처 × 꼭짓점 색)
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(WhiteBrush);
	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	const FColor VertexColor = Color.ToFColor(true);

	TArray<FSlateVertex> Vertices;
	Vertices.Reserve(Points.Num());
	for (const FVector2D& Point : Points)
	{
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Point, FVector2D(0.5f, 0.5f), VertexColor));
	}
	TArray<SlateIndex> Indexes;
	Indexes.Reserve((Points.Num() - 2) * 3);
	for (int32 Index = 1; Index + 1 < Points.Num(); ++Index)
	{
		Indexes.Add(0);
		Indexes.Add(static_cast<SlateIndex>(Index));
		Indexes.Add(static_cast<SlateIndex>(Index + 1));
	}
	FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, Handle, Vertices, Indexes, nullptr, 0, 0);
}

void USurvivorMinimapWidget::DrawTriangle(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry,
	const FVector2D& Tip, const FVector2D& Direction, float Length, float HalfWidth, const FLinearColor& Color) const
{
	const FVector2D Side(-Direction.Y, Direction.X);
	const FVector2D Base = Tip - Direction * Length;
	TArray<FVector2D> Points;
	Points.Add(Tip);
	Points.Add(Base + Side * HalfWidth);
	Points.Add(Base + Direction * (Length * 0.25f)); // 오목한 화살촉
	Points.Add(Base - Side * HalfWidth);
	// 볼록하지 않은 꼴이라 두 삼각형으로
	TArray<FVector2D> Left;
	Left.Add(Points[0]);
	Left.Add(Points[1]);
	Left.Add(Points[2]);
	TArray<FVector2D> Right;
	Right.Add(Points[0]);
	Right.Add(Points[2]);
	Right.Add(Points[3]);
	DrawPolygon(OutDrawElements, LayerId, Geometry, Left, Color);
	DrawPolygon(OutDrawElements, LayerId, Geometry, Right, Color);
}

void USurvivorMinimapWidget::DrawMarker(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry,
	const FVector2D& Position, ESurvivorMinimapMarker Kind, float Pulse) const
{
	using namespace SurvivorMinimapPrivate;

	const float Outline = 1.5f;
	TArray<FVector2D> Points;
	auto DrawShape = [&](int32 Count, float Radius, float StartAngle)
	{
		MakeRegularPolygon(Position, Radius + Outline, Count, StartAngle, Points);
		DrawPolygon(OutDrawElements, LayerId, Geometry, Points, OutlineColor);
		MakeRegularPolygon(Position, Radius, Count, StartAngle, Points);
		DrawPolygon(OutDrawElements, LayerId + 1, Geometry, Points, GetMarkerColor(Kind));
	};

	switch (Kind)
	{
	case ESurvivorMinimapMarker::Magnet:
		DrawShape(4, ItemMarkerSize * 1.2f, 0.f);					// 마름모
		break;
	case ESurvivorMinimapMarker::Food:
		DrawShape(12, ItemMarkerSize, 0.f);							// 원
		break;
	case ESurvivorMinimapMarker::Chest:
		DrawShape(4, ItemMarkerSize * 1.25f, PI * 0.25f);			// 네모
		break;
	case ESurvivorMinimapMarker::Altar:
		DrawShape(4, AltarMarkerSize * Pulse, 0.f);					// 큰 마름모 (깜빡임)
		break;
	case ESurvivorMinimapMarker::DormantAltar:
		DrawShape(4, AltarMarkerSize * 0.8f, 0.f);
		break;
	case ESurvivorMinimapMarker::Boss:
		DrawShape(14, BossMarkerSize * Pulse, 0.f);					// 큰 원 (깜빡임)
		break;
	}
}

int32 USurvivorMinimapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2D Size = AllottedGeometry.GetLocalSize();
	if (Size.X < 4.f || Size.Y < 4.f)
	{
		return LayerId;
	}
	const FVector2D Center = Size * 0.5f;
	const FVector2D HalfSize = Size * 0.5f;
	const float PixelsPerCm = FMath::Min(HalfSize.X, HalfSize.Y) / GetDisplayRadius();

	// 1) 바탕
	FSlateDrawElement::MakeBox(OutDrawElements, ++LayerId, AllottedGeometry.ToPaintGeometry(), &WhiteBrush, ESlateDrawEffect::None, BackgroundColor);

	if (bHasPlayer)
	{
		// 2) 지형: 맵 전체 그림을 돌리기 전(월드 +X 가 위) 자리에 놓고 플레이어(가운데)를 중심으로 -ViewYaw 만큼 돌린다.
		//    그림은 위젯보다 훨씬 크지만 ClipToBounds 로 잘려 보이는 곳만 그려진다
		if (TerrainTexture && TerrainWorldSize > 0.f)
		{
			const FVector PlayerInImage = PlayerLocation + WorldOriginOffset;
			const float BoxSize = TerrainWorldSize * PixelsPerCm;
			// 그림 왼쪽 위 모서리 = 월드 (WorldMin.X + WorldSize, WorldMin.Y)
			const FVector2D TopLeft = Center + FVector2D(TerrainWorldMin.Y - PlayerInImage.Y, -(TerrainWorldMin.X + TerrainWorldSize - PlayerInImage.X)) * PixelsPerCm;
			FSlateDrawElement::MakeRotatedBox(OutDrawElements, ++LayerId,
				AllottedGeometry.ToPaintGeometry(FVector2D(BoxSize, BoxSize), FSlateLayoutTransform(TopLeft)),
				&TerrainBrush, ESlateDrawEffect::None, FMath::DegreesToRadians(-ViewYaw), Center - TopLeft,
				FSlateDrawElement::RelativeToElement, TerrainTint);
		}

		// 3) 아이템 → 제단 → 보스 순서로 (중요한 것이 위에)
		const float Pulse = 1.f + 0.18f * FMath::Sin(PulseTime * 6.f);
		const float ArrowRangeSquared = FMath::Square(GetArrowRange());
		const float EdgeInset = 2.f;
		LayerId += 2;
		const int32 MarkerBaseLayer = LayerId;
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			for (const FSurvivorMinimapMarker& Marker : Markers)
			{
				const bool bIsAltar = Marker.Kind == ESurvivorMinimapMarker::Altar || Marker.Kind == ESurvivorMinimapMarker::DormantAltar;
				const bool bIsBoss = Marker.Kind == ESurvivorMinimapMarker::Boss;
				const int32 MarkerPass = bIsBoss ? 2 : (bIsAltar ? 1 : 0);
				if (MarkerPass != Pass)
				{
					continue;
				}
				const int32 MarkerLayer = MarkerBaseLayer + Pass * 2;

				const FVector2D Position = WorldToMap(Marker.Location, Center, PixelsPerCm);
				const FVector2D Offset = Position - Center;
				const bool bInside = FMath::Abs(Offset.X) <= HalfSize.X - EdgeInset && FMath::Abs(Offset.Y) <= HalfSize.Y - EdgeInset;
				if (bInside)
				{
					DrawMarker(OutDrawElements, MarkerLayer, AllottedGeometry, Position, Marker.Kind, (bIsBoss || Marker.Kind == ESurvivorMinimapMarker::Altar) ? Pulse : 1.f);
					continue;
				}

				// 밖: 제단/보스/열지 않은 보물 상자만, ArrowRange 안이면 가장자리에 방향 화살표
				const bool bHasArrow = bIsAltar || bIsBoss || Marker.Kind == ESurvivorMinimapMarker::Chest;
				if (!bHasArrow || FVector::DistSquared2D(Marker.Location, PlayerLocation) > ArrowRangeSquared)
				{
					continue;
				}
				const FVector2D Direction = Offset.GetSafeNormal();
				if (Direction.IsNearlyZero())
				{
					continue;
				}
				const float ScaleX = FMath::Abs(Direction.X) > KINDA_SMALL_NUMBER ? (HalfSize.X - EdgeInset) / FMath::Abs(Direction.X) : TNumericLimits<float>::Max();
				const float ScaleY = FMath::Abs(Direction.Y) > KINDA_SMALL_NUMBER ? (HalfSize.Y - EdgeInset) / FMath::Abs(Direction.Y) : TNumericLimits<float>::Max();
				const FVector2D Tip = Center + Direction * FMath::Min(ScaleX, ScaleY);
				const float Length = ArrowSize * (bIsBoss || Marker.Kind == ESurvivorMinimapMarker::Altar ? Pulse : 1.f);
				DrawTriangle(OutDrawElements, MarkerLayer, AllottedGeometry, Tip + Direction * 1.5f, Direction, Length + 3.f, Length * 0.55f + 2.f, OutlineColor);
				DrawTriangle(OutDrawElements, MarkerLayer + 1, AllottedGeometry, Tip, Direction, Length, Length * 0.55f, GetMarkerColor(Marker.Kind));
			}
		}
		LayerId = MarkerBaseLayer + 6;

		// 4) 플레이어: 가운데, 바라보는 쪽 (지도 위쪽 기준)
		const float Relative = FMath::DegreesToRadians(PlayerYaw - ViewYaw);
		const FVector2D Facing(FMath::Sin(Relative), -FMath::Cos(Relative));
		const FVector2D Tip = Center + Facing * PlayerMarkerSize * 0.75f;
		DrawTriangle(OutDrawElements, LayerId, AllottedGeometry, Tip + Facing * 1.5f, Facing, PlayerMarkerSize * 1.5f + 3.f, PlayerMarkerSize * 0.75f + 2.f, OutlineColor);
		DrawTriangle(OutDrawElements, LayerId + 1, AllottedGeometry, Tip, Facing, PlayerMarkerSize * 1.5f, PlayerMarkerSize * 0.75f, PlayerColor);
		LayerId += 2;
	}

	// 5) 테두리
	TArray<FVector2D> Frame;
	Frame.Add(FVector2D(1.f, 1.f));
	Frame.Add(FVector2D(Size.X - 1.f, 1.f));
	Frame.Add(FVector2D(Size.X - 1.f, Size.Y - 1.f));
	Frame.Add(FVector2D(1.f, Size.Y - 1.f));
	Frame.Add(FVector2D(1.f, 1.f));
	FSlateDrawElement::MakeLines(OutDrawElements, ++LayerId, AllottedGeometry.ToPaintGeometry(), Frame, ESlateDrawEffect::None, FrameColor, true, 2.f);

	return LayerId;
}
