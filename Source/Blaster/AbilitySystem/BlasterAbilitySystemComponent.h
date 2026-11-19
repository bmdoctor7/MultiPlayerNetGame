// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "BlasterAbilitySystemComponent.generated.h"

/** InitAbilityActorInfo 跑完之后广播一次，用来挂那些"必须等 ASC 拿到 Avatar 才能做"的事 */
DECLARE_MULTICAST_DELEGATE(FOnAbilityActorInfoSet);

/**
 * GAS 骨架的 ASC。现在只做一件事：每次 InitAbilityActorInfo 完成后广播。
 * 后续要加的东西（初始 GE、授予技能、HUD 绑定）都挂在 OnAbilityActorInfoSet 上，
 * 这样不用在 Character 里到处 Cast。
 */
UCLASS()
class BLASTER_API UBlasterAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UBlasterAbilitySystemComponent();

	FOnAbilityActorInfoSet OnAbilityActorInfoSet;

	/** 基类里这个是 public，这里不能降到 protected —— 否则外部通过本类型指针调不到 */
	virtual void InitAbilityActorInfo(AActor* InOwnerActor, AActor* InAvatarActor) override;
};
