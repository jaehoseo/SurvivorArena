// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorHealthBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/ProgressBar.h"
#include "Stats/SurvivorHealthComponent.h"

TSharedRef<SWidget> USurvivorHealthBarWidget::RebuildWidget()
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

void USurvivorHealthBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void USurvivorHealthBarWidget::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void USurvivorHealthBarWidget::SetHealthSource(USurvivorHealthComponent* InHealth)
{
	Unbind();

	HealthSource = InHealth;
	if (InHealth)
	{
		InHealth->OnHealthChanged.AddUniqueDynamic(this, &USurvivorHealthBarWidget::HandleHealthChanged);
	}
	Refresh();
}

void USurvivorHealthBarWidget::Unbind()
{
	if (USurvivorHealthComponent* OldHealth = HealthSource.Get())
	{
		OldHealth->OnHealthChanged.RemoveDynamic(this, &USurvivorHealthBarWidget::HandleHealthChanged);
	}
	HealthSource.Reset();
}

void USurvivorHealthBarWidget::HandleHealthChanged(USurvivorHealthComponent* HealthComponent, float Health, float MaxHealth)
{
	Refresh();
}

void USurvivorHealthBarWidget::Refresh()
{
	if (!Bar)
	{
		return; // 레이아웃이 아직 없으면 NativeConstruct 에서 다시
	}

	const USurvivorHealthComponent* HealthComponent = HealthSource.Get();
	const float Ratio = HealthComponent ? HealthComponent->GetHealthPercent() : 0.f;
	Bar->SetPercent(Ratio);
	Bar->SetFillColorAndOpacity(Ratio <= LowHealthRatio ? LowFillColor : FillColor);
}

void USurvivorHealthBarWidget::BuildDefaultLayout()
{
	// [배경 테두리 [■■■■■■■────]]  - 위젯 컴포넌트 DrawSize 를 꽉 채운다
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
	Frame->SetBrushColor(BackgroundColor);
	Frame->SetPadding(FMargin(BorderThickness));
	Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Frame;

	Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("Bar"));
	Bar->WidgetStyle
		.SetBackgroundImage(FSlateNoResource())
		.SetFillImage(FSlateColorBrush(FLinearColor::White))
		.SetMarqueeImage(FSlateColorBrush(FLinearColor::White));
	Bar->SetFillColorAndOpacity(FillColor);
	Bar->SetPercent(1.f);
	Frame->AddChild(Bar);
}
