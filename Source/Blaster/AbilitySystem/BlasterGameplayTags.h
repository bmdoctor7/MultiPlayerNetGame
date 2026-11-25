// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace BlasterGameplayTags
{
	// SetByCaller & Initialization Tags
	BLASTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
	BLASTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Init_MaxHealth);
	BLASTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Init_Health);
	BLASTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Init_MaxShield);
	BLASTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Init_Shield);

	// Damage Context Tags
	BLASTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Hit_HeadShot);

	// State Tags
	BLASTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);

	// GameplayCue Tags
	BLASTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Hit);
}
