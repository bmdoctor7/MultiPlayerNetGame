// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_BlasterDamage.generated.h"

/**
 * C++ 内置的默认即时伤害 GE（可通过蓝图 GE 类覆盖）。
 * 将 SetByCaller(Data.Damage) 加到非复制 Meta Attribute IncomingDamage 上。
 */
UCLASS()
class BLASTER_API UGE_BlasterDamage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterDamage();
};
