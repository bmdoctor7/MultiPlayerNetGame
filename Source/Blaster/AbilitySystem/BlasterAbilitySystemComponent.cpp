// Fill out your copyright notice in the Description page of Project Settings.

#include "Blaster/AbilitySystem/BlasterAbilitySystemComponent.h"

UBlasterAbilitySystemComponent::UBlasterAbilitySystemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBlasterAbilitySystemComponent::InitAbilityActorInfo(AActor* InOwnerActor, AActor* InAvatarActor)
{
	Super::InitAbilityActorInfo(InOwnerActor, InAvatarActor);

	OnAbilityActorInfoSet.Broadcast();
}
