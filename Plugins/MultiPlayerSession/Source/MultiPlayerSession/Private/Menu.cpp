// Fill out your copyright notice in the Description page of Project Settings.


#include "Menu.h"
#include "Components/Button.h"
#include "MultiplayerSessionSubsystem.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
void UMenu::MenuSetup(int32 NumberOfPublicConnections, FString TypeOfMatch, FString LobbyPath)
{
	PathToLobby = FString::Printf(TEXT("%s?listen"), *LobbyPath);
	NumPublicConnections = NumberOfPublicConnections;
	MatchType = TypeOfMatch;
	AddToViewport();
	SetVisibility(ESlateVisibility::Visible);
	SetIsFocusable(true);

	UWorld* World = GetWorld();
	if (World)
	{
		APlayerController* PlayerController = World->GetFirstPlayerController();
		if (PlayerController)
		{
			FInputModeUIOnly InputModeData;
			InputModeData.SetWidgetToFocus(TakeWidget());
			InputModeData.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PlayerController->SetInputMode(InputModeData);
			PlayerController->SetShowMouseCursor(true);
		}
	}

	UGameInstance* GameInstance = GetGameInstance();
	if (GameInstance)
	{
		MultiPlayerSessionSubsystem = GameInstance->GetSubsystem<UMultiPlayerSessionSubsystem>();;
	}

	if (MultiPlayerSessionSubsystem)
	{
					MultiPlayerSessionSubsystem->MultiplayerOnCreateSessionComplete.AddDynamic(this, &ThisClass::OnCreateSession);
		MultiPlayerSessionSubsystem->MultiplayerOnFindSessionsComplete.AddUObject(this, &ThisClass::OnFindSessions);
		MultiPlayerSessionSubsystem->MultiplayerOnJoinSessionComplete.AddUObject(this, &ThisClass::OnJoinSession);
		MultiPlayerSessionSubsystem->MultiplayerOnDestroySessionComplete.AddDynamic(this, &ThisClass::OnDestroySession);
		MultiPlayerSessionSubsystem->MultiplayerOnStartSessionComplete.AddDynamic(this, &ThisClass::OnStartSession);
	}
}

bool UMenu::Initialize()
{
	if (!Super::Initialize())
	{
		return false;
	}

	if (HostButton)
	{
		HostButton->OnClicked.AddDynamic(this, &ThisClass::HostButtonClicked);
	}
	if (JoinButton)
	{
		JoinButton->OnClicked.AddDynamic(this, &ThisClass::JoinButtonClicked);
	}

	return true;
}

void UMenu::NativeDestruct()
{
	MenuTearDown();
	Super::NativeDestruct();
}

void UMenu::OnCreateSession(bool bWasSuccessful, const FString& FailureReason)
{
	if (bWasSuccessful)
	{
		UWorld* World = GetWorld();
		if (World)
		{
			World->ServerTravel(PathToLobby);
		}
	}
	else
	{
		FString Msg = FailureReason.IsEmpty() ? FString(TEXT("Failed to create session!")) : FString::Printf(TEXT("Failed to create session: %s"), *FailureReason);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, Msg);
		}
		UE_LOG(LogTemp, Warning, TEXT("UMenu::OnCreateSession - %s"), *Msg);
		if (HostButton) HostButton->SetIsEnabled(true);
	}
}

void UMenu::OnFindSessions(const TArray<FOnlineSessionSearchResult>& SessionResults, bool bWasSuccessful)
{
	if (MultiPlayerSessionSubsystem == nullptr)
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("UMenu::OnFindSessions - Found %d sessions, success=%d"), SessionResults.Num(), (int)bWasSuccessful);

	for (auto Result : SessionResults)
	{
		FString SettingsValue;
		Result.Session.SessionSettings.Get(FName("MatchType"), SettingsValue);
		if (SettingsValue == MatchType)
		{
			MultiPlayerSessionSubsystem->JoinSession(Result);
			return;
		}
	}
	if (!bWasSuccessful || SessionResults.Num() == 0)
	{
		if (JoinButton) JoinButton->SetIsEnabled(true);
		UE_LOG(LogTemp, Warning, TEXT("UMenu::OnFindSessions - No matching sessions found or find failed."));
	}
}

void UMenu::OnJoinSession(EOnJoinSessionCompleteResult::Type Result)
{
	// Provide user feedback on join result and attempt to travel on success
	if (Result != EOnJoinSessionCompleteResult::Success)
	{
		FString FailureReason;
		switch (Result)
		{
		case EOnJoinSessionCompleteResult::SessionIsFull:
			FailureReason = TEXT("Join failed: Session is full");
			break;
		case EOnJoinSessionCompleteResult::SessionDoesNotExist:
			FailureReason = TEXT("Join failed: Session does not exist");
			break;
		case EOnJoinSessionCompleteResult::CouldNotRetrieveAddress:
			FailureReason = TEXT("Join failed: Could not retrieve address");
			break;
		case EOnJoinSessionCompleteResult::AlreadyInSession:
			FailureReason = TEXT("Join failed: Already in session");
			break;
		default:
			FailureReason = TEXT("Join failed: Unknown error");
			break;
		}
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, FailureReason);
		UE_LOG(LogTemp, Warning, TEXT("UMenu::OnJoinSession - %s"), *FailureReason);
		if (JoinButton) JoinButton->SetIsEnabled(true);
		return;
	}

	IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	if (Subsystem)
	{
		IOnlineSessionPtr SessionInterface = Subsystem->GetSessionInterface();
		if (SessionInterface.IsValid())
		{
			FString Address;
			if (SessionInterface->GetResolvedConnectString(NAME_GameSession, Address) && !Address.IsEmpty())
			{
				UE_LOG(LogTemp, Log, TEXT("UMenu::OnJoinSession - Resolved address: %s"), *Address);
				APlayerController* PlayerController = GetGameInstance()->GetFirstLocalPlayerController();
				if (PlayerController)
				{
					PlayerController->ClientTravel(Address, ETravelType::TRAVEL_Absolute);
				}
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("UMenu::OnJoinSession - GetResolvedConnectString failed or returned empty address."));
				if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("Join failed: could not resolve server address."));
				if (JoinButton) JoinButton->SetIsEnabled(true);
			}
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("UMenu::OnJoinSession - SessionInterface invalid"));
			if (JoinButton) JoinButton->SetIsEnabled(true);
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("UMenu::OnJoinSession - Online subsystem null"));
		if (JoinButton) JoinButton->SetIsEnabled(true);
	}
}

void UMenu::OnDestroySession(bool bWasSuccessful)
{
}

void UMenu::OnStartSession(bool bWasSuccessful)
{
}

void UMenu::HostButtonClicked()
{
	if (!HostButton) return;

	// Disable immediately to avoid double-clicks, will be re-enabled on failure
	HostButton->SetIsEnabled(false);

	if (!MultiPlayerSessionSubsystem)
	{
		const FString Msg = TEXT("Cannot create session: MultiplayerSessionSubsystem is null");
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, Msg);
		UE_LOG(LogTemp, Error, TEXT("UMenu::HostButtonClicked: %s"), *Msg);
		HostButton->SetIsEnabled(true);
		return;
	}

	if (!MultiPlayerSessionSubsystem->IsValidSessionInterface())
	{
		const FString Msg = TEXT("Cannot create session: Session interface not available (check OnlineSubsystem/Steam)");
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, Msg);
		UE_LOG(LogTemp, Error, TEXT("UMenu::HostButtonClicked: %s"), *Msg);
		HostButton->SetIsEnabled(true);
		return;
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green, TEXT("Creating session..."));
	}

	MultiPlayerSessionSubsystem->CreateSession(NumPublicConnections, MatchType);
}

void UMenu::JoinButtonClicked()
{
	JoinButton->SetIsEnabled(false);
	if (MultiPlayerSessionSubsystem)
	{
		MultiPlayerSessionSubsystem->FindSessions(10000);
	}
}

void UMenu::MenuTearDown()
{
	RemoveFromParent();
	UWorld* World = GetWorld();
	if (World)
	{
		APlayerController* PlayerController = World->GetFirstPlayerController();
		if (PlayerController)
		{
			FInputModeGameOnly InputModeData;
			PlayerController->SetInputMode(InputModeData);
			PlayerController->SetShowMouseCursor(false);
		}
	}
}
