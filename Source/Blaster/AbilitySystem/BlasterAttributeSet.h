// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BlasterAttributeSet.generated.h"

/**
 * ATTRIBUTE_ACCESSORS：把一个属性展开成 GetXxxAttribute / GetXxx / SetXxx / InitXxx 四个函数。
 * 引擎 5.6 的 AttributeSet.h 里已经不再定义这个宏（只剩注释里的示例），所以这里自己定义一份。
 * 名字与 Lyra / 官方教程保持一致，方便对照阅读。
 */
#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * GAS 骨架的属性集。当前阶段只有声明，没有任何游戏逻辑读取它 ——
 * ABlasterCharacter 上的 Health / Shield float 仍然是权威数据源。
 * 等迁移到下一步（伤害走 GameplayEffect）时，这里才接管血量。
 */
UCLASS()
class BLASTER_API UBlasterAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UBlasterAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	/** 生命值。默认值与 ABlasterCharacter::MaxHealth / Health 对齐（100） */
	UPROPERTY(BlueprintReadOnly, Category = "Vital Attributes", ReplicatedUsing = OnRep_Health)
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS(UBlasterAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Vital Attributes", ReplicatedUsing = OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS(UBlasterAttributeSet, MaxHealth)

	/** 护盾。默认值与 ABlasterCharacter::MaxShield / Shield 对齐（上限 100、初始 0） */
	UPROPERTY(BlueprintReadOnly, Category = "Vital Attributes", ReplicatedUsing = OnRep_Shield)
	FGameplayAttributeData Shield;
	ATTRIBUTE_ACCESSORS(UBlasterAttributeSet, Shield)

	UPROPERTY(BlueprintReadOnly, Category = "Vital Attributes", ReplicatedUsing = OnRep_MaxShield)
	FGameplayAttributeData MaxShield;
	ATTRIBUTE_ACCESSORS(UBlasterAttributeSet, MaxShield)

	/** 服务端统一伤害结算使用的 Meta Attribute（不复制，结算后立即清零） */
	UPROPERTY(BlueprintReadOnly, Category = "Meta Attributes")
	FGameplayAttributeData IncomingDamage;
	ATTRIBUTE_ACCESSORS(UBlasterAttributeSet, IncomingDamage)

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldHealth);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth);

	UFUNCTION()
	void OnRep_Shield(const FGameplayAttributeData& OldShield);

	UFUNCTION()
	void OnRep_MaxShield(const FGameplayAttributeData& OldMaxShield);
};
