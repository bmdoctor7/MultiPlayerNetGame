// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "OverheadWidget.generated.h"


UCLASS()
class BLASTER_API UOverheadWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UPROPERTY(meta = (BindWidget))
	class UTextBlock* DisplayText;

	void SetDisplayText(FString TextToDisplay); //辅助函数：显示字符

	UFUNCTION(BlueprintCallable)
	void ShowPlayerNetRole(APawn* InPawn); //根据角色的网络状态显示对应字符

protected:
	virtual void NativeDestruct() override;; //该对象销毁时自动调用

private:
	// Retry logic for PlayerName replication delay
	int32 NameRetryAttempts = 0;
	FTimerHandle NameRetryTimerHandle;
	static constexpr int32 MaxNameRetryAttempts = 6;
	static constexpr float NameRetryDelay = 0.5f; // seconds
};
