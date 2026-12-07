// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivorCharacterSelectWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UVerticalBox;
class UWidget;
class USurvivorCharacterSelectWidget;
struct FSurvivorCharacterDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSurvivorCharacterConfirmedSignature, FName, CharacterId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivorCharacterSelectBackSignature);

/** 타일 버튼 클릭을 타일 번호와 함께 선택 화면에 넘긴다 (UButton::OnClicked 에는 인자가 없어서) */
UCLASS()
class SURVIVORARENA_API USurvivorCharacterTileClickProxy : public UObject
{
	GENERATED_BODY()

public:
	int32 TileIndex = INDEX_NONE;
	TWeakObjectPtr<USurvivorCharacterSelectWidget> Owner;

	UFUNCTION()
	void HandleClicked();
};

/**
 * 캐릭터 선택 화면 (타이틀에서 '게임 시작'을 누르면 뜬다).
 * - 왼쪽: 캐릭터 타일 (초상화 + 오른쪽 아래 시작 무기 계열 아이콘 + 이름 + 부제). 누르면 고른다
 * - 오른쪽: 고른 캐릭터의 설명, 기본 능력치 (기본값보다 높으면 초록, 낮으면 빨강), 시작 무기
 * - 아래: [뒤로] [시작]. 시작은 캐릭터를 골라야 눌린다
 * - 키: 방향키/게임패드 십자키·스틱으로 타일 이동, 숫자 1~9·0 바로 고르기 (0 = 10번째), Enter/Space(게임패드 A) 시작, Esc(게임패드 B) 뒤로
 * - 캐릭터 목록: 프로젝트 세팅 > 게임 > Survivor Stats > Characters (그 순서대로)
 * - 결과는 델리게이트로만 알린다 (처리: ATitlePlayerController)
 */
UCLASS()
class SURVIVORARENA_API USurvivorCharacterSelectWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USurvivorCharacterSelectWidget(const FObjectInitializer& ObjectInitializer);

	/** 처음 골라 둘 캐릭터 (지난번 선택). None 이거나 목록에 없으면 아무것도 고르지 않은 상태 */
	void SetSelectedCharacter(FName CharacterId);

	/** 지금 고른 캐릭터 (없으면 None) */
	FName GetSelectedCharacterId() const;

	/** 타일을 고른다 (INDEX_NONE = 선택 해제). 타일 클릭/키 입력이 부른다 */
	void SelectTile(int32 TileIndex);

	/** [시작]: 고른 캐릭터로 게임 시작 */
	UPROPERTY(BlueprintAssignable, Category = "CharacterSelect")
	FSurvivorCharacterConfirmedSignature OnCharacterConfirmed;

	/** [뒤로] / Esc: 타이틀 메뉴로 */
	UPROPERTY(BlueprintAssignable, Category = "CharacterSelect")
	FSurvivorCharacterSelectBackSignature OnBackRequested;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	// --- 배치 ---
	/** 한 줄의 타일 수 (10명 = 근접 한 줄 + 원거리·마법 한 줄) */
	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Layout", meta = (ClampMin = "1"))
	int32 Columns = 5;

	/** 타일 초상화 크기 (가로:세로 = 0.65) */
	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Layout")
	FVector2D PortraitSize = FVector2D(169.f, 260.f);

	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Layout")
	float TileSpacing = 14.f;

	/** 오른쪽 정보 창 너비 */
	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Layout")
	float InfoPanelWidth = 540.f;

	/** 정보 창 시작 무기 아이콘 크기 */
	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Layout")
	float WeaponIconSize = 60.f;

	/** 타일 초상화 오른쪽 아래에 겹치는 시작 무기 계열 아이콘 크기 (어두운 바탕 포함) */
	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Layout")
	float TileWeaponIconSize = 44.f;

	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Layout")
	FVector2D ButtonSize = FVector2D(200.f, 56.f);

	// --- 글자 ---
	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Style")
	int32 TitleFontSize = 44;

	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Style")
	int32 TileNameFontSize = 18;

	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Style")
	int32 TileSubtitleFontSize = 13;

	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Style")
	int32 NameFontSize = 34;

	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Style")
	int32 SectionFontSize = 19;

	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Style")
	int32 BodyFontSize = 16;

	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Style")
	int32 ButtonFontSize = 22;

	/** 기본값보다 높은 능력치 */
	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Style")
	FLinearColor BetterColor = FLinearColor(0.45f, 1.f, 0.55f, 1.f);

	/** 기본값보다 낮은 능력치 */
	UPROPERTY(EditDefaultsOnly, Category = "CharacterSelect|Style")
	FLinearColor WorseColor = FLinearColor(1.f, 0.48f, 0.42f, 1.f);

private:
	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleBackClicked();

	void Confirm();
	void MoveSelection(int32 Delta, bool bVertical);

	const FSurvivorCharacterDefinition* GetSelectedDefinition() const;

	void BuildDefaultLayout();
	UWidget* BuildTile(int32 TileIndex, const FSurvivorCharacterDefinition& Character);
	UButton* MakeButton(const FText& Label, bool bPrimary, UTextBlock*& OutLabel);
	UTextBlock* MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color, bool bBold = false);
	UWidget* MakeSeparator();
	void AddInfo(UWidget* Content, const FMargin& SlotPadding);
	void AddStatRow(const FSurvivorCharacterDefinition& Character, FName StatId);
	void AddWeaponRow(FName WeaponId);
	/** 무기 아이콘 (등급 색 테두리, 정사각형 Size). 아이콘이 없으면 빈 칸 */
	UWidget* MakeWeaponIcon(FName WeaponId, float Size);
	/** 무기의 계열 아이콘 (어두운 바탕 위 흰색, 정사각형 Size). 계열 아이콘이 없으면 MakeWeaponIcon */
	UWidget* MakeWeaponTypeBadge(FName WeaponId, float Size);

	/** 타일 강조/시작 버튼/정보 창을 SelectedIndex 에 맞춘다 */
	void RefreshSelection();
	void RefreshInfoPanel();

	/** 타일 순서 = Characters 순서 */
	TArray<FName> CharacterIds;

	int32 SelectedIndex = INDEX_NONE;

	/** 레이아웃을 만들기 전에 SetSelectedCharacter 로 받은 캐릭터 */
	FName PendingSelectedId;

	UPROPERTY(Transient)
	TArray<USurvivorCharacterTileClickProxy*> TileProxies;

	UPROPERTY(Transient)
	TArray<UButton*> TileButtons;

	/** 타일 테두리 (고른 타일만 강조 색) */
	UPROPERTY(Transient)
	TArray<UBorder*> TileFrames;

	UPROPERTY(Transient)
	TArray<UTextBlock*> TileNames;

	/** 오른쪽 정보 창 내용 (고를 때마다 다시 채운다) */
	UPROPERTY(Transient)
	UVerticalBox* InfoBox = nullptr;

	UPROPERTY(Transient)
	UButton* StartButton = nullptr;

	UPROPERTY(Transient)
	UButton* BackButton = nullptr;
};
