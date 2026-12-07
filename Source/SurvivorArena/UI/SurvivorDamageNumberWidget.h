// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivorDamageNumberWidget.generated.h"

class UCanvasPanel;
class UTextBlock;

/** 떠 있는 숫자 하나 (USurvivorDamageNumberWidget 내부용) */
struct FSurvivorDamageNumberEntry
{
	FVector WorldLocation = FVector::ZeroVector;
	FVector2D RandomOffset = FVector2D::ZeroVector;
	float Age = 0.f;
	bool bActive = false;
};

/**
 * 몬스터 머리 위에 떠오르는 데미지 숫자 (화면 전체 캔버스, 텍스트를 미리 만들어 돌려 쓴다).
 * 옵션의 '데미지 숫자 표시'가 꺼져 있으면 표시하지 않는다.
 */
UCLASS()
class SURVIVORARENA_API USurvivorDamageNumberWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorDamageNumberWidget(const FObjectInitializer& ObjectInitializer);

	/** 적이 받은 피해 */
	void AddNumber(const FVector& WorldLocation, float Damage, bool bCritical);

	/** 플레이어가 받은 피해 (빨간 숫자) / 회피 */
	void AddPlayerDamage(const FVector& WorldLocation, float Damage, bool bDodged);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 동시에 보이는 숫자 최대 개수 (넘치면 가장 오래된 것부터 다시 씀) */
	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers", meta = (ClampMin = "1"))
	int32 PoolSize = 80;

	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers", meta = (ClampMin = "0.1", Units = "s"))
	float Lifetime = 0.8f;

	/** 사라지는 동안 위로 올라가는 거리 (화면 단위) */
	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers")
	float RiseDistance = 48.f;

	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers")
	int32 FontSize = 18;

	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers")
	int32 CriticalFontSize = 24;

	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers")
	FLinearColor NormalColor = FLinearColor(1.f, 1.f, 1.f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers")
	FLinearColor CriticalColor = FLinearColor(1.f, 0.78f, 0.2f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers")
	FLinearColor PlayerDamageColor = FLinearColor(1.f, 0.25f, 0.2f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers")
	FLinearColor DodgeColor = FLinearColor(0.55f, 0.85f, 1.f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "DamageNumbers")
	FText DodgeText;

private:
	void BuildDefaultLayout();
	void ShowText(const FVector& WorldLocation, const FText& Text, const FLinearColor& Color, int32 Size, bool bBold);

	UPROPERTY(Transient)
	UCanvasPanel* Canvas = nullptr;

	/** Entries 와 같은 순서 */
	UPROPERTY(Transient)
	TArray<UTextBlock*> TextPool;

	TArray<FSurvivorDamageNumberEntry> Entries;
	int32 NextIndex = 0;
	int32 NumActive = 0;
};
