// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_BlasterVitalInit.generated.h"

/**
 * C++ 内置的默认出生属性初始化 GE（可通过角色上的蓝图类配置覆盖）。
 * 按 MaxHealth -> Health -> MaxShield -> Shield 顺序通过 SetByCaller 写入初值。
 */
UCLASS()
class BLASTER_API UGE_BlasterVitalInit : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterVitalInit();
};
