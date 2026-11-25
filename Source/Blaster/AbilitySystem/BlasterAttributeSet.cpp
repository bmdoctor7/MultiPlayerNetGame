// Fill out your copyright notice in the Description page of Project Settings.

#include "Blaster/AbilitySystem/BlasterAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Blaster/Blaster.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "GameplayEffectExtension.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

UBlasterAttributeSet::UBlasterAttributeSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitShield(0.f);
	InitMaxShield(100.f);
	InitIncomingDamage(0.f);
}

void UBlasterAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// REPNOTIFY_Always：即使客户端的本地值已经等于新值，也要触发 OnRep，
	// 属性是在属性集内部被预测修改的，不能靠"值没变就跳过"来判断。
	DOREPLIFETIME_CONDITION_NOTIFY(UBlasterAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBlasterAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBlasterAttributeSet, Shield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBlasterAttributeSet, MaxShield, COND_None, REPNOTIFY_Always);
}

void UBlasterAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetShieldAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxShield());
	}
	else if (Attribute == GetMaxHealthAttribute() || Attribute == GetMaxShieldAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
}

void UBlasterAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetShieldAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxShield());
	}
	else if (Attribute == GetMaxHealthAttribute() || Attribute == GetMaxShieldAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
}

void UBlasterAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	// 处理 MaxHealth / MaxShield 变化，如果最大血量或最大护盾被降低（例如脱下加血装备），且当前的 Health 或 Shield 超过了新的上限，就会立刻把当前值拉回到新上限
	if (Data.EvaluatedData.Attribute == GetMaxHealthAttribute())
	{
		const float ClampedMaxHealth = FMath::Max(GetMaxHealth(), 0.f);
		SetMaxHealth(ClampedMaxHealth);
		if (GetHealth() > ClampedMaxHealth)
		{
			SetHealth(ClampedMaxHealth);
		}
	}
	else if (Data.EvaluatedData.Attribute == GetMaxShieldAttribute())
	{
		const float ClampedMaxShield = FMath::Max(GetMaxShield(), 0.f);
		SetMaxShield(ClampedMaxShield);
		if (GetShield() > ClampedMaxShield)
		{
			SetShield(ClampedMaxShield);
		}
	}
	// 处理 Health / Shield 变化，确保不超过上限
	else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));
	}
	else if (Data.EvaluatedData.Attribute == GetShieldAttribute())
	{
		SetShield(FMath::Clamp(GetShield(), 0.f, GetMaxShield()));
	}
	// 处理 IncomingDamage 变化，结算伤害
	else if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const float LocalIncomingDamage = GetIncomingDamage();
		SetIncomingDamage(0.f);

		// 过滤掉 <= 0 或非有限数（NaN/Inf）的无效伤害
		if (LocalIncomingDamage <= 0.f || !FMath::IsFinite(LocalIncomingDamage))
		{
			return;
		}

		// 如果受击者不是该角色类型，或者角色已经处于淘汰状态，则打日志并直接 return，防止“鞭尸”或重复触发死亡
		AActor* TargetAvatar = Data.Target.AbilityActorInfo.IsValid() ? Data.Target.AbilityActorInfo->AvatarActor.Get() : nullptr;
		ABlasterCharacter* TargetCharacter = Cast<ABlasterCharacter>(TargetAvatar);
		if (TargetCharacter == nullptr)
		{
			UE_LOG(LogBlasterGAS, Warning, TEXT("PostGameplayEffectExecute: IncomingDamage ignored, TargetAvatar=%s is not ABlasterCharacter."), *GetNameSafe(TargetAvatar));
			return;
		}
		if (TargetCharacter->IsElimmed())
		{
			UE_LOG(LogBlasterGAS, Verbose, TEXT("PostGameplayEffectExecute: IncomingDamage=%.2f ignored for already eliminated Target=%s."), LocalIncomingDamage, *GetNameSafe(TargetCharacter));
			return;
		}

		// 护盾优先吸收算法
		const float OldShield = GetShield();
		const float OldHealth = GetHealth();
		const float ShieldAbsorbed = FMath::Min(OldShield, LocalIncomingDamage);
		const float NewShield = FMath::Clamp(OldShield - ShieldAbsorbed, 0.f, GetMaxShield());
		const float RemainingToHealth = LocalIncomingDamage - ShieldAbsorbed;
		const float NewHealth = FMath::Clamp(OldHealth - RemainingToHealth, 0.f, GetMaxHealth());
		const float ActualHealthDamage = OldHealth - NewHealth;
		SetShield(NewShield);
		SetHealth(NewHealth);

		// 多级兜底查找攻击者
		const FGameplayEffectContextHandle& ContextHandle = Data.EffectSpec.GetContext();
		AController* AttackerController = nullptr;
		if (AActor* InstigatorActor = ContextHandle.GetInstigator())
		{
			if (APawn* InstigatorPawn = Cast<APawn>(InstigatorActor))
			{
				AttackerController = InstigatorPawn->GetController();
			}
			else
			{
				AttackerController = Cast<AController>(InstigatorActor);
			}
		}
		if (AttackerController == nullptr && ContextHandle.GetInstigatorAbilitySystemComponent() && ContextHandle.GetInstigatorAbilitySystemComponent() != &Data.Target)
		{
			if (ContextHandle.GetInstigatorAbilitySystemComponent()->AbilityActorInfo.IsValid())
			{
				AttackerController = ContextHandle.GetInstigatorAbilitySystemComponent()->AbilityActorInfo->PlayerController.Get();
			}
		}

		// 计算状态标记并回调角色
		const bool bShieldBroken = (OldShield > 0.f && NewShield <= 0.f);
		const bool bLethal = (NewHealth <= 0.f);

		UE_LOG(LogBlasterGAS, Log,
			TEXT("DamageResolved: Target=%s Attacker=%s Causer=%s In=%.2f ShieldLoss=%.2f HealthLoss=%.2f ShieldAfter=%.2f HealthAfter=%.2f Lethal=%d"),
			*GetNameSafe(TargetCharacter),
			*GetNameSafe(AttackerController),
			*GetNameSafe(ContextHandle.GetEffectCauser()),
			LocalIncomingDamage,
			ShieldAbsorbed,
			ActualHealthDamage,
			NewShield,
			NewHealth,
			bLethal ? 1 : 0);

		TargetCharacter->HandleGASDamageResolved(
			AttackerController,
			ContextHandle.GetEffectCauser(),
			LocalIncomingDamage,
			ShieldAbsorbed,
			ActualHealthDamage,
			bShieldBroken,
			bLethal
		);
	}
}

void UBlasterAttributeSet::OnRep_Health(const FGameplayAttributeData& OldHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBlasterAttributeSet, Health, OldHealth);
}

void UBlasterAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBlasterAttributeSet, MaxHealth, OldMaxHealth);
}

void UBlasterAttributeSet::OnRep_Shield(const FGameplayAttributeData& OldShield)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBlasterAttributeSet, Shield, OldShield);
}

void UBlasterAttributeSet::OnRep_MaxShield(const FGameplayAttributeData& OldMaxShield)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBlasterAttributeSet, MaxShield, OldMaxShield);
}
