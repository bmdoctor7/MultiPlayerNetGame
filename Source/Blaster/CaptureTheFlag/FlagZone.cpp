#include "FlagZone.h"

#include "Blaster/GameMode/CaptureTheFlagGameMode.h"
#include "Blaster/Weapon/Flag.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/BlasterComponents/CombatComponent.h"
#include "Components/SphereComponent.h"

AFlagZone::AFlagZone()
{
	PrimaryActorTick.bCanEverTick = false;

	ZoneSphere = CreateDefaultSubobject<USphereComponent>(TEXT("ZoneSphere"));
	SetRootComponent(ZoneSphere);
}

void AFlagZone::BeginPlay()
{
	Super::BeginPlay();
	
	ZoneSphere->OnComponentBeginOverlap.AddDynamic(this, &AFlagZone::OnSphereOverlap);
}

void AFlagZone::OnSphereOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// Debug info: who overlapped
	FString ActorName = OtherActor ? OtherActor->GetName() : FString("None");
	FString CompName = OtherComp ? OtherComp->GetName() : FString("None");
	//UE_LOG(LogTemp, Warning, TEXT("FlagZone(%s) OnSphereOverlap: OtherActor=%s OtherComp=%s"), *GetName(), *ActorName, *CompName);

	// First, check if the overlapping actor is a character that may be carrying a flag
	ABlasterCharacter* OverlappingCharacter = Cast<ABlasterCharacter>(OtherActor);
	if (OverlappingCharacter)
	{
		UCombatComponent* Combat = OverlappingCharacter->GetCombat();
		//UE_LOG(LogTemp, Warning, TEXT("FlagZone: Character=%s HoldingFlag=%d Combat=%s"), *OverlappingCharacter->GetName(), Combat ? Combat->IsHoldingTheFlag() : 0, Combat ? TEXT("Valid") : TEXT("None"));

		// Check the flag the character is currently carrying
		AWeapon* Equipped = Combat ? Combat->GetHeldFlag() : nullptr;
		AFlag* HeldFlag = Equipped ? Cast<AFlag>(Equipped) : nullptr;
		if (HeldFlag)
		{
			//UE_LOG(LogTemp, Warning, TEXT("FlagZone: Character %s is holding flag %s (team=%d), zone team=%d"), *OverlappingCharacter->GetName(), *HeldFlag->GetName(), (int32)HeldFlag->GetTeam(), (int32)Team);
		}
		if (HeldFlag && HeldFlag->GetTeam() != Team)
		{
			//UE_LOG(LogTemp, Warning, TEXT("try get gamemode"));
			ACaptureTheFlagGameMode* GameMode = GetWorld()->GetAuthGameMode<ACaptureTheFlagGameMode>();
			if (GameMode)
			{
				//UE_LOG(LogTemp, Warning, TEXT("flagcaptured!"));
				GameMode->FlagCaptured(HeldFlag, this);
			}
			HeldFlag->ResetFlag();
			return; // handled
		}
	}

	// Fallback: maybe the flag itself (dropped) overlapped the zone
	AFlag* OverlappingFlag = Cast<AFlag>(OtherActor);
	if (OverlappingFlag && OverlappingFlag->GetTeam() != Team)
	{
		//UE_LOG(LogTemp, Warning, TEXT("FlagZone: Dropped flag %s overlapped zone (flag team=%d) zone team=%d"), *OverlappingFlag->GetName(), (int32)OverlappingFlag->GetTeam(), (int32)Team);
		ACaptureTheFlagGameMode* GameMode = GetWorld()->GetAuthGameMode<ACaptureTheFlagGameMode>();
		if (GameMode)
		{
			GameMode->FlagCaptured(OverlappingFlag, this);
		}
		OverlappingFlag->ResetFlag();
	}
	else
	{
		//UE_LOG(LogTemp, Warning, TEXT("FlagZone: No relevant flag or held flag found on actor %s"), *ActorName);
	}
}

