// Fill out your copyright notice in the Description page of Project Settings.

#include "Blaster/AbilitySystem/BlasterAbilitySystemComponent.h"
#include "Blaster/Blaster.h"

UBlasterAbilitySystemComponent::UBlasterAbilitySystemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBlasterAbilitySystemComponent::InitAbilityActorInfo(AActor* InOwnerActor, AActor* InAvatarActor)
{
	Super::InitAbilityActorInfo(InOwnerActor, InAvatarActor);

	const UWorld* World = GetWorld();
	const ENetMode NetMode = World ? World->GetNetMode() : NM_Standalone;
	UE_LOG(LogBlasterGAS, Log,
		TEXT("InitAbilityActorInfo: NetMode=%d Owner=%s Avatar=%s"),
		static_cast<int32>(NetMode),
		*GetNameSafe(InOwnerActor),
		*GetNameSafe(InAvatarActor));

	OnAbilityActorInfoSet.Broadcast(InOwnerActor, InAvatarActor);
}

void UBlasterAbilitySystemComponent::ClearAvatarActorInfoIfMatching(AActor* ExpectedAvatar)
{
	if (ExpectedAvatar == nullptr || GetAvatarActor() != ExpectedAvatar)
	{
		return;
	}

	UE_LOG(LogBlasterGAS, Log,
		TEXT("ClearAvatarActorInfoIfMatching: Owner=%s ClearingAvatar=%s"),
		*GetNameSafe(GetOwnerActor()),
		*GetNameSafe(ExpectedAvatar));

	if (GetOwnerRole() == ROLE_Authority)
	{
		CancelAllAbilities();
	}

	// 只清空 Avatar 引用，保留 PlayerState 上跨命周期的 ASC 与同局授予/冷却
	SetAvatarActor(nullptr);
}
