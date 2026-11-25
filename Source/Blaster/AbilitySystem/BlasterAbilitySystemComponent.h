// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "BlasterAbilitySystemComponent.generated.h"

/** InitAbilityActorInfo 跑完之后广播一次，传递 (OwnerActor, AvatarActor) 以便监听方核对当前 Avatar */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAbilityActorInfoSet, AActor* /*OwnerActor*/, AActor* /*AvatarActor*/);

/**
 * Blaster 的 GAS 组件。负责初始化/安全清理 Avatar ActorInfo，并提供生命周期日志与通知。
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

	/** 仅当当前 Avatar 仍为 ExpectedAvatar 时才清理 Avatar 相关状态，避免旧 Pawn 晚销毁误清重生新 Pawn */
	void ClearAvatarActorInfoIfMatching(AActor* ExpectedAvatar);
};
