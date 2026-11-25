// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/AssetManager.h"
#include "BlasterAssetManager.generated.h"

/**
 * Custom AssetManager ensuring GAS global data is initialized at startup.
 */
UCLASS()
class BLASTER_API UBlasterAssetManager : public UAssetManager
{
	GENERATED_BODY()

public:
	static UBlasterAssetManager& Get();

protected:
	virtual void StartInitialLoading() override;
};
