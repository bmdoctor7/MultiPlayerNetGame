// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BlasterAbilitySystemLibrary.generated.h"

class AActor;
class AController;
class UAbilitySystemComponent;
class UGameplayEffect;

/**
 * 服务端权威伤害结算请求。
 */
USTRUCT(BlueprintType)
struct BLASTER_API FBlasterDamageRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "GAS|Damage")
	TObjectPtr<AController> SourceController = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "GAS|Damage")
	TObjectPtr<UAbilitySystemComponent> SourceASC = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "GAS|Damage")
	TObjectPtr<AActor> DamageCauser = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "GAS|Damage")
	TObjectPtr<AActor> TargetActor = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "GAS|Damage")
	float BaseDamage = 0.f;

	UPROPERTY(BlueprintReadWrite, Category = "GAS|Damage")
	bool bIsHeadShot = false;

	UPROPERTY(BlueprintReadWrite, Category = "GAS|Damage")
	FHitResult HitResult;

	UPROPERTY(BlueprintReadWrite, Category = "GAS|Damage")
	int32 ShotId = 0;

	/** 可选的伤害 GE 类覆盖；为空时回退到 C++ 内置的 UGE_BlasterDamage */
	UPROPERTY(BlueprintReadWrite, Category = "GAS|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass = nullptr;
};

/**
 * Blaster GAS 通用静态函数库（伤害入口与 ASC 辅助）。
 */
UCLASS()
class BLASTER_API UBlasterAbilitySystemLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 服务端统一权威伤害入口：校验目标与数值、调用一次 GameMode::CalculateDamage、下发 GE_Damage Spec。 */
	UFUNCTION(BlueprintCallable, Category = "Blaster|GAS|Damage", meta = (WorldContext = "WorldContextObject"))
	static bool ApplyBlasterDamage(const UObject* WorldContextObject, const FBlasterDamageRequest& Request);
};
