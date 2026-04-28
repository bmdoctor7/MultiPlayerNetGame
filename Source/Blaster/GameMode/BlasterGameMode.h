// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "BlasterGameMode.generated.h"


UCLASS()
class BLASTER_API ABlasterGameMode : public AGameMode
{
	GENERATED_BODY()
public:
	virtual float CalculateDamage(AController* Attacker, AController* Victim, float BaseDamage);
	
	//玩家死亡消失
	virtual void PlayerEliminated(class ABlasterCharacter* ElimmedCharacter, class ABlasterPlayerController* VictimController, ABlasterPlayerController* AttackerController);
	//玩家复活
	virtual void RequestRespawn(ACharacter* ElimmedCharacter, AController* ElimmedController);
};
