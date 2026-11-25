// Fill out your copyright notice in the Description page of Project Settings.

#include "Blaster/AbilitySystem/BlasterGameplayTags.h"

namespace BlasterGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "SetByCaller incoming damage magnitude.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Init_MaxHealth, "Data.Init.MaxHealth", "SetByCaller initial MaxHealth.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Init_Health, "Data.Init.Health", "SetByCaller initial Health.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Init_MaxShield, "Data.Init.MaxShield", "SetByCaller initial MaxShield.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Init_Shield, "Data.Init.Shield", "SetByCaller initial Shield.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Hit_HeadShot, "Damage.Hit.HeadShot", "Damage hit is a headshot.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "Target character is eliminated.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Hit, "GameplayCue.Hit", "Hit feedback gameplay cue.");
}
