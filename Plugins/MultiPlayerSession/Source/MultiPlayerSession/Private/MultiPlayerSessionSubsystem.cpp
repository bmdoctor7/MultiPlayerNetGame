// Fill out your copyright notice in the Description page of Project Settings.


#include "MultiPlayerSessionSubsystem.h"

#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "Online/OnlineSessionNames.h"

UMultiPlayerSessionSubsystem::UMultiPlayerSessionSubsystem():
	CreateSessionCompleteDelegate(FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnCreateSessionComplete)),
	FindSessionsCompleteDelegate(FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::OnFindSessionComplete)),
	JoinSessionCompleteDelegate(FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnJoinSessionComplete)),
	DestroySessionCompleteDelegate(FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::OnDestroySessionComplete)),
	StartSessionCompleteDelegate(FOnStartSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnStartSessionComplete))
{
	
}

void UMultiPlayerSessionSubsystem::CreateSession(int32 NumPublicConnections, FString MatchType)
{
	DesiredNumPublicConnections = NumPublicConnections;
	DesiredMatchType = MatchType;

	// Log current online subsystem for easier diagnosis
	IOnlineSubsystem* RuntimeSubsystem = Online::GetSubsystem(GetWorld());
	if (RuntimeSubsystem)
	{
		UE_LOG(LogTemp, Log, TEXT("UMultiPlayerSessionSubsystem::CreateSession - OnlineSubsystem at runtime: %s"), *RuntimeSubsystem->GetSubsystemName().ToString());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UMultiPlayerSessionSubsystem::CreateSession - OnlineSubsystem at runtime: null"));
	}

	if (!IsValidSessionInterface())
	{
		UE_LOG(LogTemp, Warning, TEXT("UMultiPlayerSessionSubsystem::CreateSession failed: SessionInterface invalid"));
		return;
	}

	auto ExistingSession = SessionInterface->GetNamedSession(NAME_GameSession);
	if (ExistingSession != nullptr)
	{
		bCreateSessionOnDestroy = true;
		LastNumPublicConnections = NumPublicConnections;
		LastMatchType = MatchType;
		DesiredNumPublicConnections = NumPublicConnections;
		DesiredMatchType = MatchType;

		DestroySession();

		// Wait for OnDestroySessionComplete to recreate the session
		return;
	}

	// Store the delegate in a FDelegateHandle so we can later remove it from the delegate list
	CreateSessionCompleteDelegateHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteDelegate);

	LastSessionSettings = MakeShareable(new FOnlineSessionSettings());
	LastSessionSettings->bIsLANMatch = RuntimeSubsystem && RuntimeSubsystem->GetSubsystemName() == "NULL";
	LastSessionSettings->NumPublicConnections = NumPublicConnections;
	LastSessionSettings->bAllowJoinInProgress = true;
	LastSessionSettings->bAllowJoinViaPresence = true;
	LastSessionSettings->bShouldAdvertise = true;
	LastSessionSettings->bUsesPresence = true;
	// When using Steam, bUseLobbiesIfAvailable must match bUsesPresence
	LastSessionSettings->bUseLobbiesIfAvailable = LastSessionSettings->bUsesPresence;
	LastSessionSettings->Set(FName("MatchType"), MatchType, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	// Narrow AppId 480 lobby discovery to this project.
	LastSessionSettings->Set(SEARCH_KEYWORDS, FString(TEXT("BlasterSession")), EOnlineDataAdvertisementType::ViaOnlineService);
	LastSessionSettings->BuildUniqueId = GetBuildUniqueId();

	const ULocalPlayer* LocalPlayer = GetWorld() ? GetWorld()->GetFirstLocalPlayerFromController() : nullptr;
	if (!LocalPlayer)
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteDelegateHandle);
		const FString Reason = TEXT("CreateSession failed: LocalPlayer is null");
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::CreateSession: %s"), *Reason);
		MultiplayerOnCreateSessionComplete.Broadcast(false, Reason);
		return;
	}

	const FUniqueNetIdRepl& NetId = LocalPlayer->GetPreferredUniqueNetId();
	if (!NetId.IsValid())
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteDelegateHandle);
		const FString Reason = TEXT("CreateSession failed: LocalPlayer PreferredUniqueNetId is invalid");
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::CreateSession: %s"), *Reason);
		MultiplayerOnCreateSessionComplete.Broadcast(false, Reason);
		return;
	}

	if (!SessionInterface->CreateSession(*NetId, NAME_GameSession, *LastSessionSettings))
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteDelegateHandle);

		// Log and broadcast failure with reason
		const FString Reason = TEXT("CreateSession call returned false (failed to start async create)");
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::CreateSession failed: %s"), *Reason);
		MultiplayerOnCreateSessionComplete.Broadcast(false, Reason);
	}
}

void UMultiPlayerSessionSubsystem::FindSessions(int32 MaxSearchResults)
{
	if (!IsValidSessionInterface())
	{
		return;
	}

	FindSessionsCompleteDelegateHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteDelegate);

	LastSessionSearch = MakeShareable(new FOnlineSessionSearch());
	LastSessionSearch->MaxSearchResults = MaxSearchResults;
	IOnlineSubsystem* RuntimeSubsystem = Online::GetSubsystem(GetWorld());
	LastSessionSearch->bIsLanQuery = RuntimeSubsystem && RuntimeSubsystem->GetSubsystemName() == "NULL";
	LastSessionSearch->QuerySettings.Set(SEARCH_PRESENCE, true, EOnlineComparisonOp::Equals);
	LastSessionSearch->QuerySettings.Set(SEARCH_KEYWORDS, FString(TEXT("BlasterSession")), EOnlineComparisonOp::Equals);

	const ULocalPlayer* LocalPlayer = GetWorld() ? GetWorld()->GetFirstLocalPlayerFromController() : nullptr;
	if (!LocalPlayer)
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteDelegateHandle);
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::FindSessions failed: LocalPlayer is null"));
		MultiplayerOnFindSessionsComplete.Broadcast(TArray<FOnlineSessionSearchResult>(), false);
		return;
	}

	const FUniqueNetIdRepl& NetId = LocalPlayer->GetPreferredUniqueNetId();
	if (!NetId.IsValid())
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteDelegateHandle);
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::FindSessions failed: LocalPlayer PreferredUniqueNetId is invalid"));
		MultiplayerOnFindSessionsComplete.Broadcast(TArray<FOnlineSessionSearchResult>(), false);
		return;
	}

	if (!SessionInterface->FindSessions(*NetId, LastSessionSearch.ToSharedRef()))
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteDelegateHandle);

		UE_LOG(LogTemp, Warning, TEXT("UMultiPlayerSessionSubsystem::FindSessions failed: FindSessions returned false"));
		MultiplayerOnFindSessionsComplete.Broadcast(TArray<FOnlineSessionSearchResult>(), false);
	}
}

void UMultiPlayerSessionSubsystem::JoinSession(const FOnlineSessionSearchResult& SessionResult)
{
	if (!SessionInterface.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UMultiPlayerSessionSubsystem::JoinSession failed: SessionInterface invalid"));
		MultiplayerOnJoinSessionComplete.Broadcast(EOnJoinSessionCompleteResult::UnknownError);
		return;
	}

	JoinSessionCompleteDelegateHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteDelegate);

	const ULocalPlayer* LocalPlayer = GetWorld() ? GetWorld()->GetFirstLocalPlayerFromController() : nullptr;
	if (!LocalPlayer)
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteDelegateHandle);
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::JoinSession failed: LocalPlayer is null"));
		MultiplayerOnJoinSessionComplete.Broadcast(EOnJoinSessionCompleteResult::UnknownError);
		return;
	}

	const FUniqueNetIdRepl& NetId = LocalPlayer->GetPreferredUniqueNetId();
	if (!NetId.IsValid())
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteDelegateHandle);
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::JoinSession failed: LocalPlayer PreferredUniqueNetId is invalid"));
		MultiplayerOnJoinSessionComplete.Broadcast(EOnJoinSessionCompleteResult::UnknownError);
		return;
	}

	if (!SessionInterface->JoinSession(*NetId, NAME_GameSession, SessionResult))
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteDelegateHandle);
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::JoinSession failed: JoinSession returned false"));
		MultiplayerOnJoinSessionComplete.Broadcast(EOnJoinSessionCompleteResult::UnknownError);
	}
}

void UMultiPlayerSessionSubsystem::DestroySession()
{
	if (!SessionInterface.IsValid())
	{
		MultiplayerOnDestroySessionComplete.Broadcast(false);
		return;
	}

	DestroySessionCompleteDelegateHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteDelegate);

	if (!SessionInterface->DestroySession(NAME_GameSession))
	{
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteDelegateHandle);
		MultiplayerOnDestroySessionComplete.Broadcast(false);
	}
}

void UMultiPlayerSessionSubsystem::StartSession()
{
}

bool UMultiPlayerSessionSubsystem::IsValidSessionInterface()
{
	if (!SessionInterface)
	{
		IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
		if (Subsystem)
		{
			SessionInterface = Subsystem->GetSessionInterface();
			if (!SessionInterface.IsValid())
			{
				UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::IsValidSessionInterface: Subsystem found but SessionInterface invalid"));
			}
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::IsValidSessionInterface: OnlineSubsystem is null"));
		}
	}
	return SessionInterface.IsValid();
}

void UMultiPlayerSessionSubsystem::OnCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (SessionInterface)
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteDelegateHandle);
	}

	if (bWasSuccessful)
	{
		MultiplayerOnCreateSessionComplete.Broadcast(true, FString());
	}
	else
	{
		const FString Reason = TEXT("OnCreateSessionComplete reported failure");
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::OnCreateSessionComplete: %s"), *Reason);
		MultiplayerOnCreateSessionComplete.Broadcast(false, Reason);
	}
}

void UMultiPlayerSessionSubsystem::OnFindSessionComplete(bool bWasSuccessful)
{
	if (SessionInterface)
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteDelegateHandle);
	}

	if (!LastSessionSearch.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UMultiPlayerSessionSubsystem::OnFindSessionComplete failed: LastSessionSearch invalid"));
		MultiplayerOnFindSessionsComplete.Broadcast(TArray<FOnlineSessionSearchResult>(), false);
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("UMultiPlayerSessionSubsystem::OnFindSessionComplete - success=%d, valid results=%d"), (int32)bWasSuccessful, LastSessionSearch->SearchResults.Num());

	if (LastSessionSearch->SearchResults.Num() <= 0)
	{
		MultiplayerOnFindSessionsComplete.Broadcast(TArray<FOnlineSessionSearchResult>(), bWasSuccessful);
		return;
	}

	MultiplayerOnFindSessionsComplete.Broadcast(LastSessionSearch->SearchResults, bWasSuccessful);
}

void UMultiPlayerSessionSubsystem::OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	if (SessionInterface)
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteDelegateHandle);
	}

	MultiplayerOnJoinSessionComplete.Broadcast(Result);
}

void UMultiPlayerSessionSubsystem::OnDestroySessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (SessionInterface)
	{
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteDelegateHandle);
	}
	if (bWasSuccessful && bCreateSessionOnDestroy)
	{
		bCreateSessionOnDestroy = false;
		CreateSession(LastNumPublicConnections, LastMatchType);
	}
	MultiplayerOnDestroySessionComplete.Broadcast(bWasSuccessful);
}

void UMultiPlayerSessionSubsystem::OnStartSessionComplete(FName SessionName, bool bWasSuccessful)
{
}
