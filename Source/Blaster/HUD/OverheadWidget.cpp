// Fill out your copyright notice in the Description page of Project Settings.


#include "OverheadWidget.h"

#include "Components/TextBlock.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Controller.h"

void UOverheadWidget::SetDisplayText(FString TextToDisplay)
{
	if (DisplayText)
	{
		DisplayText->SetText(FText::FromString(TextToDisplay));
	}
}

void UOverheadWidget::ShowPlayerNetRole(APawn* InPawn)
{
	if (InPawn == nullptr)
	{
		return;
	}

	// Get player name (prefer PlayerState)
	FString PlayerName;
	if (APlayerState* PS = InPawn->GetPlayerState<APlayerState>())
	{
		PlayerName = PS->GetPlayerName();
	}
	// Fallback to controller name
	if (PlayerName.IsEmpty())
	{
		if (AController* C = InPawn->GetController())
		{
			PlayerName = C->GetName();
		}
	}
	// Final fallback to pawn name
	if (PlayerName.IsEmpty())
	{
		PlayerName = InPawn->GetName();
	}

	// Get role string
	ENetRole LocalRole = InPawn->GetLocalRole();
	FString Role;
	switch (LocalRole)
	{
	case ENetRole::ROLE_Authority:
		Role = TEXT("Authority");
		break;
	case ENetRole::ROLE_AutonomousProxy:
		Role = TEXT("Autonomous Proxy");
		break;
	case ENetRole::ROLE_SimulatedProxy:
		Role = TEXT("Simulated Proxy");
		break;
	case ENetRole::ROLE_None:
		Role = TEXT("None");
		break;
	default:
		Role = TEXT("Unknown");
		break;
	}

	// Format: "PlayerName (Role)"
	FString LocalRoleString = FString::Printf(TEXT("%s (%s)"), *PlayerName, *Role);
	SetDisplayText(LocalRoleString);

	// If we used a fallback name (pawn name) it's likely PlayerState hasn't replicated yet on this client.
	// Retry a few times to pick up the replicated PlayerName.
	if (PlayerName == InPawn->GetName() && NameRetryAttempts < MaxNameRetryAttempts)
	{
		NameRetryAttempts++;
		if (UWorld* World = GetWorld())
		{
			FTimerDelegate TimerDel = FTimerDelegate::CreateUObject(this, &UOverheadWidget::ShowPlayerNetRole, InPawn);
			World->GetTimerManager().SetTimer(NameRetryTimerHandle, TimerDel, NameRetryDelay, false);
		}
	}
	else
	{
		// Reset attempts when we successfully got a real name or exhausted retries
		NameRetryAttempts = 0;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(NameRetryTimerHandle);
		}
	}
}

void UOverheadWidget::NativeDestruct()
{
	//清理逻辑
	RemoveFromParent();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(NameRetryTimerHandle);
	}
	Super::NativeDestruct();
}
