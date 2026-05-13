// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "BlasterGameMode.generated.h"

namespace MatchState
{
	extern BLASTER_API const FName Cooldown; // Match duration has been reached. Display winner and begin cooldown timer.
}
UCLASS()
class BLASTER_API ABlasterGameMode : public AGameMode
{
	GENERATED_BODY()
public:
	ABlasterGameMode();
	virtual void Tick(float DeltaTime) override;
	
	virtual float CalculateDamage(AController* Attacker, AController* Victim, float BaseDamage);
	
	//玩家死亡消失
	virtual void PlayerEliminated(class ABlasterCharacter* ElimmedCharacter, class ABlasterPlayerController* VictimController, ABlasterPlayerController* AttackerController);
	//玩家复活
	virtual void RequestRespawn(ACharacter* ElimmedCharacter, AController* ElimmedController);
	//退出游戏
	void PlayerLeftGame(class ABlasterPlayerState* PlayerLeaving); //积分榜中移除退出的玩家
	
	float LevelStartingTime = 0.f;
	UPROPERTY(EditDefaultsOnly)
	float WarmupTime = 10.f;  //开始游戏前热身时间
	UPROPERTY(EditDefaultsOnly)
	float MatchTime = 120.f;  //游戏时间
	UPROPERTY(EditDefaultsOnly)
	float CooldownTime = 10.f; //游戏结束后显示结果的时间
	
	bool bTeamsMatch = false;
	
protected:
	virtual void OnMatchStateSet() override;
	
private:
	virtual void BeginPlay() override;
	
	float CountdownTime = 0.f; //倒计时
public:
	FORCEINLINE float GetCountdownTime() const { return CountdownTime; }
};
