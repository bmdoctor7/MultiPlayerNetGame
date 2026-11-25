// Fill out your copyright notice in the Description page of Project Settings.

#include "Blaster/AbilitySystem/Effects/GE_BlasterVitalInit.h"
#include "Blaster/AbilitySystem/BlasterAttributeSet.h"
#include "Blaster/AbilitySystem/BlasterGameplayTags.h"

UGE_BlasterVitalInit::UGE_BlasterVitalInit()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	auto AddInitModifier = [this](const FGameplayAttribute& Attribute, const FGameplayTag& DataTag)
	{
		FGameplayModifierInfo ModInfo;
		ModInfo.Attribute = Attribute;
		ModInfo.ModifierOp = EGameplayModOp::Override;

		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = DataTag;
		ModInfo.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);

		Modifiers.Add(ModInfo);
	};

	AddInitModifier(UBlasterAttributeSet::GetMaxHealthAttribute(), BlasterGameplayTags::Data_Init_MaxHealth);
	AddInitModifier(UBlasterAttributeSet::GetHealthAttribute(), BlasterGameplayTags::Data_Init_Health);
	AddInitModifier(UBlasterAttributeSet::GetMaxShieldAttribute(), BlasterGameplayTags::Data_Init_MaxShield);
	AddInitModifier(UBlasterAttributeSet::GetShieldAttribute(), BlasterGameplayTags::Data_Init_Shield);
}
