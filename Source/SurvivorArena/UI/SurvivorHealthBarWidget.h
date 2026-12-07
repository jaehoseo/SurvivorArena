// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivorHealthBarWidget.generated.h"

class UProgressBar;
class USurvivorHealthComponent;

/**
 * 캐릭터 머리 위 체력 바 (ASurvivorCharacter 의 UWidgetComponent, 화면 공간).
 * SetHealthSource() 로 받은 체력 컴포넌트를 따라간다. 크기는 위젯 컴포넌트의 DrawSize 에 맞춰 늘어난다.
 */
UCLASS()
class SURVIVORARENA_API USurvivorHealthBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 표시할 체력. nullptr 이면 바를 비운다 */
	void SetHealthSource(USurvivorHealthComponent* InHealth);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, Category = "HealthBar|Style")
	FLinearColor FillColor = FLinearColor(0.85f, 0.16f, 0.12f, 1.f);

	/** 체력이 이 비율 이하이면 LowFillColor */
	UPROPERTY(EditDefaultsOnly, Category = "HealthBar|Style", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LowHealthRatio = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "HealthBar|Style")
	FLinearColor LowFillColor = FLinearColor(1.f, 0.45f, 0.1f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "HealthBar|Style")
	FLinearColor BackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.65f);

	/** 바 테두리 두께 (배경색) */
	UPROPERTY(EditDefaultsOnly, Category = "HealthBar|Style")
	float BorderThickness = 2.f;

private:
	UFUNCTION()
	void HandleHealthChanged(USurvivorHealthComponent* HealthComponent, float Health, float MaxHealth);

	void BuildDefaultLayout();
	void Refresh();
	void Unbind();

	UPROPERTY(Transient)
	UProgressBar* Bar = nullptr;

	TWeakObjectPtr<USurvivorHealthComponent> HealthSource;
};
