// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorPickup.h"

#include "Components/MaterialBillboardComponent.h"

ASurvivorPickup::ASurvivorPickup()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);

	Billboard = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("Billboard"));
	Billboard->SetMobility(EComponentMobility::Movable);
	Billboard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Billboard->SetGenerateOverlapEvents(false);
	Billboard->SetCanEverAffectNavigation(false);
	Billboard->CastShadow = false;
	Billboard->bReceivesDecals = false;
	RootComponent = Billboard;
}
