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
	
	void EquipWeapon(class AWeapon* WeaponToEquip);
	void JumpToShotgunEnd();
	
protected:
	virtual void BeginPlay() override;
	
					/*  准星设置  */
	void SetHUDCrosshairs(float DeltaTime);
	
					/*  Rep_Notify  */
	UFUNCTION()
	void OnRep_EquippedWeapon();
	
			/*  Aim  */
	void SetAiming(bool bIsAiming);
	UFUNCTION(Server, Reliable)
	void ServerSetAiming(bool bIsAiming); //服务器执行（客户端瞄准要让服务器知道再通过Rep_Notify同步给其他客户端）
	
			/*  fire  */
	void TraceUnderCrosshairs(FHitResult& TraceHitResult); //射线检测被子弹打到的地方
	void FireButtonPressed(bool bPressed);
	void Fire();
	void FireProjectileWeapon();
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerFire(const FVector_NetQuantize& TraceHitTarget, float FireDelay);
	UFUNCTION(NetMulticast, Reliable)
	void MulticastFire(const FVector_NetQuantize& TraceHitTarget); //服务器调用（在服务端和客户端都生效）
	void LocalFire(const FVector_NetQuantize& TraceHitTarget);
	
	
	
	void AttachActorToRightHand(AActor* ActorToAttach);
	//void AttachActorToLeftHand(AActor* ActorToAttach);
	void AttachFlagToLeftHand(AWeapon* Flag);
	
	

	
private:	
	UPROPERTY(EditAnywhere)
	float BaseWalkSpeed;
	UPROPERTY(EditAnywhere)
	float AimWalkSpeed;
	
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
	void InterpFOV(float DeltaTime);
	
	UPROPERTY()
	class ABlasterCharacter* Character;

	UPROPERTY(ReplicatedUsing = OnRep_EquippedWeapon)
	AWeapon* EquippedWeapon;
	//UPROPERTY(ReplicatedUsing = OnRep_CombatState)
	ECombatState CombatState = ECombatState::ECS_Unoccupied;
	
	UPROPERTY(ReplicatedUsing = OnRep_Aiming)
	bool bAiming = false;
	bool bAimButtonPressed = false;
	UFUNCTION()
	void OnRep_Aiming();
	
	FTimerHandle FireTimer;
	FVector HitTarget;
	bool bFireButtonPressed;
	void StartFireTimer();
	void FireTimerFinished();
	bool bCanFire = true;
	bool CanFire();
	
	UPROPERTY(EditAnywhere, Category = Combat)
	bool bHoldingTheFlag = false;
};
