// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorHudWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Monster/SurvivorMonster.h"
#include "Monster/SurvivorMonsterSpawner.h"
#include "Options/SurvivorGameUserSettings.h"
#include "Progression/SurvivorExperienceComponent.h"
#include "UI/SurvivorMinimapWidget.h"
#include "UI/SurvivorResultWidget.h"
#include "UI/SurvivorUIStyle.h"
#include "Weapons/SurvivorSkillDatabase.h"
#include "Weapons/SurvivorWeaponComponent.h"
#include "Weapons/SurvivorWeaponSettings.h"

#define LOCTEXT_NAMESPACE "SurvivorHud"

USurvivorHudWidget::USurvivorHudWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	OptionsLabel = LOCTEXT("Options", "옵션");
	OptionsKeyHint = LOCTEXT("OptionsKey", "ESC");
	LevelFormat = LOCTEXT("LevelFormat", "Lv {0}");
	MaxLevelText = LOCTEXT("MaxLevel", "MAX");
	RunInfoFormat = LOCTEXT("RunInfoFormat", "{0}   ·   처치 {1}");
	BossCountdownFormat = LOCTEXT("BossCountdownFormat", "   ·   보스 {0}");
	BossBannerFormat = LOCTEXT("BossBannerFormat", "{0} 등장!");
	SanctuaryMarkerFormat = LOCTEXT("SanctuaryMarkerFormat", "성소 {0}m");
	BossMarkerFormat = LOCTEXT("BossMarkerFormat", "보스 {0}m");
	DamageMeterTitleFormat = LOCTEXT("DamageMeterTitleFormat", "피해 미터 · 최근 {0}초");
	DamagePerSecondFormat = LOCTEXT("DamagePerSecondFormat", "초당 {0}");
}

TSharedRef<SWidget> USurvivorHudWidget::RebuildWidget()
{
	if (!bInitialized)
	{
		Initialize();
	}

	if (WidgetTree && !WidgetTree->RootWidget && !IsDesignTime())
	{
		BuildDefaultLayout();
	}

	return Super::RebuildWidget();
}

void USurvivorHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshExperience();
	RefreshItemSlots();
}

void USurvivorHudWidget::NativeDestruct()
{
	UnbindExperience();
	UnbindWeapons();
	Super::NativeDestruct();
}

void USurvivorHudWidget::SetRunStartTime(float InWorldTime)
{
	RunStartTime = InWorldTime;
	FrozenElapsed = -1.f;
	ShownSeconds = -1;
	ShownKills = -1;
	ShownBossCountdown = -1;
	if (RunInfoText)
	{
		RunInfoText->SetVisibility(InWorldTime >= 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void USurvivorHudWidget::FreezeRunTime(float InElapsedSeconds)
{
	FrozenElapsed = FMath::Max(InElapsedSeconds, 0.f);
}

void USurvivorHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const ASurvivorMonsterSpawner* Spawner = FindSpawner(World);
	RefreshRunInfo(World, Spawner);
	RefreshBoss(World, Spawner);
	RefreshBossMarker(Spawner);
	RefreshDamageMeter(InDeltaTime);
}

void USurvivorHudWidget::RefreshBossMarker(const ASurvivorMonsterSpawner* Spawner)
{
	if (!BossMarker || !BossMarkerArrow || !BossMarkerLabel)
	{
		return;
	}

	FVector TargetLocation;
	bool bIsBoss = false;
	APlayerController* PlayerController = GetOwningPlayer();
	const APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!bShowBossMarker || !Spawner || !PlayerPawn || !Spawner->GetBossMarker(TargetLocation, bIsBoss))
	{
		BossMarker->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	// 캔버스 단위 (DPI 배율을 뺀 화면 크기)
	const float ViewportScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), KINDA_SMALL_NUMBER);
	const FVector2D ViewportSize = UWidgetLayoutLibrary::GetViewportSize(this) / ViewportScale;
	if (ViewportSize.X <= 1.f || ViewportSize.Y <= 1.f)
	{
		BossMarker->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	// 대상이 화면 안에 보이면 표시하지 않는다
	FVector2D TargetScreen;
	if (PlayerController->ProjectWorldLocationToScreen(TargetLocation, TargetScreen, true))
	{
		TargetScreen /= ViewportScale;
		if (TargetScreen.X >= BossMarkerEdgeMargin && TargetScreen.X <= ViewportSize.X - BossMarkerEdgeMargin
			&& TargetScreen.Y >= BossMarkerEdgeMargin && TargetScreen.Y <= ViewportSize.Y - BossMarkerEdgeMargin)
		{
			BossMarker->SetVisibility(ESlateVisibility::Collapsed);
			return;
		}
	}

	// 방향: 플레이어에서 대상 쪽으로 조금 간 점을 화면에 투영 (대상이 카메라 뒤여도 방향이 맞게)
	const FVector PlayerLocation = PlayerPawn->GetActorLocation();
	const FVector ToTarget = (TargetLocation - PlayerLocation).GetSafeNormal2D();
	FVector2D PlayerScreen;
	FVector2D GuideScreen;
	if (ToTarget.IsNearlyZero()
		|| !PlayerController->ProjectWorldLocationToScreen(PlayerLocation, PlayerScreen, true)
		|| !PlayerController->ProjectWorldLocationToScreen(PlayerLocation + ToTarget * 500.f, GuideScreen, true))
	{
		BossMarker->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const FVector2D Direction = (GuideScreen - PlayerScreen).GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		BossMarker->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	// 화면 가운데에서 그 방향으로 가장자리(여백 안쪽)까지
	const FVector2D Center = ViewportSize * 0.5f;
	const float HalfWidth = FMath::Max(Center.X - BossMarkerEdgeMargin, 1.f);
	const float HalfHeight = FMath::Max(Center.Y - BossMarkerEdgeMargin, 1.f);
	const float ScaleX = FMath::Abs(Direction.X) > KINDA_SMALL_NUMBER ? HalfWidth / FMath::Abs(Direction.X) : TNumericLimits<float>::Max();
	const float ScaleY = FMath::Abs(Direction.Y) > KINDA_SMALL_NUMBER ? HalfHeight / FMath::Abs(Direction.Y) : TNumericLimits<float>::Max();
	const FVector2D MarkerPosition = Center + Direction * FMath::Min(ScaleX, ScaleY);

	if (UCanvasPanelSlot* MarkerSlot = Cast<UCanvasPanelSlot>(BossMarker->Slot))
	{
		MarkerSlot->SetPosition(MarkerPosition);
	}

	// ▲ 는 위쪽(화면 -Y)을 가리킨다 → 화면 방향 각도 + 90도
	BossMarkerArrow->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)) + 90.f);

	const float DistanceMeters = FVector::Dist2D(TargetLocation, PlayerLocation) / 100.f;
	FNumberFormattingOptions NumberOptions;
	NumberOptions.MaximumFractionalDigits = 0;
	BossMarkerLabel->SetText(FText::Format(bIsBoss ? BossMarkerFormat : SanctuaryMarkerFormat, FText::AsNumber(FMath::RoundToInt(DistanceMeters), &NumberOptions)));
	BossMarker->SetVisibility(ESlateVisibility::HitTestInvisible);
}

ASurvivorMonsterSpawner* USurvivorHudWidget::FindSpawner(const UWorld* World)
{
	if (!CachedSpawner.IsValid() && World->GetTimeSeconds() - LastSpawnerSearchTime >= 1.f)
	{
		LastSpawnerSearchTime = World->GetTimeSeconds();
		CachedSpawner = ASurvivorMonsterSpawner::Find(World);
	}
	return CachedSpawner.Get();
}

void USurvivorHudWidget::RefreshRunInfo(const UWorld* World, const ASurvivorMonsterSpawner* Spawner)
{
	if (!RunInfoText || RunStartTime < 0.f)
	{
		return;
	}

	const float Elapsed = FrozenElapsed >= 0.f ? FrozenElapsed : World->GetTimeSeconds() - RunStartTime;
	const int32 Seconds = FMath::Max(FMath::FloorToInt(Elapsed), 0);
	const USurvivorWeaponComponent* Weapons = WeaponSource.Get();
	const int32 Kills = Weapons ? Weapons->GetKillCount() : 0;

	// 다음 보스까지 남은 시간 (가까울 때만, 보스가 살아 있거나 판이 끝났으면 없음)
	int32 BossCountdown = -1;
	if (Spawner && FrozenElapsed < 0.f && !Spawner->GetCurrentBoss())
	{
		const float NextBossTime = Spawner->GetNextBossTime();
		if (NextBossTime >= 0.f && NextBossTime - Elapsed <= BossCountdownSeconds)
		{
			BossCountdown = FMath::Max(FMath::CeilToInt(NextBossTime - Elapsed), 0);
		}
	}

	// 바뀐 경우에만 글자를 다시 만든다
	if (Seconds == ShownSeconds && Kills == ShownKills && BossCountdown == ShownBossCountdown)
	{
		return;
	}
	ShownSeconds = Seconds;
	ShownKills = Kills;
	ShownBossCountdown = BossCountdown;

	FText Info = FText::Format(RunInfoFormat, USurvivorResultWidget::FormatTime(static_cast<float>(Seconds)), FText::AsNumber(Kills));
	if (BossCountdown >= 0)
	{
		Info = FText::Format(LOCTEXT("RunInfoWithBoss", "{0}{1}"), Info,
			FText::Format(BossCountdownFormat, USurvivorResultWidget::FormatTime(static_cast<float>(BossCountdown))));
	}
	RunInfoText->SetText(Info);
	RunInfoText->SetColorAndOpacity(FSlateColor(BossCountdown >= 0 ? BossColor : SurvivorUI::Text()));
}

void USurvivorHudWidget::RefreshBoss(const UWorld* World, const ASurvivorMonsterSpawner* Spawner)
{
	if (!BossPanel || !BossBannerText)
	{
		return;
	}

	ASurvivorMonster* Boss = Spawner ? Spawner->GetCurrentBoss() : nullptr;

	// 새 보스: 이름을 바꾸고 등장 알림
	if (Boss && Boss != ShownBoss.Get())
	{
		ShownBoss = Boss;
		const FText BossName = Spawner->GetCurrentBossName();
		BossNameText->SetText(BossName);
		BossBannerText->SetText(FText::Format(BossBannerFormat, BossName));
		BossBannerStartTime = World->GetTimeSeconds();
	}
	else if (!Boss)
	{
		ShownBoss.Reset();
	}

	// 체력 바
	if (Boss)
	{
		BossPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
		BossBar->SetPercent(Boss->GetMaxHealth() > 0.f ? FMath::Clamp(Boss->GetHealth() / Boss->GetMaxHealth(), 0.f, 1.f) : 0.f);
	}
	else
	{
		BossPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	// 등장 알림 (게임 시간 기준이라 일시정지 중에는 멈춘다)
	const float BannerAge = BossBannerStartTime >= 0.f ? World->GetTimeSeconds() - BossBannerStartTime : -1.f;
	if (BannerAge < 0.f || BannerAge >= BossBannerTime)
	{
		BossBannerStartTime = -1.f;
		BossBannerText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const float FadeStart = BossBannerTime * (2.f / 3.f);
	const float Opacity = BannerAge <= FadeStart ? 1.f : 1.f - (BannerAge - FadeStart) / FMath::Max(BossBannerTime - FadeStart, KINDA_SMALL_NUMBER);
	BossBannerText->SetVisibility(ESlateVisibility::HitTestInvisible);
	BossBannerText->SetRenderOpacity(FMath::Clamp(Opacity, 0.f, 1.f));
}

void USurvivorHudWidget::SetWeaponSource(USurvivorWeaponComponent* InWeapons)
{
	UnbindWeapons();

	WeaponSource = InWeapons;
	if (InWeapons)
	{
		InWeapons->OnInventoryChanged.AddUniqueDynamic(this, &USurvivorHudWidget::HandleInventoryChanged);
	}

	RefreshItemSlots();

	// 피해 미터는 다음 틱에 처음부터 다시 채운다
	for (FName& RowId : DamageMeterRowIds)
	{
		RowId = NAME_None;
	}
	DamageMeterRefreshTimer = 0.f;
}

void USurvivorHudWidget::UnbindWeapons()
{
	if (USurvivorWeaponComponent* OldWeapons = WeaponSource.Get())
	{
		OldWeapons->OnInventoryChanged.RemoveDynamic(this, &USurvivorHudWidget::HandleInventoryChanged);
	}
	WeaponSource.Reset();
}

void USurvivorHudWidget::HandleInventoryChanged(USurvivorWeaponComponent* WeaponComponent)
{
	RefreshItemSlots();
}

void USurvivorHudWidget::RefreshItemSlots()
{
	if (!ItemPanel)
	{
		return; // 아직 레이아웃이 없으면 NativeConstruct 에서 다시 갱신
	}

	const USurvivorWeaponComponent* Weapons = WeaponSource.Get();
	if (!Weapons)
	{
		ItemPanel->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	ItemPanel->SetVisibility(ESlateVisibility::HitTestInvisible);

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();

	// 한 칸 채우기: 아이콘(없으면 계열 색), 레벨
	auto FillSlot = [this](UBorder* Frame, UImage* Icon, UTextBlock* LevelLabel, const FSoftObjectPath& IconPath, const FLinearColor& TypeColor, int32 Level, bool bMaxLevel)
	{
		UObject* IconObject = IconPath.IsValid() ? IconPath.TryLoad() : nullptr;
		Frame->SetBrushColor(FLinearColor(TypeColor.R * 0.45f, TypeColor.G * 0.45f, TypeColor.B * 0.45f, 0.9f));
		if (IconObject)
		{
			Icon->SetBrushResourceObject(IconObject);
			Icon->SetColorAndOpacity(FLinearColor::White);
		}
		else
		{
			Icon->SetBrushResourceObject(nullptr);
			Icon->SetColorAndOpacity(FLinearColor(TypeColor.R, TypeColor.G, TypeColor.B, 0.6f));
		}
		Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		LevelLabel->SetText(bMaxLevel ? MaxLevelText : FText::AsNumber(Level));
		LevelLabel->SetColorAndOpacity(FSlateColor(bMaxLevel ? SurvivorUI::Accent() : FLinearColor::White));
		LevelLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	};
	auto ClearSlot = [this](UBorder* Frame, UImage* Icon, UTextBlock* LevelLabel)
	{
		Frame->SetBrushColor(EmptySlotColor);
		Icon->SetVisibility(ESlateVisibility::Hidden);
		LevelLabel->SetVisibility(ESlateVisibility::Hidden);
	};

	// 무기 줄 = 공격 무기, 패시브 줄 = 패시브 + 버프/오라/회복 스킬 (얻은 순서)
	auto FillRow = [&](ESurvivorRewardType Row, const TArray<UBorder*>& Frames, const TArray<UImage*>& Icons, const TArray<UTextBlock*>& Levels)
	{
		const TArray<FSurvivorSlotItem> Items = Weapons->GetSlotItems(Row);
		for (int32 SlotIndex = 0; SlotIndex < Frames.Num(); ++SlotIndex)
		{
			if (Items.IsValidIndex(SlotIndex))
			{
				const FSurvivorSlotItem& Item = Items[SlotIndex];
				FillSlot(Frames[SlotIndex], Icons[SlotIndex], Levels[SlotIndex], Item.Icon, Settings->GetWeaponTypeColor(Item.WeaponType), Item.Level, Item.bMaxLevel);
			}
			else
			{
				ClearSlot(Frames[SlotIndex], Icons[SlotIndex], Levels[SlotIndex]);
			}
		}
	};
	FillRow(ESurvivorRewardType::Weapon, WeaponFrames, WeaponIcons, WeaponLevels);
	FillRow(ESurvivorRewardType::Passive, PassiveFrames, PassiveIcons, PassiveLevels);
}

UWidget* USurvivorHudWidget::BuildItemRow(int32 NumSlots, TArray<UBorder*>& OutFrames, TArray<UImage*>& OutIcons, TArray<UTextBlock*>& OutLevels)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 SlotIndex = 0; SlotIndex < NumSlots; ++SlotIndex)
	{
		USizeBox* SlotBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SlotBox->SetWidthOverride(ItemSlotSize);
		SlotBox->SetHeightOverride(ItemSlotSize);
		if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(SlotBox))
		{
			BoxSlot->SetPadding(FMargin(0.f, 0.f, ItemSlotSpacing, 0.f));
		}

		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetBrushColor(EmptySlotColor);
		Frame->SetPadding(FMargin(2.f));
		SlotBox->AddChild(Frame);

		UOverlay* SlotOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Frame->AddChild(SlotOverlay);

		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetVisibility(ESlateVisibility::Hidden);
		if (UOverlaySlot* IconSlot = SlotOverlay->AddChildToOverlay(Icon))
		{
			IconSlot->SetHorizontalAlignment(HAlign_Fill);
			IconSlot->SetVerticalAlignment(VAlign_Fill);
		}

		UTextBlock* LevelLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		{
			FSlateFontInfo SlotFont = LevelLabel->Font;
			SlotFont.Size = SlotLevelFontSize;
			SlotFont.TypefaceFontName = TEXT("Bold");
			LevelLabel->SetFont(SlotFont);
		}
		LevelLabel->SetShadowOffset(FVector2D(1.f, 1.f));
		LevelLabel->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 1.f));
		LevelLabel->SetVisibility(ESlateVisibility::Hidden);
		if (UOverlaySlot* LevelLabelSlot = SlotOverlay->AddChildToOverlay(LevelLabel))
		{
			LevelLabelSlot->SetHorizontalAlignment(HAlign_Right);
			LevelLabelSlot->SetVerticalAlignment(VAlign_Bottom);
			LevelLabelSlot->SetPadding(FMargin(0.f, 0.f, 1.f, -1.f));
		}

		OutFrames.Add(Frame);
		OutIcons.Add(Icon);
		OutLevels.Add(LevelLabel);
	}
	return Row;
}

void USurvivorHudWidget::SetExperienceSource(USurvivorExperienceComponent* InExperience)
{
	UnbindExperience();

	ExperienceSource = InExperience;
	if (InExperience)
	{
		InExperience->OnExperienceChanged.AddUniqueDynamic(this, &USurvivorHudWidget::HandleExperienceChanged);
	}

	RefreshExperience();
}

void USurvivorHudWidget::UnbindExperience()
{
	if (USurvivorExperienceComponent* OldExperience = ExperienceSource.Get())
	{
		OldExperience->OnExperienceChanged.RemoveDynamic(this, &USurvivorHudWidget::HandleExperienceChanged);
	}
	ExperienceSource.Reset();
}

void USurvivorHudWidget::HandleOptionsClicked()
{
	OnOptionsRequested.Broadcast();
}

void USurvivorHudWidget::HandleExperienceChanged(USurvivorExperienceComponent* ExperienceComponent)
{
	RefreshExperience();
}

void USurvivorHudWidget::RefreshExperience()
{
	if (!ExpPanel)
	{
		return; // 아직 레이아웃이 없으면 NativeConstruct 에서 다시 갱신
	}

	const USurvivorExperienceComponent* Experience = ExperienceSource.Get();
	if (!Experience)
	{
		ExpPanel->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	ExpPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	LevelText->SetText(FText::Format(LevelFormat, FText::AsNumber(Experience->GetPlayerLevel())));

	if (Experience->IsMaxLevel())
	{
		ExpBar->SetPercent(1.f);
		ExpPercentText->SetText(MaxLevelText);
		return;
	}

	// 100.0% 는 레벨업 했을 때만 보이도록 소수 첫째 자리에서 내림
	const double Ratio = FMath::Clamp(static_cast<double>(Experience->GetExp()) / static_cast<double>(FMath::Max<int64>(Experience->GetExpToNextLevel(), 1)), 0.0, 1.0);
	const double Percent = FMath::FloorToDouble(Ratio * 1000.0) / 10.0;

	ExpBar->SetPercent(static_cast<float>(Ratio));
	ExpPercentText->SetText(FText::FromString(FString::Printf(TEXT("%.1f%%"), Percent)));
}

void USurvivorHudWidget::BuildDefaultLayout()
{
	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	// ---------------------------------------------------------------------------------------------
	// 위쪽 가운데: [Lv N][■■■■■■ 37.5% ────────]
	// ---------------------------------------------------------------------------------------------
	UHorizontalBox* ExpRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ExpPanel"));
	ExpRow->SetVisibility(ESlateVisibility::Collapsed);
	ExpPanel = ExpRow;
	if (UCanvasPanelSlot* ExpRowSlot = RootCanvas->AddChildToCanvas(ExpRow))
	{
		ExpRowSlot->SetAnchors(FAnchors(0.5f, 0.f));
		ExpRowSlot->SetAlignment(FVector2D(0.5f, 0.f));
		ExpRowSlot->SetAutoSize(true);
		// 레벨 칸만큼 왼쪽으로 밀어서 경험치 바가 화면 가운데에 오게 한다
		ExpRowSlot->SetPosition(FVector2D(-LevelTextWidth * 0.5f, ScreenMargin.Y));
	}

	USizeBox* LevelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LevelBox->SetWidthOverride(LevelTextWidth);
	LevelText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LevelText"));
	{
		FSlateFontInfo LevelFont = LevelText->Font;
		LevelFont.Size = LevelFontSize;
		LevelFont.TypefaceFontName = TEXT("Bold");
		LevelText->SetFont(LevelFont);
	}
	LevelText->SetColorAndOpacity(FSlateColor(SurvivorUI::Accent()));
	LevelText->SetShadowOffset(FVector2D(1.f, 2.f));
	LevelText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	LevelText->SetJustification(ETextJustify::Right);
	if (USizeBoxSlot* LevelSlot = Cast<USizeBoxSlot>(LevelBox->AddChild(LevelText)))
	{
		LevelSlot->SetVerticalAlignment(VAlign_Center);
		LevelSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}
	if (UHorizontalBoxSlot* LevelBoxSlot = ExpRow->AddChildToHorizontalBox(LevelBox))
	{
		LevelBoxSlot->SetVerticalAlignment(VAlign_Center);
	}

	USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BarBox->SetWidthOverride(ExpBarSize.X);
	BarBox->SetHeightOverride(ExpBarSize.Y);
	if (UHorizontalBoxSlot* BarBoxSlot = ExpRow->AddChildToHorizontalBox(BarBox))
	{
		BarBoxSlot->SetVerticalAlignment(VAlign_Center);
	}

	UOverlay* BarOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	BarBox->AddChild(BarOverlay);

	ExpBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ExpBar"));
	ExpBar->WidgetStyle
		.SetBackgroundImage(FSlateColorBrush(ExpBarBackgroundColor))
		.SetFillImage(FSlateColorBrush(FLinearColor::White))
		.SetMarqueeImage(FSlateColorBrush(FLinearColor::White));
	ExpBar->SetFillColorAndOpacity(ExpBarFillColor);
	ExpBar->SetPercent(0.f);
	if (UOverlaySlot* ExpBarSlot = BarOverlay->AddChildToOverlay(ExpBar))
	{
		ExpBarSlot->SetHorizontalAlignment(HAlign_Fill);
		ExpBarSlot->SetVerticalAlignment(VAlign_Fill);
	}

	ExpPercentText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ExpPercentText"));
	SurvivorUI::SetFontSize(ExpPercentText, ExpPercentFontSize);
	ExpPercentText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	ExpPercentText->SetShadowOffset(FVector2D(1.f, 1.f));
	ExpPercentText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	ExpPercentText->SetJustification(ETextJustify::Center);
	if (UOverlaySlot* PercentSlot = BarOverlay->AddChildToOverlay(ExpPercentText))
	{
		PercentSlot->SetHorizontalAlignment(HAlign_Center);
		PercentSlot->SetVerticalAlignment(VAlign_Center);
	}

	// ---------------------------------------------------------------------------------------------
	// 경험치 바 아래 가운데: 버틴 시간 · 처치 수
	// ---------------------------------------------------------------------------------------------
	RunInfoText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RunInfoText"));
	{
		FSlateFontInfo RunFont = RunInfoText->Font;
		RunFont.Size = RunInfoFontSize;
		RunFont.TypefaceFontName = TEXT("Bold");
		RunInfoText->SetFont(RunFont);
	}
	RunInfoText->SetColorAndOpacity(FSlateColor(SurvivorUI::Text()));
	RunInfoText->SetShadowOffset(FVector2D(1.f, 1.f));
	RunInfoText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	RunInfoText->SetJustification(ETextJustify::Center);
	RunInfoText->SetVisibility(RunStartTime >= 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* RunInfoSlot = RootCanvas->AddChildToCanvas(RunInfoText))
	{
		RunInfoSlot->SetAnchors(FAnchors(0.5f, 0.f));
		RunInfoSlot->SetAlignment(FVector2D(0.5f, 0.f));
		RunInfoSlot->SetAutoSize(true);
		RunInfoSlot->SetPosition(FVector2D(0.f, ScreenMargin.Y + ExpBarSize.Y + 8.f));
	}

	// ---------------------------------------------------------------------------------------------
	// 버틴 시간 아래 가운데: 보스 이름 + 체력 바 (보스가 살아 있을 때만)
	// ---------------------------------------------------------------------------------------------
	UVerticalBox* BossColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BossPanel"));
	BossColumn->SetVisibility(ESlateVisibility::Collapsed);
	BossPanel = BossColumn;
	if (UCanvasPanelSlot* BossSlot = RootCanvas->AddChildToCanvas(BossColumn))
	{
		BossSlot->SetAnchors(FAnchors(0.5f, 0.f));
		BossSlot->SetAlignment(FVector2D(0.5f, 0.f));
		BossSlot->SetAutoSize(true);
		BossSlot->SetPosition(FVector2D(0.f, ScreenMargin.Y + ExpBarSize.Y + RunInfoFontSize + 24.f));
	}

	BossNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossNameText"));
	{
		FSlateFontInfo BossFont = BossNameText->Font;
		BossFont.Size = BossNameFontSize;
		BossFont.TypefaceFontName = TEXT("Bold");
		BossNameText->SetFont(BossFont);
	}
	BossNameText->SetColorAndOpacity(FSlateColor(BossColor));
	BossNameText->SetShadowOffset(FVector2D(1.f, 2.f));
	BossNameText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	BossNameText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* BossNameSlot = BossColumn->AddChildToVerticalBox(BossNameText))
	{
		BossNameSlot->SetHorizontalAlignment(HAlign_Center);
		BossNameSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}

	USizeBox* BossBarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BossBarBox->SetWidthOverride(BossBarSize.X);
	BossBarBox->SetHeightOverride(BossBarSize.Y);
	BossColumn->AddChildToVerticalBox(BossBarBox);

	BossBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BossBar"));
	BossBar->WidgetStyle
		.SetBackgroundImage(FSlateColorBrush(BossBarBackgroundColor))
		.SetFillImage(FSlateColorBrush(FLinearColor::White))
		.SetMarqueeImage(FSlateColorBrush(FLinearColor::White));
	BossBar->SetFillColorAndOpacity(BossBarFillColor);
	BossBar->SetPercent(1.f);
	BossBarBox->AddChild(BossBar);

	// ---------------------------------------------------------------------------------------------
	// 화면 위쪽 1/3: 보스 등장 알림
	// ---------------------------------------------------------------------------------------------
	BossBannerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossBannerText"));
	{
		FSlateFontInfo BannerFont = BossBannerText->Font;
		BannerFont.Size = BossBannerFontSize;
		BannerFont.TypefaceFontName = TEXT("Bold");
		BossBannerText->SetFont(BannerFont);
	}
	BossBannerText->SetColorAndOpacity(FSlateColor(BossColor));
	BossBannerText->SetShadowOffset(FVector2D(2.f, 3.f));
	BossBannerText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	BossBannerText->SetJustification(ETextJustify::Center);
	BossBannerText->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* BannerSlot = RootCanvas->AddChildToCanvas(BossBannerText))
	{
		BannerSlot->SetAnchors(FAnchors(0.5f, 0.3f));
		BannerSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		BannerSlot->SetAutoSize(true);
		BannerSlot->SetPosition(FVector2D::ZeroVector);
	}

	// ---------------------------------------------------------------------------------------------
	// 화면 가장자리: 화면 밖 성소/보스 방향 (화살표 + 거리). 위치는 RefreshBossMarker 에서 매 프레임
	// ---------------------------------------------------------------------------------------------
	{
		UVerticalBox* MarkerBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BossMarker"));
		MarkerBox->SetVisibility(ESlateVisibility::Collapsed);
		BossMarker = MarkerBox;

		BossMarkerArrow = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossMarkerArrow"));
		BossMarkerArrow->SetText(FText::FromString(TEXT("\u25B2")));
		SurvivorUI::SetFontSize(BossMarkerArrow, BossMarkerArrowSize);
		BossMarkerArrow->SetColorAndOpacity(FSlateColor(BossColor));
		BossMarkerArrow->SetShadowOffset(FVector2D(1.f, 2.f));
		BossMarkerArrow->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
		BossMarkerArrow->SetJustification(ETextJustify::Center);
		BossMarkerArrow->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		if (UVerticalBoxSlot* ArrowSlot = MarkerBox->AddChildToVerticalBox(BossMarkerArrow))
		{
			ArrowSlot->SetHorizontalAlignment(HAlign_Center);
		}

		BossMarkerLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossMarkerLabel"));
		SurvivorUI::SetFontSize(BossMarkerLabel, BossMarkerFontSize);
		BossMarkerLabel->SetColorAndOpacity(FSlateColor(BossColor));
		BossMarkerLabel->SetShadowOffset(FVector2D(1.f, 2.f));
		BossMarkerLabel->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
		BossMarkerLabel->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* LabelSlot = MarkerBox->AddChildToVerticalBox(BossMarkerLabel))
		{
			LabelSlot->SetHorizontalAlignment(HAlign_Center);
		}

		if (UCanvasPanelSlot* MarkerSlot = RootCanvas->AddChildToCanvas(MarkerBox))
		{
			MarkerSlot->SetAnchors(FAnchors(0.f, 0.f));
			MarkerSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			MarkerSlot->SetAutoSize(true);
			MarkerSlot->SetPosition(FVector2D::ZeroVector);
		}
	}

	// ---------------------------------------------------------------------------------------------
	// 왼쪽 위: 무기 슬롯 줄 / 패시브 슬롯 줄
	// ---------------------------------------------------------------------------------------------
	const USurvivorWeaponSettings* WeaponSettings = USurvivorWeaponSettings::Get();
	UVerticalBox* ItemColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ItemPanel"));
	ItemColumn->SetVisibility(ESlateVisibility::Collapsed);
	ItemPanel = ItemColumn;
	if (UCanvasPanelSlot* ItemSlot = RootCanvas->AddChildToCanvas(ItemColumn))
	{
		ItemSlot->SetAnchors(FAnchors(0.f, 0.f));
		ItemSlot->SetAlignment(FVector2D(0.f, 0.f));
		ItemSlot->SetAutoSize(true);
		// 경험치 바 아래 (좁은 화면에서도 위쪽 가운데 경험치 바와 겹치지 않게)
		ItemSlot->SetPosition(FVector2D(ScreenMargin.X, ScreenMargin.Y + ExpBarSize.Y + 40.f));
	}

	WeaponFrames.Reset();
	WeaponIcons.Reset();
	WeaponLevels.Reset();
	PassiveFrames.Reset();
	PassiveIcons.Reset();
	PassiveLevels.Reset();
	ItemColumn->AddChildToVerticalBox(BuildItemRow(WeaponSettings->MaxWeaponSlots, WeaponFrames, WeaponIcons, WeaponLevels));
	if (UVerticalBoxSlot* PassiveRowSlot = ItemColumn->AddChildToVerticalBox(BuildItemRow(WeaponSettings->MaxPassiveSlots, PassiveFrames, PassiveIcons, PassiveLevels)))
	{
		PassiveRowSlot->SetPadding(FMargin(0.f, ItemSlotSpacing, 0.f, 0.f));
	}

	// ---------------------------------------------------------------------------------------------
	// 오른쪽 위: [옵션  ESC]
	// ---------------------------------------------------------------------------------------------
	OptionsButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("OptionsButton"));
	OptionsButton->SetStyle(SurvivorUI::DefaultButtonStyle());
	OptionsButton->IsFocusable = false; // 게임 중 키보드 포커스를 가져가지 않도록
	OptionsButton->OnClicked.AddDynamic(this, &USurvivorHudWidget::HandleOptionsClicked);

	// 기준점도 버튼의 오른쪽 위
	if (UCanvasPanelSlot* ButtonSlot = RootCanvas->AddChildToCanvas(OptionsButton))
	{
		ButtonSlot->SetAnchors(FAnchors(1.f, 0.f));
		ButtonSlot->SetAlignment(FVector2D(1.f, 0.f));
		ButtonSlot->SetPosition(FVector2D(-ScreenMargin.X, ScreenMargin.Y));
		ButtonSlot->SetSize(OptionsButtonSize);
	}

	UHorizontalBox* ButtonContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	OptionsButton->AddChild(ButtonContent);

	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Label->SetText(OptionsLabel);
	SurvivorUI::SetFontSize(Label, ButtonFontSize);
	Label->SetColorAndOpacity(FSlateColor(SurvivorUI::Text()));
	if (UHorizontalBoxSlot* LabelSlot = ButtonContent->AddChildToHorizontalBox(Label))
	{
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* KeyHint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	KeyHint->SetText(OptionsKeyHint);
	SurvivorUI::SetFontSize(KeyHint, FMath::Max(ButtonFontSize - 6, 8));
	KeyHint->SetColorAndOpacity(FSlateColor(SurvivorUI::SubText()));
	if (UHorizontalBoxSlot* KeySlot = ButtonContent->AddChildToHorizontalBox(KeyHint))
	{
		KeySlot->SetVerticalAlignment(VAlign_Center);
		KeySlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}

	// ---------------------------------------------------------------------------------------------
	// 옵션 버튼 아래 오른쪽: 피해 미터
	// ---------------------------------------------------------------------------------------------
	BuildDamageMeter(RootCanvas);

	// ---------------------------------------------------------------------------------------------
	// 오른쪽 아래: 미니맵
	// ---------------------------------------------------------------------------------------------
	if (bShowMinimap)
	{
		TSubclassOf<UWidget> ClassToUse = MinimapClass ? TSubclassOf<UWidget>(MinimapClass) : TSubclassOf<UWidget>(USurvivorMinimapWidget::StaticClass());
		Minimap = WidgetTree->ConstructWidget<USurvivorMinimapWidget>(ClassToUse, TEXT("Minimap"));
		if (Minimap)
		{
			if (UCanvasPanelSlot* MapSlot = RootCanvas->AddChildToCanvas(Minimap))
			{
				MapSlot->SetAnchors(FAnchors(1.f, 1.f));
				MapSlot->SetAlignment(FVector2D(1.f, 1.f));
				MapSlot->SetPosition(FVector2D(-ScreenMargin.X, -ScreenMargin.Y));
				MapSlot->SetSize(FVector2D(Minimap->GetMapSize(), Minimap->GetMapSize()));
			}
		}
	}
}

void USurvivorHudWidget::BuildDamageMeter(UCanvasPanel* RootCanvas)
{
	USizeBox* MeterBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DamageMeterPanel"));
	MeterBox->SetWidthOverride(DamageMeterWidth);
	MeterBox->SetVisibility(ESlateVisibility::Collapsed);
	DamageMeterPanel = MeterBox;
	if (UCanvasPanelSlot* MeterSlot = RootCanvas->AddChildToCanvas(MeterBox))
	{
		MeterSlot->SetAnchors(FAnchors(1.f, 0.f));
		MeterSlot->SetAlignment(FVector2D(1.f, 0.f));
		MeterSlot->SetAutoSize(true);
		MeterSlot->SetPosition(FVector2D(-ScreenMargin.X, ScreenMargin.Y + OptionsButtonSize.Y + 12.f));
	}

	UBorder* MeterBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	MeterBackground->SetBrushColor(DamageMeterBackgroundColor);
	MeterBackground->SetPadding(FMargin(10.f, 8.f, 10.f, 10.f));
	MeterBox->AddChild(MeterBackground);

	UVerticalBox* MeterColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	MeterBackground->AddChild(MeterColumn);

	DamageMeterTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DamageMeterTitle"));
	SurvivorUI::SetFontSize(DamageMeterTitle, DamageMeterTitleFontSize);
	DamageMeterTitle->SetColorAndOpacity(FSlateColor(SurvivorUI::SubText()));
	DamageMeterTitle->SetText(FText::Format(DamageMeterTitleFormat, FText::AsNumber(FMath::RoundToInt(DamageMeterWindow))));
	MeterColumn->AddChildToVerticalBox(DamageMeterTitle);

	DamageMeterRows.Reset();
	DamageMeterIconFrames.Reset();
	DamageMeterIcons.Reset();
	DamageMeterNames.Reset();
	DamageMeterValues.Reset();
	DamageMeterRates.Reset();
	DamageMeterBars.Reset();
	const int32 NumRows = FMath::Max(USurvivorWeaponSettings::Get()->MaxWeaponSlots, 1);
	for (int32 RowIndex = 0; RowIndex < NumRows; ++RowIndex)
	{
		UWidget* Row = BuildDamageMeterRow();
		Row->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* RowSlot = MeterColumn->AddChildToVerticalBox(Row))
		{
			RowSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		}
		DamageMeterRows.Add(Row);
	}
	DamageMeterRowIds.Init(NAME_None, NumRows);
	DamageMeterRefreshTimer = 0.f;
}

UWidget* USurvivorHudWidget::BuildDamageMeterRow()
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	auto MakeText = [this](int32 FontSize, const FLinearColor& Color) -> UTextBlock*
	{
		UTextBlock* TextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		SurvivorUI::SetFontSize(TextBlock, FontSize);
		TextBlock->SetColorAndOpacity(FSlateColor(Color));
		TextBlock->SetShadowOffset(FVector2D(1.f, 1.f));
		TextBlock->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
		return TextBlock;
	};

	// [아이콘]
	USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconBox->SetWidthOverride(DamageMeterIconSize);
	IconBox->SetHeightOverride(DamageMeterIconSize);
	if (UHorizontalBoxSlot* IconBoxSlot = Row->AddChildToHorizontalBox(IconBox))
	{
		IconBoxSlot->SetVerticalAlignment(VAlign_Center);
	}

	UBorder* IconFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	IconFrame->SetBrushColor(EmptySlotColor);
	IconFrame->SetPadding(FMargin(1.f));
	IconBox->AddChild(IconFrame);

	UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	IconFrame->AddChild(Icon);

	// 이름 ......... 피해
	//  [막대 ──────] 초당 피해
	UVerticalBox* InfoColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* InfoSlot = Row->AddChildToHorizontalBox(InfoColumn))
	{
		InfoSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		InfoSlot->SetVerticalAlignment(VAlign_Center);
		InfoSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	}

	UHorizontalBox* TopLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	InfoColumn->AddChildToVerticalBox(TopLine);

	UTextBlock* NameText = MakeText(DamageMeterNameFontSize, SurvivorUI::Text());
	NameText->SetClipping(EWidgetClipping::ClipToBounds);
	if (UHorizontalBoxSlot* NameSlot = TopLine->AddChildToHorizontalBox(NameText))
	{
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* ValueText = MakeText(DamageMeterValueFontSize, SurvivorUI::Text());
	ValueText->SetJustification(ETextJustify::Right);
	if (UHorizontalBoxSlot* ValueSlot = TopLine->AddChildToHorizontalBox(ValueText))
	{
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		ValueSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	}

	UHorizontalBox* BottomLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* BottomSlot = InfoColumn->AddChildToVerticalBox(BottomLine))
	{
		BottomSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	}

	USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BarBox->SetHeightOverride(DamageMeterBarHeight);
	if (UHorizontalBoxSlot* BarSlot = BottomLine->AddChildToHorizontalBox(BarBox))
	{
		BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BarSlot->SetVerticalAlignment(VAlign_Center);
	}

	UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	Bar->WidgetStyle
		.SetBackgroundImage(FSlateColorBrush(DamageMeterBarBackgroundColor))
		.SetFillImage(FSlateColorBrush(FLinearColor::White))
		.SetMarqueeImage(FSlateColorBrush(FLinearColor::White));
	Bar->SetPercent(0.f);
	BarBox->AddChild(Bar);

	UTextBlock* RateText = MakeText(DamageMeterSubFontSize, SurvivorUI::SubText());
	RateText->SetJustification(ETextJustify::Right);
	if (UHorizontalBoxSlot* RateSlot = BottomLine->AddChildToHorizontalBox(RateText))
	{
		RateSlot->SetVerticalAlignment(VAlign_Center);
		RateSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	}

	DamageMeterIconFrames.Add(IconFrame);
	DamageMeterIcons.Add(Icon);
	DamageMeterNames.Add(NameText);
	DamageMeterValues.Add(ValueText);
	DamageMeterRates.Add(RateText);
	DamageMeterBars.Add(Bar);
	return Row;
}

void USurvivorHudWidget::RefreshDamageMeter(float InDeltaTime)
{
	if (!DamageMeterPanel)
	{
		return;
	}

	const USurvivorWeaponComponent* Weapons = WeaponSource.Get();
	if (!Weapons || !USurvivorGameUserSettings::ShouldShowDamageMeter())
	{
		DamageMeterPanel->SetVisibility(ESlateVisibility::Collapsed);
		DamageMeterRefreshTimer = 0.f; // 다시 켜면 바로 채운다
		return;
	}

	DamageMeterRefreshTimer -= InDeltaTime;
	if (DamageMeterRefreshTimer > 0.f)
	{
		return;
	}
	DamageMeterRefreshTimer = FMath::Max(DamageMeterRefreshInterval, 0.05f);

	const TArray<FSurvivorDamageMeterEntry> Entries = Weapons->GetRecentDamage(DamageMeterWindow);
	if (Entries.Num() == 0)
	{
		DamageMeterPanel->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	DamageMeterPanel->SetVisibility(ESlateVisibility::HitTestInvisible);

	const USurvivorWeaponSettings* Settings = USurvivorWeaponSettings::Get();
	FNumberFormattingOptions Grouping;
	Grouping.UseGrouping = true;
	Grouping.MaximumFractionalDigits = 0;

	// 막대는 1등 무기 대비 비율
	const float TopDamage = Entries[0].Damage;
	for (int32 RowIndex = 0; RowIndex < DamageMeterRows.Num(); ++RowIndex)
	{
		if (!Entries.IsValidIndex(RowIndex))
		{
			DamageMeterRows[RowIndex]->SetVisibility(ESlateVisibility::Collapsed);
			DamageMeterRowIds[RowIndex] = NAME_None;
			continue;
		}

		const FSurvivorDamageMeterEntry& Entry = Entries[RowIndex];
		DamageMeterRows[RowIndex]->SetVisibility(ESlateVisibility::HitTestInvisible);

		// 순위가 바뀐 줄만 아이콘/이름/색을 다시 넣는다
		if (DamageMeterRowIds[RowIndex] != Entry.Id)
		{
			DamageMeterRowIds[RowIndex] = Entry.Id;
			const FLinearColor TypeColor = Settings->GetWeaponTypeColor(Entry.WeaponType);
			DamageMeterIconFrames[RowIndex]->SetBrushColor(FLinearColor(TypeColor.R * 0.45f, TypeColor.G * 0.45f, TypeColor.B * 0.45f, 0.9f));
			UObject* IconObject = Entry.Icon.IsValid() ? Entry.Icon.TryLoad() : nullptr;
			DamageMeterIcons[RowIndex]->SetBrushResourceObject(IconObject);
			DamageMeterIcons[RowIndex]->SetColorAndOpacity(IconObject ? FLinearColor::White : FLinearColor(TypeColor.R, TypeColor.G, TypeColor.B, 0.6f));
			DamageMeterNames[RowIndex]->SetText(Entry.Name);
			DamageMeterBars[RowIndex]->SetFillColorAndOpacity(TypeColor);
		}

		const bool bDealtDamage = Entry.Damage > 0.f;
		DamageMeterValues[RowIndex]->SetText(FText::AsNumber(FMath::RoundToInt(Entry.Damage), &Grouping));
		DamageMeterValues[RowIndex]->SetColorAndOpacity(FSlateColor(bDealtDamage ? SurvivorUI::Text() : SurvivorUI::SubText()));
		DamageMeterRates[RowIndex]->SetText(FText::Format(DamagePerSecondFormat, FText::AsNumber(FMath::RoundToInt(Entry.DamagePerSecond), &Grouping)));
		DamageMeterBars[RowIndex]->SetPercent(TopDamage > 0.f ? FMath::Clamp(Entry.Damage / TopDamage, 0.f, 1.f) : 0.f);
	}
}

#undef LOCTEXT_NAMESPACE
