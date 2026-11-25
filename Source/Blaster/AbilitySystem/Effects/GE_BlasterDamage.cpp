// Fill out your copyright notice in the Description page of Project Settings.

#include "Blaster/AbilitySystem/Effects/GE_BlasterDamage.h"
#include "Blaster/AbilitySystem/BlasterAttributeSet.h"
#include "Blaster/AbilitySystem/BlasterGameplayTags.h"

UGE_BlasterDamage::UGE_BlasterDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayModifierInfo DamageMod;
	DamageMod.Attribute = UBlasterAttributeSet::GetIncomingDamageAttribute();
	DamageMod.ModifierOp = EGameplayModOp::Additive;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataTag = BlasterGameplayTags::Data_Damage;
	DamageMod.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);

	Modifiers.Add(DamageMod);
}
