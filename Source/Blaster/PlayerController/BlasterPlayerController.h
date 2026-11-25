
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BlasterPlayerController.generated.h"

class UAbilitySystemComponent;
struct FOnAttributeChangeData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHighPingDelegate, bool, bPingTooHigh);

UCLASS()
class BLASTER_API ABlasterPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** GAS：绑定/刷新来自 PlayerState ASC 的血盾属性变化委托 */
	void BindToAbilitySystem(UAbilitySystemComponent* InASC);
	void UnbindFromAbilitySystem();
	void RefreshVitalHUDFromASC();
	
	void BroadcastElim(APlayerState* Attacker, APlayerState* Victim);
	
	void SetHUDHealth(float Health, float MaxHealth);
	void SetHUDShield(float Shield, float MaxShield);
	void SetHUDScore(float Score);
	void SetHUDDefeats(int32 Defeats);
	void SetHUDWeaponAmmo(int32 Ammo);
	void SetHUDCarriedAmmo(int32 Ammo);
	void SetHUDGrenades(int32 Grenades);
	
	void HideTeamScores();
	void InitTeamScores();
	void SetHUDRedTeamScore(int32 RedScore);
	void SetHUDBlueTeamScore(int32 BlueScore);
	
	float SingleTripTime = 0.f;  //  1/2 RTT
	void SetHUDMatchCountdown(float CountdownTime);
	void SetHUDAnnouncementCountdown(float CountdownTime);
	virtual float GetServerTime(); // Synced with server world clock
	virtual void ReceivedPlayer() override; // Sync with server clock as soon as possible
	
	FHighPingDelegate HighPingDelegate;
	
	void OnMatchStateSet(FName State, bool bTeamsMatch = false);
	void HandleMatchHasStarted(bool bTeamsMatch = false);
	void HandleCooldown();
	
protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;
	void SetHUDTime();
	void PollInit();//延迟初始化补偿，防止 HUD 创建时序晚于角色/控制器数据更新
	
	virtual void SetupInputComponent() override;
	void ShowReturnToMainMenu();
	void ReturnToMainMenuButtonPressed();
	
	UFUNCTION(Client, Reliable)
	void ClientElimAnnouncement(APlayerState* Attacker, APlayerState* Victim);
	
	UPROPERTY(ReplicatedUsing = OnRep_ShowTeamScores)
	bool bShowTeamScores = false;
	UFUNCTION()
	void OnRep_ShowTeamScores();
	
	//Sync
	UPROPERTY(EditAnywhere, Category = Time)
	float TimeSyncFrequency = 5.f; //同步频率
	float TimeSyncRunningTime = 0.f;  //距上次同步时间
	void CheckTimeSync(float DeltaTime);
	UFUNCTION(Server, Reliable)
	void ServerRequestServerTime(float TimeOfClientRequest);// 客户端请求服务端时间（服务端执行）
	UFUNCTION(Client, Reliable)
	void ClientReportServerTime(float TimeOfClientRequest, float TimeServerReceivedClientRequest);// 服务端发送当前时间到客户端，客户端计算RTT（客户端执行）
	float ClientServerDelta = 0.f; // difference between client and server time
	
	//Ping
	void HighPingWarning();
	void StopHighPingWarning();
	void CheckPing(float DeltaTime);
	UFUNCTION(Server, Reliable)
	void ServerReportPingStatus(bool bHighPing);
	
	UFUNCTION(Server, Reliable)
	void ServerCheckMatchState();
	UFUNCTION(Client, Reliable)
	void ClientJoinMidgame(FName StateOfMatch, float Warmup, float Match, float Cooldown, float StartingTime);
	
	FString GetInfoText(const TArray<class ABlasterPlayerState*>& Players);
	FString GetTeamsInfoText(class ABlasterGameState* BlasterGameState);
	
private:
	UPROPERTY(EditAnywhere, Category = Input)
	class UInputMappingContext* ReturnToMainMenuMappingContext;
	UPROPERTY(EditAnywhere, Category = Input)
	class UInputAction* ReturnToMainMenuAction;
	
	UPROPERTY()
	class ABlasterGameMode* BlasterGameMode;
	UPROPERTY()
	class ABlasterHUD* BlasterHUD;
	UPROPERTY()
	class UCharacterOverlay* CharacterOverlay;
	
	float LevelStartingTime = 0.f;
	float MatchTime = 0.f;
	float WarmupTime = 0.f;
	float CooldownTime = 0.f;
	uint32 CountdownInt = 0;
	UPROPERTY(ReplicatedUsing = OnRep_MatchState)
	FName MatchState;
	UFUNCTION()
	void OnRep_MatchState();
	
	
	float HUDHealth;
	float HUDMaxHealth;
	bool bInitializeHealth = false;
	
	float HUDScore;
	bool bInitializeScore = false;
	
	int32 HUDDefeats;
	bool bInitializeDefeats = false;
	
	int32 HUDGrenades;
	bool bInitializeGrenades = false;
	
	float HUDShield;
	float HUDMaxShield;
	bool bInitializeShield = false;
	
	float HUDCarriedAmmo;
	bool bInitializeCarriedAmmo = false;
	float HUDWeaponAmmo;
	bool bInitializeWeaponAmmo = false;
	
	UPROPERTY(EditAnywhere, Category = HUD)
	TSubclassOf<class UUserWidget> ReturnToMainMenuWidget;
	UPROPERTY()
	class UReturnToMainMenu* ReturnToMainMenu;
	bool bReturnToMainMenuOpen = false;
	

	//Ping
	float HighPingRunningTime = 0.f;
	float PingAnimationRunningTime = 0.f;
	UPROPERTY(EditAnywhere)
	float HighPingDuration = 5.f;
	UPROPERTY(EditAnywhere)
	float HighPingThreshold = 50.f;  //高ping警告阈值
	UPROPERTY(EditAnywhere)
	float CheckPingFrequency = 20.f;

	// GAS HUD 属性订阅状态
	void OnHealthAttributeChanged(const FOnAttributeChangeData& Data);
	void OnMaxHealthAttributeChanged(const FOnAttributeChangeData& Data);
	void OnShieldAttributeChanged(const FOnAttributeChangeData& Data);
	void OnMaxShieldAttributeChanged(const FOnAttributeChangeData& Data);

	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	FDelegateHandle HealthChangedDelegateHandle;
	FDelegateHandle MaxHealthChangedDelegateHandle;
	FDelegateHandle ShieldChangedDelegateHandle;
	FDelegateHandle MaxShieldChangedDelegateHandle;
};
