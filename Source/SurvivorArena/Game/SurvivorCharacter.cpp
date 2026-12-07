// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Combat/SurvivorKnockback.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "Game/SurvivorCameraOcclusionComponent.h"
#include "Game/SurvivorCharacterSelection.h"
#include "Materials/MaterialInterface.h"
#include "Progression/SurvivorExperienceComponent.h"
#include "Stats/SurvivorHealthComponent.h"
#include "Stats/SurvivorStatComponent.h"
#include "Stats/SurvivorStatSettings.h"
#include "SurvivorAnimInstance.h"
#include "SurvivorPlayerController.h"
#include "UI/SurvivorHealthBarWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/SurvivorSkillField.h"
#include "Weapons/SurvivorWeaponComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorCharacter, Log, All);

namespace SurvivorCharacterPrivate
{
	// 캐릭터 메시는 +Y 를 앞으로 보고 만들어져 -90° 돌려 붙인다 (UE 마네킹과 같음)
	const FRotator MeshRelativeRotation(0.f, -90.f, 0.f);
}

ASurvivorCharacter::ASurvivorCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(CapsuleRadius, CapsuleHalfHeight);

	// 카메라 방향으로 이동하고, 캐릭터는 이동 방향을 바라본다
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 720.f, 0.f);
	Movement->MaxWalkSpeed = 500.f; // 실제 값은 이동 속도 스탯 (PostInitializeComponents)
	Movement->JumpZVelocity = 600.f;
	Movement->AirControl = 0.3f;

	Experience = CreateDefaultSubobject<USurvivorExperienceComponent>(TEXT("Experience"));
	StatComponent = CreateDefaultSubobject<USurvivorStatComponent>(TEXT("Stats"));
	HealthComponent = CreateDefaultSubobject<USurvivorHealthComponent>(TEXT("Health"));
	WeaponComponent = CreateDefaultSubobject<USurvivorWeaponComponent>(TEXT("Weapons"));

	// 머리 위 체력 바: 화면 공간이라 거리와 상관없이 같은 크기로 보인다
	HealthBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBar"));
	HealthBar->SetupAttachment(RootComponent);
	HealthBar->SetWidgetSpace(EWidgetSpace::Screen);
	HealthBar->SetWidgetClass(USurvivorHealthBarWidget::StaticClass());
	HealthBar->SetDrawSize(HealthBarSize);
	HealthBar->SetPivot(FVector2D(0.5f, 0.5f));
	HealthBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HealthBar->SetGenerateOverlapEvents(false);
	HealthBar->SetRelativeLocation(FVector(0.f, 0.f, CapsuleHalfHeight + HealthBarHeightOffset));

	// 처음 값(암 800, 높이 150)의 1.2배: 같은 구도로 20% 멀리서 비춘다
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 960.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 180.f);
	CameraBoom->bUsePawnControlRotation = true;
	// 장애물이 있어도 카메라를 당기지 않는다 (가리는 장애물은 CameraOcclusion 이 투명하게)
	CameraBoom->bDoCollisionTest = false;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	CameraOcclusion = CreateDefaultSubobject<USurvivorCameraOcclusionComponent>(TEXT("CameraOcclusion"));

	// 캐릭터 메시: 애님 블루프린트 대신 C++ 애님 인스턴스 사용
	USkeletalMeshComponent* MeshComponent = GetMesh();
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.f, 0.f, ModelHeightOffset - CapsuleHalfHeight), SurvivorCharacterPrivate::MeshRelativeRotation);
	MeshComponent->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	MeshComponent->SetAnimInstanceClass(USurvivorAnimInstance::StaticClass());

	// 기본 모델은 없다: 캐릭터 정의(아트 스타일 파일이 채움)의 모델을 쓰고, 그것도 없으면 아래 임시 원기둥

	// 임시 메시: 엔진 기본 원기둥(지름 100, 높이 100, 중심 피벗)을 캡슐 크기에 맞춤
	PlaceholderMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderMesh"));
	PlaceholderMesh->SetupAttachment(RootComponent);
	PlaceholderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		PlaceholderMesh->SetStaticMesh(CylinderMesh.Object);
	}
}

void ASurvivorCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ResolveCharacterId();
	ApplyCharacterDefinitionModel();
	ApplyCharacterModel();

	// 캐릭터 스탯 초기화 → 이동 속도 반영 (체력은 HealthComponent 의 BeginPlay 에서 최대치로 채움)
	StatComponent->OnStatChanged.AddUniqueDynamic(this, &ASurvivorCharacter::HandleStatChanged);
	StatComponent->InitializeForCharacter(CharacterId);
	GetCharacterMovement()->MaxWalkSpeed = StatComponent->GetStat(SurvivorStats::MoveSpeed());
}

void ASurvivorCharacter::HandleStatChanged(USurvivorStatComponent* InStatComponent, FName StatId, float NewValue, float OldValue)
{
	if (StatId == SurvivorStats::MoveSpeed())
	{
		GetCharacterMovement()->MaxWalkSpeed = NewValue;
	}
}

float ASurvivorCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	return HealthComponent ? HealthComponent->ApplyDamage(Damage, DamageCauser) : Damage;
}

void ASurvivorCharacter::UpdateHealthBar()
{
	UUserWidget* BarWidget = HealthBar ? HealthBar->GetUserWidgetObject() : nullptr;
	if (!BarWidget)
	{
		return; // 위젯 컴포넌트가 아직 위젯을 만들지 않았으면 다음 Tick 에
	}

	if (!bHealthBarBound)
	{
		if (USurvivorHealthBarWidget* HealthBarWidget = Cast<USurvivorHealthBarWidget>(BarWidget))
		{
			HealthBarWidget->SetHealthSource(HealthComponent);
		}
		bHealthBarBound = true;
	}

	// 로딩 화면이 떠 있거나 아직 땅을 못 찾았거나 쓰러졌으면 숨긴다
	bool bShow = !bWaitingForGround && !bDead;
	if (const ASurvivorPlayerController* SurvivorController = Cast<ASurvivorPlayerController>(GetController()))
	{
		bShow = bShow && !SurvivorController->IsLoadingScreenActive();
	}

	if (bShow != bHealthBarShown)
	{
		bHealthBarShown = bShow;
		BarWidget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void ASurvivorCharacter::ResolveCharacterId()
{
	const USurvivorCharacterSelection* Selection = USurvivorCharacterSelection::Get(this);
	if (!Selection || !Selection->HasSelection())
	{
		return; // 게임 맵을 바로 열었으면 ini 의 CharacterId
	}

	const FName SelectedId = Selection->GetSelectedCharacterId();
	if (USurvivorStatSettings::Get()->FindCharacter(SelectedId))
	{
		CharacterId = SelectedId;
	}
	else
	{
		UE_LOG(LogSurvivorCharacter, Warning, TEXT("Selected character '%s' is not in Survivor Stats > Characters. Using '%s'."),
			*SelectedId.ToString(), *CharacterId.ToString());
	}
}

void ASurvivorCharacter::ApplyCharacterDefinitionModel()
{
	const USurvivorStatSettings* Settings = USurvivorStatSettings::Get();
	const FSurvivorCharacterDefinition* Definition = Settings->FindCharacter(CharacterId.IsNone() ? Settings->DefaultCharacterId : CharacterId);
	if (!Definition || Definition->Mesh.IsNull())
	{
		return; // 정의에 모델이 없으면 [/Script/SurvivorArena.SurvivorCharacter] 값 그대로
	}

	CharacterMesh = Definition->Mesh;
	CharacterMaterials = Definition->Materials;
	MeshScale = Definition->MeshScale;
	ModelHeightOffset = Definition->ModelHeightOffset;
	MeshYawOffset = Definition->MeshYawOffset;
	Equipment = Definition->Equipment;
	IdleAnim = Definition->IdleAnim;
	WalkAnim = Definition->WalkAnim;
	RunAnim = Definition->RunAnim;
	if (!Definition->DeathAnim.IsNull())
	{
		DeathAnim = Definition->DeathAnim;
	}
	WalkAnimSpeed = Definition->WalkAnimSpeed;
	RunAnimSpeed = Definition->RunAnimSpeed;
}

void ASurvivorCharacter::ApplyCharacterModel()
{
	// Config 값은 생성자 이후에 적용되므로 여기서 크기/위치를 다시 맞춘다
	GetCapsuleComponent()->SetCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
	HealthBar->SetDrawSize(HealthBarSize);
	HealthBar->SetRelativeLocation(FVector(0.f, 0.f, CapsuleHalfHeight + HealthBarHeightOffset));
	PlaceholderMesh->SetRelativeScale3D(FVector(CapsuleRadius / 50.f, CapsuleRadius / 50.f, CapsuleHalfHeight / 50.f));

	USkeletalMeshComponent* MeshComponent = GetMesh();
	const FVector MeshLocation(0.f, 0.f, ModelHeightOffset - CapsuleHalfHeight);
	const FRotator MeshRotation = SurvivorCharacterPrivate::MeshRelativeRotation + FRotator(0.f, MeshYawOffset, 0.f);
	MeshComponent->SetRelativeLocationAndRotation(MeshLocation, MeshRotation);
	MeshComponent->SetRelativeScale3D(FVector(MeshScale));
	CacheInitialMeshOffset(MeshLocation, MeshRotation);

	USkeletalMesh* LoadedMesh = CharacterMesh.IsNull() ? nullptr : CharacterMesh.LoadSynchronous();
	if (!LoadedMesh)
	{
		UE_LOG(LogSurvivorCharacter, Warning, TEXT("Character mesh '%s' is not in this project. Using the placeholder."),
			*CharacterMesh.ToString());
		PlaceholderMesh->SetVisibility(true);
		return;
	}

	MeshComponent->SetSkeletalMesh(LoadedMesh);
	PlaceholderMesh->SetVisibility(false);
	ApplyEquipment(MeshComponent);

	// 머티리얼 칸 덮어쓰기 (같은 메시의 다른 색 등)
	for (int32 SlotIndex = 0; SlotIndex < CharacterMaterials.Num(); ++SlotIndex)
	{
		if (CharacterMaterials[SlotIndex].IsNull())
		{
			continue;
		}
		if (UMaterialInterface* Material = CharacterMaterials[SlotIndex].LoadSynchronous())
		{
			MeshComponent->SetMaterial(SlotIndex, Material);
		}
		else
		{
			UE_LOG(LogSurvivorCharacter, Warning, TEXT("Character material '%s' is not in this project."), *CharacterMaterials[SlotIndex].ToString());
		}
	}

	UAnimSequence* LoadedIdle = IdleAnim.IsNull() ? nullptr : IdleAnim.LoadSynchronous();
	UAnimSequence* LoadedWalk = WalkAnim.IsNull() ? nullptr : WalkAnim.LoadSynchronous();
	UAnimSequence* LoadedRun = RunAnim.IsNull() ? nullptr : RunAnim.LoadSynchronous();
	if (!LoadedIdle || !LoadedWalk || !LoadedRun)
	{
		UE_LOG(LogSurvivorCharacter, Warning, TEXT("Some locomotion animations are missing (Idle=%s Walk=%s Run=%s)."),
			LoadedIdle ? TEXT("ok") : TEXT("missing"), LoadedWalk ? TEXT("ok") : TEXT("missing"), LoadedRun ? TEXT("ok") : TEXT("missing"));
	}

	LoadedDeathAnim = DeathAnim.IsNull() ? nullptr : DeathAnim.LoadSynchronous();

	if (USurvivorAnimInstance* AnimInstance = Cast<USurvivorAnimInstance>(MeshComponent->GetAnimInstance()))
	{
		// 메시를 키우면 보폭도 커지므로 기준 속도에 스케일을 곱한다 (재생 속도 = 이동 속도 / (기준 속도 × 스케일))
		AnimInstance->SetLocomotionAnims(LoadedIdle, LoadedWalk, LoadedRun, WalkAnimSpeed * MeshScale, RunAnimSpeed * MeshScale);
		// 플레이어는 한 명이므로 발소리 노티파이를 울린다
		AnimInstance->SetLocomotionNotifiesEnabled(true);
	}
	else
	{
		UE_LOG(LogSurvivorCharacter, Warning, TEXT("SurvivorAnimInstance was not created for %s."), *GetName());
	}
}

void ASurvivorCharacter::ApplyEquipment(USkeletalMeshComponent* MeshComponent)
{
	for (UStaticMeshComponent* Old : EquipmentComponents)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	EquipmentComponents.Reset();

	for (const FSurvivorCharacterEquip& Equip : Equipment)
	{
		UStaticMesh* EquipMesh = Equip.Mesh.IsNull() ? nullptr : Equip.Mesh.LoadSynchronous();
		if (!EquipMesh)
		{
			UE_LOG(LogSurvivorCharacter, Warning, TEXT("Equipment mesh '%s' is not in this project."), *Equip.Mesh.ToString());
			continue;
		}
		if (!Equip.Socket.IsNone() && !MeshComponent->DoesSocketExist(Equip.Socket))
		{
			UE_LOG(LogSurvivorCharacter, Warning, TEXT("Equipment socket '%s' is not on %s."), *Equip.Socket.ToString(),
				*GetNameSafe(MeshComponent->SkeletalMesh));
		}

		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
		Component->SetStaticMesh(EquipMesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetupAttachment(MeshComponent, Equip.Socket);
		// 소켓 뼈에 배율이 있으면(KayKit 뿌리 x100) 장비가 그만큼 커지므로 상대 위치/배율을 나눈다
		const FVector BoneScale = SurvivorFxUtil::GetSocketBoneScale(MeshComponent, Equip.Socket);
		Component->SetRelativeTransform(FTransform(Equip.Rotation, Equip.Location / BoneScale, FVector(Equip.Scale) / BoneScale));
		Component->RegisterComponent();
		EquipmentComponents.Add(Component);
	}
}

void ASurvivorCharacter::BeginPlay()
{
	Super::BeginPlay();
	BeginWaitForGround();

	if (HealthComponent)
	{
		HealthComponent->OnDeath.AddUniqueDynamic(this, &ASurvivorCharacter::HandleDeath);
	}
}

void ASurvivorCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	if (bDead)
	{
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
}

void ASurvivorCharacter::HandleDeath(USurvivorHealthComponent* InHealthComponent, AActor* Killer)
{
	if (bDead)
	{
		return;
	}
	bDead = true;

	// 입력/이동 정지 (카메라는 그대로)
	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		DisableInput(PlayerController);
	}
	SurvivorKnockback::Stop(this);
	bKnockedBack = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement->IsFalling())
	{
		// 점프/낙하 중이면 그대로 떨어지게 두고 (수평 속도만 없앰) 착지할 때 멈춘다 (Landed)
		Movement->Velocity.X = 0.f;
		Movement->Velocity.Y = 0.f;
	}
	else
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	// 쓰러지는 동작 (끝 프레임 유지)
	if (LoadedDeathAnim)
	{
		if (USurvivorAnimInstance* AnimInstance = Cast<USurvivorAnimInstance>(GetMesh()->GetAnimInstance()))
		{
			AnimInstance->PlayAction(LoadedDeathAnim, 1.f, 0.2f, true);
		}
	}

	UE_LOG(LogSurvivorCharacter, Log, TEXT("Player died (killer: %s)."), *GetNameSafe(Killer));
}

bool ASurvivorCharacter::ApplyKnockback(const FVector& Direction, float Distance)
{
	UWorld* World = GetWorld();
	if (bDead || bWaitingForGround || !World)
	{
		return false;
	}

	const float Now = World->GetTimeSeconds();
	if (Now < KnockbackImmuneUntil)
	{
		return false;
	}

	const float Resistance = StatComponent ? StatComponent->GetStat(SurvivorStats::KnockbackResistance()) : 0.f;
	const float FinalDistance = SurvivorKnockback::ApplyResistance(Distance, Resistance);
	// 조작은 막지 않고 이동에 넉백 속도를 더한다 (Additive)
	if (!SurvivorKnockback::Apply(this, Direction, FinalDistance, KnockbackDuration, true))
	{
		return false;
	}

	bKnockedBack = true;
	KnockbackEndTime = Now + KnockbackDuration;
	KnockbackImmuneUntil = Now + FMath::Max(KnockbackImmunityTime, KnockbackDuration);
	return true;
}

void ASurvivorCharacter::Restart()
{
	// ACharacter::Restart()가 기본 이동 모드로 되돌리므로, 대기 중이면 다시 멈춘다
	Super::Restart();
	if (bWaitingForGround)
	{
		GetCharacterMovement()->DisableMovement();
	}
}

void ASurvivorCharacter::BeginWaitForGround()
{
	bWaitingForGround = true;
	bWarnedNoGround = false;
	GroundWaitElapsed = 0.f;
	GetCharacterMovement()->DisableMovement();
}

void ASurvivorCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateHealthBar();

	if (bKnockedBack && GetWorld()->GetTimeSeconds() >= KnockbackEndTime)
	{
		bKnockedBack = false;
	}

	if (!bWaitingForGround)
	{
		return;
	}

	if (TrySnapToGround())
	{
		bWaitingForGround = false;
		return;
	}

	// 아직 타일(지형)이 안 올라왔으면 계속 제자리에서 대기
	if (GetCharacterMovement()->MovementMode != MOVE_None)
	{
		GetCharacterMovement()->DisableMovement();
	}

	GroundWaitElapsed += DeltaSeconds;
	if (!bWarnedNoGround && GroundWaitElapsed >= GroundWaitWarningSeconds)
	{
		bWarnedNoGround = true;
		UE_LOG(LogSurvivorCharacter, Warning, TEXT("No ground found below %s after %.0f s. Is the map (world composition tiles) loaded, and is the spawn location correct?"),
			*GetActorLocation().ToString(), GroundWaitElapsed);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Yellow, TEXT("바닥을 찾지 못했습니다. 맵 타일이 로드됐는지, 시작 위치가 맞는지 확인하세요."));
		}
	}
}

bool ASurvivorCharacter::TrySnapToGround()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector CurrentLocation = GetActorLocation();
	const FVector TraceStart = CurrentLocation + FVector(0.f, 0.f, GroundSearchUp);
	const FVector TraceEnd = CurrentLocation - FVector(0.f, 0.f, GroundSearchDown);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SurvivorGroundSnap), false, this);
	FHitResult GroundHit;
	if (!World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, ECC_Pawn, QueryParams))
	{
		return false;
	}

	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector GroundedLocation(CurrentLocation.X, CurrentLocation.Y, GroundHit.ImpactPoint.Z + HalfHeight + 2.f);
	SetActorLocation(GroundedLocation, false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	UE_LOG(LogSurvivorCharacter, Log, TEXT("Grounded at %s after %.1f s."), *GroundedLocation.ToString(), GroundWaitElapsed);
	return true;
}

void ASurvivorCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	check(PlayerInputComponent);

	PlayerInputComponent->BindAction("Jump", IE_Pressed, this, &ACharacter::Jump);
	PlayerInputComponent->BindAction("Jump", IE_Released, this, &ACharacter::StopJumping);

	PlayerInputComponent->BindAxis("MoveForward", this, &ASurvivorCharacter::MoveForward);
	PlayerInputComponent->BindAxis("MoveRight", this, &ASurvivorCharacter::MoveRight);

	// 마우스: 입력값 그대로, 게임패드: 초당 회전 속도 기반
	PlayerInputComponent->BindAxis("Turn", this, &APawn::AddControllerYawInput);
	PlayerInputComponent->BindAxis("LookUp", this, &APawn::AddControllerPitchInput);
	PlayerInputComponent->BindAxis("TurnRate", this, &ASurvivorCharacter::TurnAtRate);
	PlayerInputComponent->BindAxis("LookUpRate", this, &ASurvivorCharacter::LookUpAtRate);
}

void ASurvivorCharacter::MoveForward(float Value)
{
	if (Controller && Value != 0.f)
	{
		const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
		AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Value);
	}
}

void ASurvivorCharacter::MoveRight(float Value)
{
	if (Controller && Value != 0.f)
	{
		const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
		AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Value);
	}
}

void ASurvivorCharacter::TurnAtRate(float Rate)
{
	if (Rate != 0.f)
	{
		AddControllerYawInput(Rate * BaseTurnRate * GetWorld()->GetDeltaSeconds());
	}
}

void ASurvivorCharacter::LookUpAtRate(float Rate)
{
	if (Rate != 0.f)
	{
		AddControllerPitchInput(Rate * BaseLookUpRate * GetWorld()->GetDeltaSeconds());
	}
}
