// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorMonster.h"

#include "Animation/AnimSequence.h"
#include "Combat/SurvivorKnockback.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Controller.h"
#include "Game/SurvivorAnimInstance.h"
#include "Game/SurvivorCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "LandscapeProxy.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Monster/SurvivorAreaWarning.h"
#include "Monster/SurvivorMonsterProjectile.h"
#include "Monster/SurvivorMonsterSettings.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Pickups/SurvivorPickupSubsystem.h"
#include "Sound/SoundBase.h"
#include "Stats/SurvivorHealthComponent.h"
#include "Weapons/SurvivorSkillField.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorMonster, Log, All);

namespace SurvivorMonsterPrivate
{
	// 메시는 +Y 를 앞으로 보고 만들어져 -90° 돌려 붙인다 (UE 마네킹과 같음)
	const FRotator MeshRelativeRotation(0.f, -90.f, 0.f);
}

ASurvivorMonster::ASurvivorMonster()
{
	PrimaryActorTick.bCanEverTick = true;

	// 컨트롤러 없이 움직인다 (이동 입력은 Tick 에서 직접 넣음)
	AutoPossessAI = EAutoPossessAI::Disabled;
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(30.f, 70.f);
	Capsule->SetCollisionProfileName(TEXT("SurvivorMonster")); // 플레이어와 같은 Pawn 판정 (실제 프로필은 ApplyDefinition 에서 설정값으로 다시 지정)
	Capsule->CanCharacterStepUpOn = ECB_No;     // 플레이어나 다른 몬스터가 머리 위로 올라타지 않도록
	Capsule->SetGenerateOverlapEvents(false);   // 수백 마리가 움직일 때 겹침 갱신 비용 절약

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, TurnRate, 0.f);
	Movement->MaxWalkSpeed = 250.f;
	Movement->bEnablePhysicsInteraction = false;

	// 애님 블루프린트 없이 플레이어와 같은 C++ 애님 인스턴스 사용
	USkeletalMeshComponent* MeshComponent = GetMesh();
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetGenerateOverlapEvents(false);
	MeshComponent->SetRelativeRotation(SurvivorMonsterPrivate::MeshRelativeRotation);
	MeshComponent->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	MeshComponent->SetAnimInstanceClass(USurvivorAnimInstance::StaticClass());
	// 화면에 안 보이면 애니메이션 갱신을 건너뛰고, 멀리 있는 몬스터는 갱신 빈도를 낮춘다
	MeshComponent->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	MeshComponent->bEnableUpdateRateOptimizations = true;
	// 바닥 데칼(보스 발밑 원, 장판 예고)이 몬스터 몸에 묻지 않게
	MeshComponent->bReceivesDecals = false;
}

void ASurvivorMonster::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->RotationRate = FRotator(0.f, TurnRate, 0.f);
	ApplyAnimations();
}

void ASurvivorMonster::ApplyDefinition(const FSurvivorMonsterDefinition& Definition, FName CollisionProfile, const FSurvivorMonsterScale& Scale)
{
	MonsterId = Definition.Id;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!CollisionProfile.IsNone())
	{
		Capsule->SetCollisionProfileName(CollisionProfile);
	}
	// 반경이 반높이보다 크면 엔진이 반높이를 반경까지 늘린다 (GetCapsuleHalfHeight 가 같은 값)
	const float CapsuleHalfHeight = Definition.GetCapsuleHalfHeight();
	Capsule->SetCapsuleSize(Definition.CapsuleRadius, CapsuleHalfHeight);
	BodyHalfHeight = Definition.BodyHalfHeight > 0.f ? FMath::Min(Definition.BodyHalfHeight, CapsuleHalfHeight) : 0.f;

	BaseMoveSpeed = Definition.MoveSpeed * FMath::Max(Scale.MoveSpeed, 0.1f);
	UpdateMoveSpeed();

	USkeletalMeshComponent* MeshComponent = GetMesh();
	const FVector MeshLocation(0.f, 0.f, Definition.ModelHeightOffset - CapsuleHalfHeight); // 발 = 캡슐 바닥
	const FRotator MeshRotation = SurvivorMonsterPrivate::MeshRelativeRotation + FRotator(0.f, Definition.MeshYawOffset, 0.f);
	MeshComponent->SetRelativeLocationAndRotation(MeshLocation, MeshRotation);
	MeshComponent->SetRelativeScale3D(FVector(Definition.MeshScale));
	CacheInitialMeshOffset(MeshLocation, MeshRotation);

	USkeletalMesh* LoadedMesh = Definition.Mesh.IsNull() ? nullptr : Definition.Mesh.LoadSynchronous();
	if (LoadedMesh)
	{
		MeshComponent->SetSkeletalMesh(LoadedMesh);

		// 머티리얼 교체 (같은 메시를 색만 바꿔 여러 몬스터로 쓸 때)
		const int32 NumSlots = MeshComponent->GetNumMaterials();
		for (int32 SlotIndex = 0; SlotIndex < Definition.Materials.Num(); ++SlotIndex)
		{
			const TSoftObjectPtr<UMaterialInterface>& MaterialPtr = Definition.Materials[SlotIndex];
			if (MaterialPtr.IsNull())
			{
				continue;
			}
			if (SlotIndex >= NumSlots)
			{
				UE_LOG(LogSurvivorMonster, Warning, TEXT("[%s] Material slot %d does not exist on %s (it has %d)."),
					*MonsterId.ToString(), SlotIndex, *LoadedMesh->GetName(), NumSlots);
				continue;
			}
			if (UMaterialInterface* Material = MaterialPtr.LoadSynchronous())
			{
				MeshComponent->SetMaterial(SlotIndex, Material);
			}
			else
			{
				UE_LOG(LogSurvivorMonster, Warning, TEXT("[%s] Material '%s' is not in this project."), *MonsterId.ToString(), *MaterialPtr.ToString());
			}
		}
	}
	else
	{
		UE_LOG(LogSurvivorMonster, Warning, TEXT("[%s] Monster mesh '%s' is not in this project."),
			*MonsterId.ToString(), *Definition.Mesh.ToString());
	}

	IdleAnim = Definition.IdleAnim.IsNull() ? nullptr : Definition.IdleAnim.LoadSynchronous();
	WalkAnim = Definition.WalkAnim.IsNull() ? nullptr : Definition.WalkAnim.LoadSynchronous();
	RunAnim = Definition.RunAnim.IsNull() ? nullptr : Definition.RunAnim.LoadSynchronous();
	DeathAnim = Definition.DeathAnim.IsNull() ? nullptr : Definition.DeathAnim.LoadSynchronous();

	MaxHealth = FMath::Max(Definition.MaxHealth * FMath::Max(Scale.Health, 0.01f), 1.f);
	Health = MaxHealth;
	// 배율을 곱한 경험치는 확률 반올림: 소수 부분만큼의 확률로 1 을 더한다 (예: 1 x 0.8 → 80% 확률로 1, 아니면 0 = 보석 없음).
	// 평균이 배율과 정확히 맞는다 (경험치 1 짜리 몬스터에도 0.8 / 1.2 배율이 먹힌다)
	ExpReward = 0;
	if (Definition.ExpReward > 0)
	{
		const float ScaledExp = Definition.ExpReward * FMath::Max(Scale.Exp, 0.f);
		const int32 WholeExp = FMath::FloorToInt(ScaledExp);
		ExpReward = WholeExp + (FMath::FRand() < ScaledExp - WholeExp ? 1 : 0);
	}

	// 공격 / 넉백 (피해는 난이도 배율 적용)
	const float DamageScale = FMath::Max(Scale.Damage, 0.f);
	ContactDamage = Definition.ContactDamage * DamageScale;
	ContactInterval = FMath::Max(Definition.ContactInterval, 0.05f);
	ContactKnockback = Definition.ContactKnockback;
	KnockbackPower = Definition.KnockbackPower;
	KnockbackResistance = Definition.KnockbackResistance;
	RangedAttack = Definition.RangedAttack;
	RangedAttack.Damage *= DamageScale;
	if (RangedAttack.bEnabled)
	{
		RangedProjectileEffect = RangedAttack.ProjectileEffect.IsNull() ? nullptr : RangedAttack.ProjectileEffect.LoadSynchronous();
		RangedHitEffect = RangedAttack.HitEffect.IsNull() ? nullptr : RangedAttack.HitEffect.LoadSynchronous();
		RangedHitSound = RangedAttack.HitSound.IsNull() ? nullptr : RangedAttack.HitSound.LoadSynchronous();
		RangedFireSound = RangedAttack.FireSound.IsNull() ? nullptr : RangedAttack.FireSound.LoadSynchronous();
		// 스폰 직후 바로 쏘지 않게
		NextRangedAttackTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.5f, RangedAttack.Cooldown);
	}

	AreaAttack = Definition.AreaAttack;
	AreaAttack.Damage *= DamageScale;
	if (AreaAttack.bEnabled)
	{
		AreaIndicatorMaterial = AreaAttack.IndicatorMaterial.IsNull() ? nullptr : AreaAttack.IndicatorMaterial.LoadSynchronous();
		AreaImpactEffect = AreaAttack.ImpactEffect.IsNull() ? nullptr : AreaAttack.ImpactEffect.LoadSynchronous();
		AreaImpactSound = AreaAttack.ImpactSound.IsNull() ? nullptr : AreaAttack.ImpactSound.LoadSynchronous();
		AreaWarningSound = AreaAttack.WarningSound.IsNull() ? nullptr : AreaAttack.WarningSound.LoadSynchronous();
		if (!AreaIndicatorMaterial)
		{
			UE_LOG(LogSurvivorMonster, Warning, TEXT("[%s] Area attack indicator material '%s' is not in this project."), *MonsterId.ToString(), *AreaAttack.IndicatorMaterial.ToString());
		}
		// 나오자마자 쓰지 않게
		NextAreaAttackTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(2.f, FMath::Max(AreaAttack.Cooldown, 2.f));
	}

	ApplyEquipment(Definition);

	// 메시를 키우면 보폭도 커지므로 기준 속도에 스케일을 곱한다 (플레이어와 같은 방식)
	WalkReferenceSpeed = Definition.WalkAnimSpeed * Definition.MeshScale;
	RunReferenceSpeed = Definition.RunAnimSpeed * Definition.MeshScale;

	ApplyAnimations();
}

void ASurvivorMonster::ApplyEquipment(const FSurvivorMonsterDefinition& Definition)
{
	UStaticMesh* LoadedEquip = Definition.EquipMesh.IsNull() ? nullptr : Definition.EquipMesh.LoadSynchronous();
	if (!LoadedEquip)
	{
		if (!Definition.EquipMesh.IsNull())
		{
			UE_LOG(LogSurvivorMonster, Warning, TEXT("[%s] Equip mesh '%s' is not in this project."), *MonsterId.ToString(), *Definition.EquipMesh.ToString());
		}
		return;
	}

	if (!EquipComponent)
	{
		EquipComponent = NewObject<UStaticMeshComponent>(this, TEXT("Equip"));
		EquipComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		EquipComponent->SetGenerateOverlapEvents(false);
		EquipComponent->SetCastShadow(true);
		EquipComponent->bReceivesDecals = false;
		EquipComponent->SetupAttachment(GetMesh(), Definition.EquipSocket);
		EquipComponent->RegisterComponent();
	}
	EquipComponent->SetStaticMesh(LoadedEquip);
	EquipComponent->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Definition.EquipSocket);
	EquipComponent->SetRelativeRotation(Definition.EquipRotation);
	// 소켓 뼈에 배율이 있으면(KayKit 뿌리 x100) 장비가 그만큼 커지므로 나눈다
	EquipComponent->SetRelativeScale3D(FVector(FMath::Max(Definition.EquipScale, 0.01f)) / SurvivorFxUtil::GetSocketBoneScale(GetMesh(), Definition.EquipSocket));
	if (!Definition.EquipSocket.IsNone() && !GetMesh()->DoesSocketExist(Definition.EquipSocket))
	{
		UE_LOG(LogSurvivorMonster, Warning, TEXT("[%s] Equip socket '%s' does not exist on the mesh."), *MonsterId.ToString(), *Definition.EquipSocket.ToString());
	}
}

void ASurvivorMonster::ApplyAnimations()
{
	if (USurvivorAnimInstance* AnimInstance = Cast<USurvivorAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		AnimInstance->SetLocomotionAnims(IdleAnim, WalkAnim, RunAnim, WalkReferenceSpeed, RunReferenceSpeed);
	}
}

void ASurvivorMonster::SetBoss(bool bInBoss)
{
	bIsBoss = bInBoss;
	if (bIsBoss)
	{
		DespawnDistanceSquared = 0.f; // 멀어져도 쫓아온다
		ShowBossFootprint();
	}
	else
	{
		HideBossFootprint();
	}
}

void ASurvivorMonster::ShowBossFootprint()
{
	const USurvivorMonsterSettings* Settings = USurvivorMonsterSettings::Get();
	if (!Settings->bShowBossFootprint || FootprintDecal || bDead)
	{
		return;
	}
	UMaterialInterface* Material = Settings->BossFootprintMaterial.IsNull() ? nullptr : Settings->BossFootprintMaterial.LoadSynchronous();
	if (!Material)
	{
		UE_LOG(LogSurvivorMonster, Warning, TEXT("[%s] Boss footprint material '%s' is not in this project."), *MonsterId.ToString(), *Settings->BossFootprintMaterial.ToString());
		return;
	}

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Radius = FMath::Max(Capsule->GetScaledCapsuleRadius() * Settings->BossFootprintRadiusScale, 10.f);
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();

	// 캡슐 발밑에서 아래로 투영 (Pitch -90: 데칼 X 축이 아래). 투영 깊이는 발밑 위아래로 (경사/턱도 덮게)
	FootprintDecal = NewObject<UDecalComponent>(this, TEXT("BossFootprint"));
	FootprintDecal->SetupAttachment(Capsule);
	FootprintDecal->SetRelativeLocation(FVector(0.f, 0.f, -HalfHeight));
	FootprintDecal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	FootprintDecal->DecalSize = FVector(FMath::Max(HalfHeight, 150.f), Radius, Radius);
	FootprintDecal->SortOrder = -1; // 장판 예고가 위에 그려지게
	FootprintDecal->SetFadeScreenSize(0.f); // 멀리서도 보이게
	FootprintDecal->RegisterComponent();

	// M_Indicator 파라미터 (ASurvivorAreaWarning 과 같다): 원 전체, 채움, 테두리, 색
	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Material, this);
	Instance->SetScalarParameterValue(TEXT("Angle"), 360.f);
	Instance->SetScalarParameterValue(TEXT("Progress"), FMath::Clamp(Settings->BossFootprintFill, 0.f, 1.f));
	Instance->SetScalarParameterValue(TEXT("OutlineOpacity"), 1.f);
	Instance->SetVectorParameterValue(TEXT("Color"), Settings->BossFootprintColor);
	FootprintDecal->SetDecalMaterial(Instance);
}

void ASurvivorMonster::HideBossFootprint()
{
	if (FootprintDecal)
	{
		FootprintDecal->DestroyComponent();
		FootprintDecal = nullptr;
	}
}

void ASurvivorMonster::SetChaseTarget(AActor* NewTarget)
{
	ChaseTarget = NewTarget;
}

void ASurvivorMonster::SetDespawnDistance(float Distance)
{
	DespawnDistanceSquared = (Distance > 0.f && !bIsBoss) ? FMath::Square(Distance) : 0.f;
}

AActor* ASurvivorMonster::ResolveChaseTarget()
{
	AActor* CurrentTarget = ChaseTarget.Get();
	if (!CurrentTarget)
	{
		CurrentTarget = UGameplayStatics::GetPlayerPawn(this, 0);
		ChaseTarget = CurrentTarget;
	}
	return CurrentTarget;
}

float ASurvivorMonster::ApplyWeaponDamage(float Damage, AActor* DamageCauser)
{
	if (bDead || Damage <= 0.f)
	{
		return 0.f;
	}

	const float Applied = FMath::Min(Damage, Health);
	Health -= Applied;
	if (Health <= 0.f)
	{
		Health = 0.f;
		Die(DamageCauser);
	}
	return Applied;
}

float ASurvivorMonster::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	AActor* Killer = DamageCauser;
	if (EventInstigator && EventInstigator->GetPawn())
	{
		Killer = EventInstigator->GetPawn();
	}
	return ApplyWeaponDamage(DamageAmount, Killer);
}

void ASurvivorMonster::Die(AActor* Killer)
{
	bDead = true;
	bClimbing = false;
	bKnockedBack = false;

	// 더는 막지도 맞지도 않는다. 공중(넉백/벽 오르기 중)에서 죽어도 그 자리에서 죽는 애니를 재생하고 사라진다
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SurvivorKnockback::Stop(this);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	Movement->DisableMovement();
	HideBossFootprint();

	// 플레이어가 잡았으면 (무기 컴포넌트가 피해를 줄 때 캐릭터를 넘긴다) 그 자리에 경험치 보석 + 확률로 자석/음식.
	// 경험치는 플레이어가 보석을 주워야 들어간다 (USurvivorPickupSubsystem)
	if (Killer)
	{
		if (USurvivorPickupSubsystem* Pickups = GetWorld() ? GetWorld()->GetSubsystem<USurvivorPickupSubsystem>() : nullptr)
		{
			Pickups->DropMonsterLoot(GetActorLocation(), ExpReward);
		}
	}

	float LingerTime = 0.05f;
	if (DeathAnim)
	{
		USkeletalMeshComponent* MeshComponent = GetMesh();
		MeshComponent->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
		MeshComponent->PlayAnimation(DeathAnim, false);
		LingerTime = FMath::Min(DeathAnim->GetPlayLength() + CorpseLingerTime, bIsBoss ? BossMaxDeathTime : MaxDeathTime);
	}
	SetLifeSpan(FMath::Max(LingerTime, 0.05f));
}

void ASurvivorMonster::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bDead)
	{
		return;
	}

	// 장판 감속이 끝났으면 원래 속도로
	if (SlowEndTime > 0.f && GetWorld()->GetTimeSeconds() >= SlowEndTime)
	{
		SlowEndTime = 0.f;
		SlowMultiplier = 1.f;
		UpdateMoveSpeed();
	}

	AActor* CurrentTarget = ResolveChaseTarget();
	if (!CurrentTarget)
	{
		return;
	}

	const FVector ToTarget = CurrentTarget->GetActorLocation() - GetActorLocation();
	const float DistanceSquared2D = ToTarget.SizeSquared2D();

	// 너무 멀어지면 제거 (스포너가 플레이어 근처에 다시 채운다)
	if (DespawnDistanceSquared > 0.f && DistanceSquared2D > DespawnDistanceSquared)
	{
		Destroy();
		return;
	}

	// 넉백으로 밀리는 중이면 이동/공격 없이 밀리기만 한다 (경직)
	if (bKnockedBack)
	{
		if (GetWorld()->GetTimeSeconds() < KnockbackEndTime)
		{
			return;
		}
		bKnockedBack = false;
		SetAnimSpeedOverride(-1.f);
	}

	// 벽을 오르는 중이면 오르기만 한다
	if (bClimbing)
	{
		TickClimb();
		return;
	}

	// 공격은 대상이 살아 있을 때만 (죽은 플레이어 주변에서는 모여 있기만 한다)
	const USurvivorHealthComponent* CurrentTargetHealth = GetTargetHealth(CurrentTarget);
	const bool bTargetAlive = CurrentTargetHealth && !CurrentTargetHealth->IsDead();
	if (bTargetAlive)
	{
		TickContactDamage(CurrentTarget, ToTarget);
		TickAreaAttack(CurrentTarget, ToTarget);
		if (TickRangedAttack(CurrentTarget, ToTarget, DeltaSeconds))
		{
			return;
		}
	}

	const float ReachDistance = GetCapsuleComponent()->GetScaledCapsuleRadius() + CurrentTarget->GetSimpleCollisionRadius() + StopDistance;
	if (DistanceSquared2D > FMath::Square(ReachDistance))
	{
		// 벽 따라가기 → 낮은 천장(물체 밑 공간) 피하기 순서로 방향을 정한다
		const FVector MoveDirection = AvoidLowCeilings(ComputeMoveDirection(FVector(ToTarget.X, ToTarget.Y, 0.f).GetSafeNormal()), CurrentTarget);
		bool bClimbOverhang = false;
		if (ShouldStartClimb(bClimbOverhang))
		{
			StartClimb(bClimbOverhang);
			return;
		}
		if (MoveDirection.IsNearlyZero())
		{
			// 사방이 낮은 공간이라 갈 곳이 없으면 제자리에서 대상 쪽을 본다 (오래 막히면 위 오르기로 넘어간다)
			FaceDirection(ToTarget, DeltaSeconds);
			return;
		}
		AddMovementInput(MoveDirection);
		return;
	}

	// 대상에 붙어 있으면 멈춘 채 대상 쪽을 바라본다
	FaceDirection(ToTarget, DeltaSeconds);
}

void ASurvivorMonster::FaceDirection(const FVector& Direction, float DeltaSeconds)
{
	if (Direction.IsNearlyZero())
	{
		return;
	}
	const FRotator DesiredRotation(0.f, Direction.Rotation().Yaw, 0.f);
	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), DesiredRotation, DeltaSeconds, TurnRate));
}

// ---------------------------------------------------------------------------------------------------------------------
// 공격
// ---------------------------------------------------------------------------------------------------------------------

USurvivorHealthComponent* ASurvivorMonster::GetTargetHealth(AActor* InTarget)
{
	if (TargetHealthOwner.Get() != InTarget)
	{
		TargetHealthOwner = InTarget;
		TargetHealth = InTarget ? InTarget->FindComponentByClass<USurvivorHealthComponent>() : nullptr;
	}
	return TargetHealth.Get();
}

void ASurvivorMonster::TickContactDamage(AActor* InTarget, const FVector& ToTarget)
{
	if (ContactDamage <= 0.f)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextContactDamageTime)
	{
		return;
	}

	// 두 캡슐이 (거의) 닿아 있는지: 수평은 반경 합 + ContactReach, 높이는 반높이 합
	float TargetRadius = 0.f;
	float TargetHalfHeight = 0.f;
	InTarget->GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Reach = Capsule->GetScaledCapsuleRadius() + TargetRadius + ContactReach;
	const float HeightReach = Capsule->GetScaledCapsuleHalfHeight() + TargetHalfHeight;
	if (ToTarget.SizeSquared2D() > FMath::Square(Reach) || FMath::Abs(ToTarget.Z) > HeightReach)
	{
		return;
	}

	if (USurvivorHealthComponent* TargetHealthComponent = GetTargetHealth(InTarget))
	{
		const float Applied = TargetHealthComponent->ApplyDamage(ContactDamage, this);
		NextContactDamageTime = Now + ContactInterval;

		// 맞았으면 (회피하지 않았고 쓰러지지 않았으면) 몬스터 반대쪽으로 밀어낸다
		ASurvivorCharacter* TargetCharacter = Cast<ASurvivorCharacter>(InTarget);
		if (TargetCharacter && Applied > 0.f && !TargetHealthComponent->IsDead() && ContactKnockback > 0.f)
		{
			TargetCharacter->ApplyKnockback(ToTarget, SurvivorKnockback::ApplyPower(ContactKnockback, KnockbackPower));
		}
	}
}

void ASurvivorMonster::ApplyKnockback(const FVector& Direction, float Distance)
{
	if (bDead)
	{
		return;
	}

	const float Duration = USurvivorMonsterSettings::Get()->KnockbackDuration;
	const float FinalDistance = SurvivorKnockback::ApplyResistance(Distance, KnockbackResistance);
	// 몬스터는 밀리는 동안 이동을 덮어쓴다 (Override = 경직)
	if (!SurvivorKnockback::Apply(this, Direction, FinalDistance, Duration, false))
	{
		return; // 저항이 높거나 거리가 너무 짧음
	}

	// 벽을 오르던 중이면 벽에서 떨어진다
	if (bClimbing)
	{
		FinishClimb(false);
	}

	bKnockedBack = true;
	KnockbackEndTime = GetWorld()->GetTimeSeconds() + Duration;
	// 밀리는 동안은 걷기/달리기 대신 대기 자세 (발이 미끄러지지 않고 경직처럼 보이게)
	SetAnimSpeedOverride(0.f);
}

bool ASurvivorMonster::TickRangedAttack(AActor* InTarget, const FVector& ToTarget, float DeltaSeconds)
{
	if (!RangedAttack.bEnabled)
	{
		return false;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const float DistanceSquared = ToTarget.SizeSquared2D();
	if (DistanceSquared > FMath::Square(RangedAttack.Range))
	{
		bHasSight = false;
		return false; // 멀면 다가간다
	}

	// 시야는 가끔만 확인 (장애물 너머면 계속 다가간다)
	if (Now >= NextSightCheckTime)
	{
		NextSightCheckTime = Now + SightCheckInterval;
		bHasSight = HasLineOfSight(InTarget);
	}
	if (!bHasSight)
	{
		return false;
	}

	// 쿨타임이 끝났으면 공격 동작 없이 바로 쏜다 (제자리에 서 있든 다가가는 중이든)
	if (Now >= NextRangedAttackTime)
	{
		NextRangedAttackTime = Now + RangedAttack.Cooldown;
		FireProjectile(InTarget);
	}

	// KeepDistance 안이면 더 다가가지 않고 제자리에서 대상을 바라본다
	if (DistanceSquared <= FMath::Square(RangedAttack.KeepDistance))
	{
		FaceDirection(ToTarget, DeltaSeconds);
		return true;
	}
	return false;
}

FVector ASurvivorMonster::GetBodyCenter() const
{
	if (BodyHalfHeight <= 0.f)
	{
		return GetActorLocation();
	}
	return GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - BodyHalfHeight);
}

float ASurvivorMonster::GetBodyHalfHeight() const
{
	return BodyHalfHeight > 0.f ? BodyHalfHeight : GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

bool ASurvivorMonster::HasLineOfSight(AActor* InTarget)
{
	// 눈 = 몸 높이의 80% 쯤 (몸 가운데 + 반높이의 60%. 캡슐이 몸보다 높은 보스도 몸 기준)
	const FVector Eye = GetBodyCenter() + FVector(0.f, 0.f, GetBodyHalfHeight() * 0.6f);
	const FVector TargetPoint = InTarget->GetActorLocation();

	// Visibility 채널로 막는 것(지형/건물/바위)만 시야를 가린다. 플레이어/몬스터 캡슐은 Visibility 를 무시한다
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SurvivorMonsterSight), false, this);
	Params.AddIgnoredActor(InTarget);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, TargetPoint, ECC_Visibility, Params);
}

void ASurvivorMonster::FireProjectile(AActor* InTarget)
{
	UWorld* World = GetWorld();
	if (!World || !InTarget)
	{
		return;
	}

	// 쏘는 위치: 소켓(손/입) → 없으면 몸 가운데 앞
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	FVector Muzzle = GetBodyCenter() + GetActorForwardVector() * Capsule->GetScaledCapsuleRadius()
		+ FVector(0.f, 0.f, GetBodyHalfHeight() * 0.3f);
	if (!RangedAttack.MuzzleSocket.IsNone() && GetMesh()->DoesSocketExist(RangedAttack.MuzzleSocket))
	{
		Muzzle = GetMesh()->GetSocketLocation(RangedAttack.MuzzleSocket);
	}

	FVector Direction = (InTarget->GetActorLocation() - Muzzle).GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		Direction = GetActorForwardVector();
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	FSurvivorMonsterProjectileParams Params;
	Params.Target = InTarget;
	Params.Damage = RangedAttack.Damage;
	Params.Knockback = SurvivorKnockback::ApplyPower(RangedAttack.Knockback, KnockbackPower);
	Params.Speed = RangedAttack.ProjectileSpeed;
	Params.MaxDistance = FMath::Max(RangedAttack.ProjectileMaxDistance, RangedAttack.Range);
	Params.Radius = RangedAttack.ProjectileRadius;
	Params.HomingRate = RangedAttack.HomingRate;
	Params.TrailEffect = RangedProjectileEffect;
	Params.HitEffect = RangedHitEffect;
	Params.HitSound = RangedHitSound;

	// 여러 발이면 대상 방향을 가운데로 부채꼴 (360 도면 고르게 한 바퀴)
	const int32 NumShots = FMath::Max(RangedAttack.ProjectileCount, 1);
	const float Spread = NumShots > 1 ? FMath::Clamp(RangedAttack.SpreadAngle, 0.f, 360.f) : 0.f;
	const bool bFullCircle = Spread >= 359.9f;
	const float Step = NumShots > 1 ? (bFullCircle ? 360.f / NumShots : Spread / (NumShots - 1)) : 0.f;
	const float FirstYaw = bFullCircle ? 0.f : -Spread * 0.5f;
	for (int32 Shot = 0; Shot < NumShots; ++Shot)
	{
		const FVector ShotDirection = Direction.RotateAngleAxis(FirstYaw + Step * Shot, FVector::UpVector);
		ASurvivorMonsterProjectile* Projectile = World->SpawnActor<ASurvivorMonsterProjectile>(ASurvivorMonsterProjectile::StaticClass(),
			Muzzle, ShotDirection.Rotation(), SpawnParams);
		if (Projectile)
		{
			Params.Direction = ShotDirection;
			Projectile->Launch(Params);
		}
	}

	if (RangedFireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, RangedFireSound, Muzzle);
	}
}

void ASurvivorMonster::TickAreaAttack(AActor* InTarget, const FVector& ToTarget)
{
	if (!AreaAttack.bEnabled)
	{
		return;
	}

	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	if (Now < NextAreaAttackTime || ToTarget.SizeSquared2D() > FMath::Square(AreaAttack.Range))
	{
		return;
	}
	NextAreaAttackTime = Now + AreaAttack.Cooldown;

	FSurvivorAreaWarningParams Params;
	Params.Target = InTarget;
	Params.DamageInstigator = this;
	Params.Damage = AreaAttack.Damage;
	Params.Radius = AreaAttack.Radius;
	Params.WarningTime = AreaAttack.WarningTime;
	Params.Knockback = SurvivorKnockback::ApplyPower(AreaAttack.Knockback, KnockbackPower);
	Params.IndicatorMaterial = AreaIndicatorMaterial;
	Params.IndicatorColor = AreaAttack.IndicatorColor;
	Params.ImpactEffect = AreaImpactEffect;
	Params.ImpactEffectScale = AreaAttack.ImpactEffectScale;
	Params.ImpactSound = AreaImpactSound;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 첫 원은 대상 발밑, 나머지는 대상 주변 무작위
	const FVector TargetLocation = InTarget->GetActorLocation();
	const int32 NumAreas = FMath::Max(AreaAttack.Count, 1);
	for (int32 AreaIndex = 0; AreaIndex < NumAreas; ++AreaIndex)
	{
		FVector AreaLocation = TargetLocation;
		if (AreaIndex > 0)
		{
			const float Angle = FMath::FRandRange(0.f, 2.f * PI);
			const float Distance = FMath::Sqrt(FMath::FRand()) * AreaAttack.Scatter;
			AreaLocation += FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.f);
		}

		if (ASurvivorAreaWarning* AreaWarning = World->SpawnActor<ASurvivorAreaWarning>(ASurvivorAreaWarning::StaticClass(), AreaLocation, FRotator::ZeroRotator, SpawnParams))
		{
			AreaWarning->Begin(AreaLocation, Params);
		}
	}

	if (AreaWarningSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, AreaWarningSound, GetActorLocation());
	}
}

void ASurvivorMonster::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
	FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

	// 내가 움직이다 장애물에 막힌 경우만. 다른 몬스터/플레이어에 막힌 건 무시 (몰려서 뭉치는 건 자연스러움)
	if (!bSelfMoved || Cast<APawn>(Other))
	{
		return;
	}

	// 바닥/천장(걸을 수 있는 경사 포함)은 벽이 아님
	const FVector WallNormal(HitNormal.X, HitNormal.Y, 0.f);
	if (FMath::Abs(HitNormal.Z) > 0.7f || WallNormal.IsNearlyZero())
	{
		return;
	}

	LastWallNormal = WallNormal.GetSafeNormal();
	LastWallHitTime = GetWorld()->GetTimeSeconds();
}

FVector ASurvivorMonster::ComputeMoveDirection(const FVector& DirectionToTarget)
{
	if (!bFollowWalls)
	{
		return DirectionToTarget;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	// 최근에 벽에 부딪히지 않았거나, 대상이 벽에서 멀어지는 쪽에 있으면 그냥 대상 쪽으로
	if (Now - LastWallHitTime > WallFollowTime || (DirectionToTarget | LastWallNormal) > 0.1f)
	{
		WallFollowSide = 0;
		return DirectionToTarget;
	}

	// 벽의 접선 방향 (벽을 바라봤을 때 오른쪽/왼쪽)
	const FVector Tangent = FVector::CrossProduct(FVector::UpVector, LastWallNormal).GetSafeNormal2D();

	if (WallFollowSide == 0)
	{
		// 실제로 막혀서 느려졌을 때만 우회 시작 (턱을 넘거나 비스듬히 미끄러지는 중이면 그대로 둔다)
		if (GetVelocity().Size2D() > GetCharacterMovement()->MaxWalkSpeed * BlockedSpeedRatio)
		{
			return DirectionToTarget;
		}

		// 대상 쪽에 더 가까운 접선 방향으로. 거의 정면이면 무작위. 오르기를 포기한 직후면 반대쪽으로
		const float Side = Tangent | DirectionToTarget;
		WallFollowSide = FMath::Abs(Side) > 0.05f ? (Side > 0.f ? 1 : -1) : (FMath::RandBool() ? 1 : -1);
		if (ForcedNextFollowSide != 0)
		{
			WallFollowSide = ForcedNextFollowSide;
			ForcedNextFollowSide = 0;
		}
		WallFollowStartTime = Now;
		BlockedStartTime = Now;
	}
	else if (Now - WallFollowStartTime > WallFollowFlipTime)
	{
		// 한쪽으로 오래 돌아도 못 빠져나가면 (막다른 곳) 반대쪽으로
		WallFollowSide = -WallFollowSide;
		WallFollowStartTime = Now;
	}

	// 벽을 따라가되 살짝 벽 쪽으로 붙는다 → 모서리를 지나면 벽에 더 이상 안 닿아서 다시 대상 쪽으로 꺾인다
	return (Tangent * static_cast<float>(WallFollowSide) - LastWallNormal * 0.3f).GetSafeNormal2D();
}

// ---------------------------------------------------------------------------------------------------------------------
// 벽 오르기: 오래 막혀 있으면 비행 모드로 바꿔 벽에 붙은 채 위로 올라가고,
// 앞(벽 쪽)이 비면 꼭대기를 넘은 것으로 보고 앞으로 밀면서 떨어뜨린다 (지붕/바위 위나 반대편 땅에 내려섬).
// ---------------------------------------------------------------------------------------------------------------------

bool ASurvivorMonster::ShouldStartClimb(bool& bOutOverhang) const
{
	bOutOverhang = false;
	if (!bCanClimbWalls)
	{
		return false;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextClimbAllowedTime || !GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}

	// 벽에 막혀 오래 돌아가는 중
	if (WallFollowSide != 0 && Now - BlockedStartTime >= ClimbAfterBlockedTime)
	{
		return true;
	}

	// 낮은 공간 앞에서 오래 못 지나가는 중 → 그 물체 가장자리를 타고 올라 위로 넘어간다
	if (bCeilingBlocked && Now - CeilingBlockStartTime >= ClimbAfterBlockedTime)
	{
		bOutOverhang = true;
		return true;
	}
	return false;
}

void ASurvivorMonster::StartClimb(bool bOverhang)
{
	bClimbing = true;
	bClimbingOverhang = bOverhang;
	// 낮은 공간 앞이면 막힌 방향을 벽처럼 본다 (그쪽을 바라보고 오른다)
	ClimbWallNormal = bOverhang ? -CeilingBlockedDirection : LastWallNormal;
	ClimbStartZ = GetActorLocation().Z;
	ClimbStartTime = GetWorld()->GetTimeSeconds();

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->SetMovementMode(MOVE_Flying);
	Movement->Velocity = FVector::ZeroVector;

	// 벽을 바라보게 하고, 오르는 동안 걷기 애니메이션을 오르는 속도로 재생
	SetActorRotation(FRotator(0.f, (-ClimbWallNormal).Rotation().Yaw, 0.f));
	SetAnimSpeedOverride(ClimbSpeed);
}

void ASurvivorMonster::TickClimb()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement->MovementMode != MOVE_Flying)
	{
		// 다른 이유로 이동 모드가 바뀌었으면 (착지 등) 오르기 종료
		FinishClimb(false);
		return;
	}

	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Location = GetActorLocation();

	// 꼭대기 확인: 벽 쪽으로 캡슐을 조금 밀어 본다. 아무것도 안 걸리면 벽 위로 올라온 것
	// (밑에 공간이 있는 물체를 오를 때는 처음엔 앞이 비어 있으므로, 막혔던 거리만큼 멀리 본다)
	const float WallProbeDistance = bClimbingOverhang ? GetCeilingProbeDistance() : Capsule->GetScaledCapsuleRadius() + 30.f;
	const FVector ProbeEnd = Location - ClimbWallNormal * WallProbeDistance;
	FCollisionQueryParams ProbeParams(SCENE_QUERY_STAT(SurvivorMonsterClimb), false, this);
	FHitResult ProbeHit;
	const bool bWallAhead = GetWorld()->SweepSingleByProfile(ProbeHit, Location, ProbeEnd, FQuat::Identity,
		Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), ProbeParams);
	if (!bWallAhead)
	{
		// 앞이 비었어도 그 위가 아직 낮은 공간(물체 밑)이면 꼭대기가 아니다 → 앞으로 밀지 않고 위로만 오른다
		const bool bLowCeilingAhead = USurvivorMonsterSettings::Get()->bAvoidLowCeilings
			&& IsLowCeilingAt(Location - ClimbWallNormal * WallProbeDistance);
		if (!bLowCeilingAhead)
		{
			FinishClimb(true);
			return;
		}
	}

	// 너무 높이 올랐거나 (위가 막혀서) 오래 걸리면 포기
	const float ClimbedHeight = Location.Z - ClimbStartZ;
	const float ClimbElapsed = GetWorld()->GetTimeSeconds() - ClimbStartTime;
	if (ClimbedHeight >= MaxClimbHeight || ClimbElapsed > MaxClimbHeight / FMath::Max(ClimbSpeed, 1.f) + 2.f)
	{
		FinishClimb(false);
		return;
	}

	// 위로 오르면서 벽 쪽으로 살짝 붙는다 (벽이 비스듬해도 떨어지지 않게). 비행 모드라 중력은 없다
	// 앞에 벽이 없으면 (물체 밑 공간 앞) 위로만 → 밑으로 파고들지 않는다
	Movement->Velocity = FVector::UpVector * ClimbSpeed - (bWallAhead ? ClimbWallNormal * 50.f : FVector::ZeroVector);
}

void ASurvivorMonster::FinishClimb(bool bReachedTop)
{
	const int32 PreviousFollowSide = WallFollowSide;
	const bool bWasOverhang = bClimbingOverhang;
	bClimbing = false;
	bClimbingOverhang = false;
	WallFollowSide = 0;
	bCeilingBlocked = false; // 막힌 시간은 새로 센다
	NextClimbAllowedTime = GetWorld()->GetTimeSeconds() + ClimbCooldown;
	SetAnimSpeedOverride(-1.f);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement->MovementMode == MOVE_Flying)
	{
		Movement->SetMovementMode(MOVE_Falling);
	}

	if (bReachedTop)
	{
		// 벽 위로 넘어가게 앞으로 밀고 살짝 띄운다
		Movement->Velocity = -ClimbWallNormal * Movement->MaxWalkSpeed + FVector::UpVector * ClimbSpeed * 0.5f;
	}
	else
	{
		// 포기: 벽에서 떨어져 내려오고, 다음에는 반대쪽으로 돌아간다
		Movement->Velocity = ClimbWallNormal * 150.f;
		if (bWasOverhang)
		{
			CeilingDetourSide = CeilingDetourSide != 0 ? -CeilingDetourSide : (FMath::RandBool() ? 1 : -1);
			CeilingDetourStartTime = GetWorld()->GetTimeSeconds();
		}
		else
		{
			ForcedNextFollowSide = PreviousFollowSide != 0 ? -PreviousFollowSide : (FMath::RandBool() ? 1 : -1);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// 낮은 천장 회피: 바닥과 사이에 공간이 있는 물체(떠 있는 바위, 평상, 구조물 등) 밑으로 들어가지 않는다.
// 이동 방향 앞 지점에서 위로 선을 쏴서 물체 밑면이 LowCeilingHeight 안에 있으면 막힌 것으로 보고
// 45 / 90 / 135 도로 꺾은 방향 중 비어 있는 쪽으로 돌아간다. 오래 막히면 ShouldStartClimb 에서 그 물체를 타고 넘는다.
// 수백 마리가 매 프레임 검사하지 않도록 LowCeilingCheckInterval 동안 결과를 재사용한다.
// ---------------------------------------------------------------------------------------------------------------------

FVector ASurvivorMonster::AvoidLowCeilings(const FVector& DesiredDirection, const AActor* InTarget)
{
	const USurvivorMonsterSettings* MonsterSettings = USurvivorMonsterSettings::Get();
	if (!MonsterSettings->bAvoidLowCeilings || DesiredDirection.IsNearlyZero())
	{
		bCeilingBlocked = false;
		return DesiredDirection;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	// 한동안 검사하지 않았으면 (제자리 공격, 넉백, 오르기 등) 막힌 시간을 새로 센다
	if (Now - LastCeilingQueryTime > 0.5f)
	{
		bCeilingBlocked = false;
		NextCeilingCheckTime = 0.f;
	}
	LastCeilingQueryTime = Now;

	// 검사 간격 안이고 방향이 크게 바뀌지 않았으면 지난 결과를 그대로 쓴다
	if (Now < NextCeilingCheckTime && (DesiredDirection | CeilingCheckDirection) > 0.9f)
	{
		return bCeilingBlocked ? CeilingDetourDirection : DesiredDirection;
	}
	// 몬스터마다 검사 시점이 겹치지 않도록 간격을 조금씩 흩뜨린다
	NextCeilingCheckTime = Now + MonsterSettings->LowCeilingCheckInterval * FMath::FRandRange(0.8f, 1.2f);
	CeilingCheckDirection = DesiredDirection;

	const FVector CurrentLocation = GetActorLocation();
	const float ProbeDistance = GetCeilingProbeDistance();
	bool bPathClear = !IsLowCeilingAt(CurrentLocation + DesiredDirection * ProbeDistance);

	// 이미 밑에 들어와 있으면 (넉백 등으로 밀려 들어감) 막지 않는다 → 대상 쪽으로 걸어 나간다
	if (!bPathClear && IsLowCeilingAt(CurrentLocation))
	{
		bPathClear = true;
	}

	// 대상이 낮은 공간 아래에 있으면 따라 들어간다
	if (!bPathClear && InTarget && MonsterSettings->bFollowTargetUnderLowCeilings)
	{
		const FVector TargetLocation = InTarget->GetActorLocation();
		bPathClear = HasLowCeilingAt(TargetLocation, TargetLocation.Z - InTarget->GetSimpleCollisionHalfHeight());
	}

	if (bPathClear)
	{
		bCeilingBlocked = false;
		CeilingDetourSide = 0;
		return DesiredDirection;
	}

	if (!bCeilingBlocked)
	{
		bCeilingBlocked = true;
		CeilingBlockStartTime = Now;
	}
	CeilingBlockedDirection = DesiredDirection;
	CeilingDetourDirection = FindCeilingDetour(DesiredDirection, ProbeDistance);
	return CeilingDetourDirection;
}

FVector ASurvivorMonster::FindCeilingDetour(const FVector& BlockedDirection, float ProbeDistance)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (CeilingDetourSide == 0)
	{
		CeilingDetourSide = FMath::RandBool() ? 1 : -1;
		CeilingDetourStartTime = Now;
	}
	else if (Now - CeilingDetourStartTime > WallFollowFlipTime)
	{
		// 한쪽으로 오래 돌아도 못 빠져나가면 반대쪽으로
		CeilingDetourSide = -CeilingDetourSide;
		CeilingDetourStartTime = Now;
	}

	// 덜 꺾인 방향부터, 같은 각도면 정해 둔 쪽 먼저 (가장자리를 따라 한쪽으로 꾸준히 돌게)
	const FVector CurrentLocation = GetActorLocation();
	const float DetourAngles[] = { 45.f, 90.f, 135.f };
	for (const float DetourAngle : DetourAngles)
	{
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const float SideSign = static_cast<float>(Pass == 0 ? CeilingDetourSide : -CeilingDetourSide);
			const FVector Candidate = BlockedDirection.RotateAngleAxis(DetourAngle * SideSign, FVector::UpVector);
			if (!IsLowCeilingAt(CurrentLocation + Candidate * ProbeDistance))
			{
				return Candidate;
			}
		}
	}

	// 사방이 낮은 공간이면 제자리에서 기다린다 (오래 막히면 오르기)
	return FVector::ZeroVector;
}

float ASurvivorMonster::GetCeilingProbeDistance() const
{
	const USurvivorMonsterSettings* MonsterSettings = USurvivorMonsterSettings::Get();
	// 검사 간격(최대 1.2배로 흩뜨림) 동안 움직이는 거리까지 내다봐야 다음 검사 전에 밑으로 들어가지 않는다
	return GetCapsuleComponent()->GetScaledCapsuleRadius() + MonsterSettings->LowCeilingLookAhead
		+ GetCharacterMovement()->MaxWalkSpeed * MonsterSettings->LowCeilingCheckInterval * 1.2f;
}

bool ASurvivorMonster::IsLowCeilingAt(const FVector& Point) const
{
	return HasLowCeilingAt(Point, GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

bool ASurvivorMonster::HasLowCeilingAt(const FVector& Point, float FeetZ) const
{
	const float CeilingHeight = USurvivorMonsterSettings::Get()->LowCeilingHeight;
	// 계단 높이 위부터 본다 (발밑의 턱이나 작은 돌은 천장이 아님)
	const float StartOffset = GetCharacterMovement()->MaxStepHeight;
	if (CeilingHeight <= StartOffset)
	{
		return false;
	}

	// 몬스터 캡슐과 같은 충돌 설정 (몬스터를 실제로 막는 것만). 단 폰(플레이어/다른 몬스터)은 무시 → 몰려 있어도 검사가 막히지 않는다
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const ECollisionChannel TraceChannel = Capsule->GetCollisionObjectType();
	FCollisionResponseParams Responses;
	Responses.CollisionResponse = Capsule->GetCollisionResponseToChannels();
	Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	Responses.CollisionResponse.SetResponse(TraceChannel, ECR_Ignore);

	const FCollisionQueryParams Params(SCENE_QUERY_STAT(SurvivorMonsterCeiling), false, this);
	const FVector Start(Point.X, Point.Y, FeetZ + StartOffset);
	const FVector End(Point.X, Point.Y, FeetZ + CeilingHeight);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, Params, Responses))
	{
		return false;
	}

	// 시작점이 이미 물체 속이면 (벽/바위 안) 천장이 아니라 벽 → 벽 따라가기/오르기가 처리한다
	if (Hit.bStartPenetrating || Hit.Distance < 1.f)
	{
		return false;
	}

	// 아래를 향한 면(물체 밑면)만. 지형(Landscape)은 밑에서 맞아도 천장이 아님 (경사 아래 지점)
	if (Hit.ImpactNormal.Z > -0.3f)
	{
		return false;
	}
	return !Cast<ALandscapeProxy>(Hit.GetActor());
}

void ASurvivorMonster::ApplySlow(float SpeedMultiplier, float Duration)
{
	UWorld* World = GetWorld();
	if (bDead || Duration <= 0.f || !World)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	const float Multiplier = FMath::Clamp(SpeedMultiplier, 0.05f, 1.f);
	SlowMultiplier = SlowEndTime > Now ? FMath::Min(SlowMultiplier, Multiplier) : Multiplier;
	SlowEndTime = FMath::Max(SlowEndTime, Now + Duration);
	UpdateMoveSpeed();
}

void ASurvivorMonster::UpdateMoveSpeed()
{
	GetCharacterMovement()->MaxWalkSpeed = BaseMoveSpeed * SlowMultiplier;
}

void ASurvivorMonster::SetAnimSpeedOverride(float InSpeed)
{
	if (USurvivorAnimInstance* AnimInstance = Cast<USurvivorAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		AnimInstance->SetSpeedOverride(InSpeed);
	}
}
