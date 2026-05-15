// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blaster/BlasterTypes/CombatState.h"
#include "Blaster/HUD/BlasterHUD.h"
#include "Blaster/Weapon/Weapon.h"
#include "Components/ActorComponent.h"
#include "CombatComponent.generated.h"



UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class BLASTER_API UCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	UCombatComponent();
	friend class ABlasterCharacter;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	
						/*  Weapon  */
	void EquipWeapon(class AWeapon* WeaponToEquip);
	void EquipPrimaryWeapon(AWeapon* WeaponToEquip);
	void EquipSecondaryWeapon(AWeapon* WeaponToEquip);
	void DropEquippedWeapon() const;
	void JumpToShotgunEnd();
	void PlayEquipWeaponSound(AWeapon* WeaponToEquip);
	
	void SwapWeapons();
	UFUNCTION(BlueprintCallable)
	void FinishSwap(); //设置角色状态
	UFUNCTION(BlueprintCallable)
	void FinishSwapAttachWeapons();  //设置武器状态
	
	void FireButtonPressed(bool bPressed);
	
	UFUNCTION(BlueprintCallable)
	void LaunchGrenade();
	UFUNCTION(Server, Reliable)
	void ServerLaunchGrenade(const FVector_NetQuantize& Target);
	
	virtual void BeginPlay() override;
	
	//Reload
	bool bLocallyReloading = false;  //客户端预测
	void Reload(); //换弹
	void ReloadEmptyWeapon(); //没子弹时自动换弹
	UFUNCTION(BlueprintCallable)
	void FinishReloading();  //ABP调用，动画结束更新弹药ui
	UFUNCTION(BlueprintCallable)
	void ShotgunShellReload(); //ABP调用，霰弹枪换弹时特殊处理
	UFUNCTION(BlueprintCallable)
	void ThrowGrenadeFinished(); //ABP调用，手雷投掷动画结束后重新右手持武器

	void PickupAmmo(EWeaponType WeaponType, int32 AmmoAmount);
	
protected:
	
					/*  准星设置  */
	void SetHUDCrosshairs(float DeltaTime);
	
					/*  Rep_Notify  */
	UFUNCTION()
	void OnRep_EquippedWeapon();
	UFUNCTION()
	void OnRep_SecondaryWeapon();
	
					/*  Aim  */
	void SetAiming(bool bIsAiming);
	UFUNCTION(Server, Reliable)
	void ServerSetAiming(bool bIsAiming); //服务器执行（客户端瞄准要让服务器知道再通过Rep_Notify同步给其他客户端）
	
					/*  fire  */
	void TraceUnderCrosshairs(FHitResult& TraceHitResult); //射线检测被子弹打到的地方
	void Fire();
	void FireProjectileWeapon();
	void FireHitScanWeapon();
	void FireShotgun();
	
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerFire(const FVector_NetQuantize& TraceHitTarget, float FireDelay);
	UFUNCTION(NetMulticast, Reliable)
	void MulticastFire(const FVector_NetQuantize& TraceHitTarget); //服务器调用（在服务端和客户端都生效）
	void LocalFire(const FVector_NetQuantize& TraceHitTarget);
	
	void ShotgunLocalFire(const TArray<FVector_NetQuantize>& TraceHitTargets);
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerShotgunFire(const TArray<FVector_NetQuantize>& TraceHitTargets, float FireDelay);
	UFUNCTION(NetMulticast, Reliable)
	void MulticastShotgunFire(const TArray<FVector_NetQuantize>& TraceHitTargets);
	
	void UpdateCarriedAmmo();
	
				/* Grenade Throw */
	UPROPERTY(EditAnywhere)
	TSubclassOf<class AProjectile> GrenadeClass;
	void ThrowGrenade();
	UFUNCTION(Server, Reliable)
	void ServerThrowGrenade();
	
	
	//换弹
	UFUNCTION(Server, Reliable)
	void ServerReload();
	void HandleReload();
	int32 AmountToReload(); //换弹时要装入的弹药数
	
	//FABRIK
	void AttachActorToRightHand(AActor* ActorToAttach) const;
	void AttachActorToLeftHand(AActor* ActorToAttach) const; //扔手榴弹时武器拿在左手
	void AttachActorToBackpack(AActor* ActorToAttach) const; //捡起第二把武器到背上
	void AttachFlagToHead(AWeapon* Flag) const;
	void ShowAttachedGrenade(bool bShowGrenade);
	

	
private:	
	UPROPERTY()
	class ABlasterCharacter* Character;
	UPROPERTY(EditAnywhere)
	float BaseWalkSpeed;
	UPROPERTY(EditAnywhere)
	float AimWalkSpeed;
	
	UPROPERTY(ReplicatedUsing = OnRep_EquippedWeapon)
	AWeapon* EquippedWeapon;
	UPROPERTY(ReplicatedUsing = OnRep_SecondaryWeapon)
	AWeapon* SecondaryWeapon;
	UPROPERTY(ReplicatedUsing = OnRep_CombatState)
	ECombatState CombatState = ECombatState::ECS_Unoccupied;
	UFUNCTION()
	void OnRep_CombatState();
	
						/*  准星设置  */
	UPROPERTY()
	class ABlasterPlayerController* Controller;
	UPROPERTY()
	class ABlasterHUD* HUD;
	FHUDPackage HUDPackage;
	float CrosshairVelocityFactor; //移动时的准星扩散
	float CrosshairInAirFactor;  //空中时的扩散
	float CrosshairAimFactor; //瞄准射击时的扩散
	float CrosshairShootingFactor; //正常射击时的扩散
	//瞄准时缩放
	float DefaultFOV;
	float CurrentFOV;
	UPROPERTY(EditAnywhere, Category = Combat)
	float ZoomedFOV = 30.f;
	UPROPERTY(EditAnywhere, Category = Combat)
	float ZoomInterpSpeed = 20.f;
	void InterpFOV(float DeltaTime); //瞄准时放大视野
	
	
	UPROPERTY(ReplicatedUsing = OnRep_Aiming)
	bool bAiming = false;
	bool bAimButtonPressed = false;
	UFUNCTION()
	void OnRep_Aiming(); //客户端预测
	
						/*  开火  */
	FTimerHandle FireTimer;
	FVector HitTarget;
	bool bFireButtonPressed;
	void StartFireTimer();
	void FireTimerFinished();
	bool bCanFire = true;
	bool CanFire();
	
						/* Grenade */
	UPROPERTY(ReplicatedUsing = OnRep_Grenades)
	int32 Grenades = 4;
	UPROPERTY(EditAnywhere)
	int32 MaxGrenades = 4;
	UFUNCTION()
	void OnRep_Grenades();
	void UpdateHUDGrenades();
	
						//弹药设置
	UPROPERTY(ReplicatedUsing = OnRep_CarriedAmmo)
	int32 CarriedAmmo;
	UPROPERTY(EditAnywhere)
	int32 MaxCarriedAmmo = 500; //各种弹药最大可携带数
	UFUNCTION()
	void OnRep_CarriedAmmo();
	//不同种类武器初始弹药设置
	TMap<EWeaponType, int32> CarriedAmmoMap;
	UPROPERTY(EditAnywhere)
	int32 StartingARAmmo = 30;
	UPROPERTY(EditAnywhere)
	int32 StartingRocketAmmo = 0;
	UPROPERTY(EditAnywhere)
	int32 StartingPistolAmmo = 0;
	UPROPERTY(EditAnywhere)
	int32 StartingSMGAmmo = 0;
	UPROPERTY(EditAnywhere)
	int32 StartingShotgunAmmo = 0;
	UPROPERTY(EditAnywhere)
	int32 StartingSniperAmmo = 0;
	UPROPERTY(EditAnywhere)
	int32 StartingGrenadeLauncherAmmo = 0;
	void InitializeCarriedAmmo();
	void UpdateAmmoValues();  //换弹结束更新弹药
	void UpdateShotgunAmmoValues(); //霰弹枪特殊换弹
	
	//夺旗模式
	UPROPERTY(ReplicatedUsing = OnRep_HoldingTheFlag)
	bool bHoldingTheFlag = false;
	UFUNCTION()
	void OnRep_HoldingTheFlag();
	UPROPERTY()
	AWeapon* TheFlag;
	
public:
	FORCEINLINE int32 GetGrenades() const { return Grenades; }
	FORCEINLINE bool IsHoldingTheFlag() const { return bHoldingTheFlag; }
	FORCEINLINE AWeapon* GetHeldFlag() const { return TheFlag; }
	bool ShouldSwapWeapons();
};
