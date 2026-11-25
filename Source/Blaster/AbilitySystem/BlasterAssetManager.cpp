// Fill out your copyright notice in the Description page of Project Settings.

#include "Blaster/AbilitySystem/BlasterAssetManager.h"
#include "AbilitySystemGlobals.h"

UBlasterAssetManager& UBlasterAssetManager::Get()
{
	check(GEngine);
	UBlasterAssetManager* AssetManager = Cast<UBlasterAssetManager>(GEngine->AssetManager);
	return *AssetManager;
}

void UBlasterAssetManager::StartInitialLoading()
{
	Super::StartInitialLoading();

	UAbilitySystemGlobals::Get().InitGlobalData();
}
