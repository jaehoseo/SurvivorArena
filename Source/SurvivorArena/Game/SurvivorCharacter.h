// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Stats/SurvivorStatSettings.h"
#include "SurvivorCharacter.generated.h"

class UAnimSequence;
class UCameraComponent;
class UMaterialInterface;
class USkeletalMesh;
class USpringArmComponent;
class UStaticMeshComponent;
class UWidgetComponent;
class USurvivorCameraOcclusionComponent;
class USurvivorExperienceComponent;
class USurvivorHealthComponent;
class USurvivorStatComponent;
class USurvivorWeaponComponent;

/**
 * 플레이어 캐릭터 (3인칭).
 * - WASD 이동, 마우스 시점, Space 점프 (게임패드 지원)
 * - 캐릭터: 타이틀의 캐릭터 선택 화면에서 고른 것 (USurvivorCharacterSelection). 고르지 않았으면 ini 의 CharacterId
 *   모델/애니메이션/스탯/시작 무기는 그 캐릭터 정의(프로젝트 세팅 > 게임 > Survivor Stats > Characters)를 따른다.
 *   캐릭터 정의의 모델은 아트 스타일 파일(Content/Data/ArtSets/<스타일>.json)이 채운다.
 *   정의에 메시가 없으면 DefaultGame.ini 의 [/Script/SurvivorArena.SurvivorCharacter] 모델 값을 쓴다 (기본값 없음 = 임시 원기둥)
 * - 모델 에셋이 아직 없으면 임시 원기둥 메시로 표시된다.
 * - 월드 컴포지션 타일이 늦게 올라오는 경우를 대비해, 바닥을 찾을 때까지 제자리에서 대기한 뒤 지면에 내려앉는다.
 * - 레벨/경험치: Experience 컴포넌트 (USurvivorExperienceComponent)
 * - 스탯: StatComponent (체력/방어력/이동 속도/경험치 배율/초당 재생, 캐릭터별 값은 프로젝트 세팅 > 게임 > Survivor Stats)
 *   이동 속도 스탯이 CharacterMovement 의 MaxWalkSpeed 가 된다.
 * - 체력: HealthComponent, 머리 위 체력 바: HealthBar (화면 공간 위젯, 로딩 중/착지 전에는 숨김)
 * - 무기/패시브: WeaponComponent (레벨업 보상으로 얻고, 무기는 쿨타임마다 자동 발동)
 * - 사망: 체력이 0 이 되면 입력/이동을 멈추고 DeathAnim 을 재생해 쓰러진 채로 있는다 (결과 화면은 ASurvivorPlayerController)
 * - 넉백: 몬스터 공격에 맞으면 밀려난다 (넉백 저항 스탯 적용). 조작은 그대로 되고 KnockbackDuration 동안 이동에 넉백 속도가 더해진다.
 *   넉백이 시작된 뒤 KnockbackImmunityTime 까지는 다시 밀리지 않는다
 * - 이동 애니의 노티파이(발소리)를 울린다
 * - 카메라: 스프링 암 960 / 높이 180 (처음 800 / 150 의 1.2배), 장애물에 밀려 들어오지 않는다 (충돌 검사 끔).
 *   카메라와 캐릭터 사이를 가리는 장애물은 CameraOcclusion 이 투명하게 한다
 */
UCLASS(Config = Game)
class SURVIVORARENA_API ASurvivorCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ASurvivorCharacter();

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Restart() override;

	USurvivorExperienceComponent* GetExperience() const { return Experience; }
	USurvivorStatComponent* GetStatComponent() const { return StatComponent; }
	USurvivorHealthComponent* GetHealthComponent() const { return HealthComponent; }
	USurvivorWeaponComponent* GetWeaponComponent() const { return WeaponComponent; }

	/** UGameplayStatics::ApplyDamage 등 엔진 피해를 체력 컴포넌트로 보낸다 (방어력 적용) */
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** 체력이 0 이 되어 쓰러졌는지 */
	bool IsDead() const { return bDead; }

	/**
	 * 넉백 (몬스터 공격). Distance = 공격 넉백 × (1 + 몬스터 넉백 강도). 여기서 넉백 저항 스탯을 적용한다.
	 * 쓰러졌거나, 착지 전이거나, 직전 넉백의 면역 시간 안이면 무시. 밀렸으면 true
	 */
	bool ApplyKnockback(const FVector& Direction, float Distance);

	bool IsKnockedBack() const { return bKnockedBack; }

	/** 공중에서 쓰러졌으면 땅에 닿을 때 이동을 끈다 */
	virtual void Landed(const FHitResult& Hit) override;

	/** 지형 타일이 올라와 바닥을 찾을 때까지 공중에서 멈춰 있는 중인지 (로딩 화면이 이 값을 본다) */
	bool IsWaitingForGround() const { return bWaitingForGround; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression")
	USurvivorExperienceComponent* Experience = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	USurvivorStatComponent* StatComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	USurvivorHealthComponent* HealthComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapons")
	USurvivorWeaponComponent* WeaponComponent = nullptr;

	/** 머리 위 체력 바 (USurvivorHealthBarWidget) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	UWidgetComponent* HealthBar = nullptr;

	/** 선택 화면을 거치지 않았을 때 쓰는 캐릭터 (프로젝트 세팅 > 게임 > Survivor Stats > Characters). None 이면 DefaultCharacterId */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Stats")
	FName CharacterId;

	/** 머리 위 체력 바 크기 (화면 픽셀) */
	UPROPERTY(EditDefaultsOnly, Category = "Stats")
	FVector2D HealthBarSize = FVector2D(100.f, 10.f);

	/** 캡슐 꼭대기에서 체력 바까지 높이 (cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Stats")
	float HealthBarHeightOffset = 50.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	USpringArmComponent* CameraBoom = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	UCameraComponent* FollowCamera = nullptr;

	/** 카메라와 캐릭터 사이를 가리는 장애물을 투명하게 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	USurvivorCameraOcclusionComponent* CameraOcclusion = nullptr;

	/** 캐릭터 모델이 없을 때 쓰는 임시 메시 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	UStaticMeshComponent* PlaceholderMesh = nullptr;

	// --- 모델. 캐릭터 정의에 메시가 있으면 그 값으로 바뀐다 ---
	UPROPERTY(EditDefaultsOnly, Config, Category = "Model")
	TSoftObjectPtr<USkeletalMesh> CharacterMesh;

	/** 머티리얼 칸 덮어쓰기 (비어 있는 칸은 메시 기본 머티리얼) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Model")
	TArray<TSoftObjectPtr<UMaterialInterface>> CharacterMaterials;

	UPROPERTY(EditDefaultsOnly, Config, Category = "Model")
	float MeshScale = 1.f;

	/** 메시를 캡슐 바닥에서 올리는 높이 (cm) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Model")
	float ModelHeightOffset = 0.f;

	/** 메시 앞 방향 보정 (도, 캐릭터 정의의 MeshYawOffset) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Model")
	float MeshYawOffset = 0.f;

	/** 메시에 붙이는 무기 등 (캐릭터 정의의 Equipment) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Model")
	TArray<FSurvivorCharacterEquip> Equipment;

	/** 충돌 캡슐 반지름 (cm) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Model")
	float CapsuleRadius = 30.f;

	/** 충돌 캡슐 절반 높이 (cm) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Model")
	float CapsuleHalfHeight = 100.f;

	// --- 애니메이션 ---
	UPROPERTY(EditDefaultsOnly, Config, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> IdleAnim;

	UPROPERTY(EditDefaultsOnly, Config, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> WalkAnim;

	UPROPERTY(EditDefaultsOnly, Config, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> RunAnim;

	/** 쓰러질 때 (마지막 프레임 유지) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> DeathAnim;

	/** 걷기 애니메이션 1배속 기준 이동 속도 (cm/s) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Animation")
	float WalkAnimSpeed = 180.f;

	/** 달리기 애니메이션 1배속 기준 이동 속도 (cm/s) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Animation")
	float RunAnimSpeed = 500.f;

	/** 넉백으로 밀리는 시간 (초). 그동안 플레이어 이동에 넉백 속도(처음이 가장 빠르고 0 까지 줄어듦)가 더해진다. 조작은 막지 않는다 */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Combat", meta = (ClampMin = "0.05", Units = "s"))
	float KnockbackDuration = 0.25f;

	/** 넉백이 시작된 뒤 이 시간(초) 동안은 다시 밀리지 않는다 (몬스터에 둘러싸여 계속 튕겨 다니지 않게) */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Combat", meta = (ClampMin = "0.0", Units = "s"))
	float KnockbackImmunityTime = 0.6f;

	/** 게임패드 회전 속도 (도/초) */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float BaseTurnRate = 90.f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float BaseLookUpRate = 60.f;

	/** 바닥 탐색: 현재 위치 기준 위/아래 탐색 거리 */
	UPROPERTY(EditDefaultsOnly, Category = "Spawn")
	float GroundSearchUp = 200.f;

	UPROPERTY(EditDefaultsOnly, Category = "Spawn")
	float GroundSearchDown = 20000.f;

	/** 이 시간이 지나도 바닥을 못 찾으면 경고 메시지 표시 */
	UPROPERTY(EditDefaultsOnly, Category = "Spawn")
	float GroundWaitWarningSeconds = 10.f;

private:
	/** 선택 화면에서 고른 캐릭터가 있으면 CharacterId 를 그것으로 바꾼다 */
	void ResolveCharacterId();

	/** 캐릭터 정의에 모델이 있으면 모델/애니 설정을 그 값으로 바꾼다 */
	void ApplyCharacterDefinitionModel();

	void ApplyCharacterModel();

	UFUNCTION()
	void HandleStatChanged(USurvivorStatComponent* InStatComponent, FName StatId, float NewValue, float OldValue);

	UFUNCTION()
	void HandleDeath(USurvivorHealthComponent* InHealthComponent, AActor* Killer);

	/** 체력 바 위젯에 체력을 연결하고, 로딩/착지 대기 중에는 숨긴다 */
	void UpdateHealthBar();

	void MoveForward(float Value);
	void MoveRight(float Value);
	void TurnAtRate(float Rate);
	void LookUpAtRate(float Rate);

	void BeginWaitForGround();
	bool TrySnapToGround();

	bool bWaitingForGround = false;
	bool bDead = false;
	bool bKnockedBack = false;
	float KnockbackEndTime = 0.f;
	float KnockbackImmuneUntil = -1.f;

	UPROPERTY(Transient)
	UAnimSequence* LoadedDeathAnim = nullptr;

	/** Equipment 로 만든 컴포넌트 (모델을 다시 적용하면 지우고 새로 만든다) */
	UPROPERTY(Transient)
	TArray<UStaticMeshComponent*> EquipmentComponents;

	void ApplyEquipment(USkeletalMeshComponent* MeshComponent);
	bool bHealthBarBound = false;
	bool bHealthBarShown = true;
	bool bWarnedNoGround = false;
	float GroundWaitElapsed = 0.f;
};
