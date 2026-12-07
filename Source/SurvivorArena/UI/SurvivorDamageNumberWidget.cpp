// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorDamageNumberWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Options/SurvivorGameUserSettings.h"

#define LOCTEXT_NAMESPACE "SurvivorDamageNumbers"

USurvivorDamageNumberWidget::USurvivorDamageNumberWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	DodgeText = LOCTEXT("Dodge", "회피");
}

TSharedRef<SWidget> USurvivorDamageNumberWidget::RebuildWidget()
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

void USurvivorDamageNumberWidget::BuildDefaultLayout()
{
	Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("NumberCanvas"));
	Canvas->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Canvas;

	TextPool.Reset();
	Entries.Reset();
	const int32 Count = FMath::Max(PoolSize, 1);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetVisibility(ESlateVisibility::Collapsed);
		Text->SetShadowOffset(FVector2D(1.f, 1.f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Text->SetJustification(ETextJustify::Center);
		if (UCanvasPanelSlot* TextSlot = Canvas->AddChildToCanvas(Text))
		{
			TextSlot->SetAutoSize(true);
			TextSlot->SetAlignment(FVector2D(0.5f, 1.f));
		}
		TextPool.Add(Text);
		Entries.AddDefaulted();
	}
	NextIndex = 0;
	NumActive = 0;
}

void USurvivorDamageNumberWidget::AddNumber(const FVector& WorldLocation, float Damage, bool bCritical)
{
	ShowText(WorldLocation, FText::AsNumber(FMath::Max(FMath::RoundToInt(Damage), 1)),
		bCritical ? CriticalColor : NormalColor, bCritical ? CriticalFontSize : FontSize, bCritical);
}

void USurvivorDamageNumberWidget::AddPlayerDamage(const FVector& WorldLocation, float Damage, bool bDodged)
{
	if (bDodged)
	{
		ShowText(WorldLocation, DodgeText, DodgeColor, FontSize, false);
		return;
	}
	if (Damage > 0.f)
	{
		ShowText(WorldLocation, FText::AsNumber(FMath::Max(FMath::RoundToInt(Damage), 1)), PlayerDamageColor, CriticalFontSize, true);
	}
}

void USurvivorDamageNumberWidget::ShowText(const FVector& WorldLocation, const FText& Text, const FLinearColor& Color, int32 Size, bool bBold)
{
	if (!USurvivorGameUserSettings::ShouldShowDamageNumbers() || TextPool.Num() == 0)
	{
		return;
	}

	const int32 Index = NextIndex;
	NextIndex = (NextIndex + 1) % TextPool.Num();

	FSurvivorDamageNumberEntry& Entry = Entries[Index];
	if (!Entry.bActive)
	{
		++NumActive;
	}
	Entry.bActive = true;
	Entry.Age = 0.f;
	Entry.WorldLocation = WorldLocation;
	// 같은 곳을 여러 번 때려도 겹치지 않게 조금 흩뜨린다
	Entry.RandomOffset = FVector2D(FMath::FRandRange(-18.f, 18.f), FMath::FRandRange(-8.f, 8.f));

	UTextBlock* TextBlock = TextPool[Index];
	TextBlock->SetText(Text);
	FSlateFontInfo FontInfo = TextBlock->Font;
	FontInfo.Size = Size;
	FontInfo.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
	TextBlock->SetFont(FontInfo);
	TextBlock->SetColorAndOpacity(FSlateColor(Color));
	TextBlock->SetRenderOpacity(1.f);
	TextBlock->SetVisibility(ESlateVisibility::Collapsed); // 위치를 잡은 다음 프레임부터 보인다
}

void USurvivorDamageNumberWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (NumActive == 0)
	{
		return;
	}

	APlayerController* PlayerController = GetOwningPlayer();
	const float SafeLifetime = FMath::Max(Lifetime, 0.1f);
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		FSurvivorDamageNumberEntry& Entry = Entries[Index];
		if (!Entry.bActive)
		{
			continue;
		}

		UTextBlock* Text = TextPool[Index];
		Entry.Age += InDeltaTime;
		if (Entry.Age >= SafeLifetime || !PlayerController)
		{
			Entry.bActive = false;
			--NumActive;
			Text->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		FVector2D ScreenPosition;
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PlayerController, Entry.WorldLocation, ScreenPosition, false))
		{
			Text->SetVisibility(ESlateVisibility::Collapsed); // 카메라 뒤
			continue;
		}

		const float Alpha = Entry.Age / SafeLifetime;
		ScreenPosition += Entry.RandomOffset - FVector2D(0.f, RiseDistance * Alpha);
		if (UCanvasPanelSlot* TextSlot = Cast<UCanvasPanelSlot>(Text->Slot))
		{
			TextSlot->SetPosition(ScreenPosition);
		}

		// 마지막 40% 동안 사라진다
		Text->SetRenderOpacity(FMath::Clamp((1.f - Alpha) / 0.4f, 0.f, 1.f));
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

#undef LOCTEXT_NAMESPACE
