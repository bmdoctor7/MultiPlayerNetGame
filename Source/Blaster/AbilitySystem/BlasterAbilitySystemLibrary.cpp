// Fill out your copyright notice in the Description page of Project Settings.

#include "Blaster/AbilitySystem/BlasterAbilitySystemLibrary.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Blaster/AbilitySystem/BlasterGameplayTags.h"
#include "Blaster/AbilitySystem/Effects/GE_BlasterDamage.h"
#include "Blaster/Blaster.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/GameMode/BlasterGameMode.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

bool UBlasterAbilitySystemLibrary::ApplyBlasterDamage(const UObject* WorldContextObject, const FBlasterDamageRequest& Request)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (World == nullptr)
	{
		UE_LOG(LogBlasterGAS, Warning, TEXT("ApplyBlasterDamage rejected: invalid WorldContext."));
		return false;
	}

	if (World->GetNetMode() == NM_Client)
	{
		UE_LOG(LogBlasterGAS, Warning, TEXT("ApplyBlasterDamage rejected: called on client."));
		return false;
	}

	if (Request.TargetActor == nullptr)
	{
		UE_LOG(LogBlasterGAS, Verbose, TEXT("ApplyBlasterDamage rejected: TargetActor is null."));
		return false;
	}

	if (!FMath::IsFinite(Request.BaseDamage) || Request.BaseDamage <= 0.f)
	{
		UE_LOG(LogBlasterGAS, Verbose, TEXT("ApplyBlasterDamage rejected: non-positive or non-finite BaseDamage=%.2f Target=%s."),
			Request.BaseDamage, *GetNameSafe(Request.TargetActor));
		return false;
	}

	ABlasterCharacter* TargetCharacter = Cast<ABlasterCharacter>(Request.TargetActor);
	if (TargetCharacter && TargetCharacter->IsElimmed())
	{
		UE_LOG(LogBlasterGAS, Verbose, TEXT("ApplyBlasterDamage rejected: Target=%s is already eliminated."), *GetNameSafe(TargetCharacter));
		return false;
	}

	ABlasterGameMode* BlasterGameMode = World->GetAuthGameMode<ABlasterGameMode>();
	if (BlasterGameMode == nullptr)
	{
		UE_LOG(LogBlasterGAS, Warning, TEXT("ApplyBlasterDamage rejected: AuthGameMode is not ABlasterGameMode."));
		return false;
	}

	AController* TargetController = nullptr;
	if (APawn* TargetPawn = Cast<APawn>(Request.TargetActor))
	{
		TargetController = TargetPawn->GetController();
	}

	const float CalculatedDamage = BlasterGameMode->CalculateDamage(Request.SourceController, TargetController, Request.BaseDamage);
	if (!FMath::IsFinite(CalculatedDamage) || CalculatedDamage <= 0.f)
	{
		UE_LOG(LogBlasterGAS, Verbose,
			TEXT("ApplyBlasterDamage rejected by GameMode::CalculateDamage (FriendlyFire/Rule): Source=%s Target=%s Base=%.2f Calc=%.2f ShotId=%d"),
			*GetNameSafe(Request.SourceController),
			*GetNameSafe(Request.TargetActor),
			Request.BaseDamage,
			CalculatedDamage,
			Request.ShotId);
		return false;
	}

	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Request.TargetActor);
	if (TargetASC == nullptr)
	{
		UE_LOG(LogBlasterGAS, Warning, TEXT("ApplyBlasterDamage failed: Target=%s has no AbilitySystemComponent."), *GetNameSafe(Request.TargetActor));
		return false;
	}

	// 若无有效 SourceASC（如环境伤害或来源已销毁），显式使用 TargetASC 构造本地 Spec，
	// 但 Context 的 Instigator/Causer 仍保留 Request 传入的真实归属，不从目标反推攻击者。
	UAbilitySystemComponent* SpecCreatorASC = Request.SourceASC;
	if (SpecCreatorASC == nullptr && Request.SourceController)
	{
		if (APawn* SourcePawn = Request.SourceController->GetPawn())
		{
			SpecCreatorASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(SourcePawn);
		}
		if (SpecCreatorASC == nullptr && Request.SourceController->PlayerState)
		{
			SpecCreatorASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Request.SourceController->PlayerState);
		}
	}
	if (SpecCreatorASC == nullptr)
	{
		SpecCreatorASC = TargetASC;
	}

	TSubclassOf<UGameplayEffect> EffectiveDamageClass = Request.DamageEffectClass;
	if (EffectiveDamageClass == nullptr)
	{
		EffectiveDamageClass = UGE_BlasterDamage::StaticClass();
	}

	FGameplayEffectContextHandle ContextHandle = SpecCreatorASC->MakeEffectContext();
	AActor* InstigatorActor = Request.SourceController ? static_cast<AActor*>(Request.SourceController->GetPawn()) : nullptr;
	if (InstigatorActor == nullptr)
	{
		InstigatorActor = Request.SourceController;
	}
	ContextHandle.AddInstigator(InstigatorActor, Request.DamageCauser);
	if (Request.DamageCauser)
	{
		ContextHandle.AddSourceObject(Request.DamageCauser);
	}
	if (Request.HitResult.bBlockingHit || Request.HitResult.GetActor() != nullptr)
	{
		ContextHandle.AddHitResult(Request.HitResult);
	}

	FGameplayEffectSpecHandle SpecHandle = SpecCreatorASC->MakeOutgoingSpec(EffectiveDamageClass, 1.f, ContextHandle);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		UE_LOG(LogBlasterGAS, Error, TEXT("ApplyBlasterDamage failed: could not build Spec from %s."), *GetNameSafe(EffectiveDamageClass.Get()));
		return false;
	}

	SpecHandle.Data->SetSetByCallerMagnitude(BlasterGameplayTags::Data_Damage, CalculatedDamage);
	if (Request.bIsHeadShot)
	{
		SpecHandle.Data->AddDynamicAssetTag(BlasterGameplayTags::Damage_Hit_HeadShot);
	}

	SpecCreatorASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
	return true;
}
