// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "WeaponTypes.h"
#include "Blaster/BlasterTypes/Team.h"
#include "GameFramework/Actor.h"
#include "Weapon.generated.h"

UENUM(BlueprintType)
enum class EWeaponState : uint8
{
	EWS_Initial UMETA(DisplayName = "Initial State"),
	EWS_Equipped UMETA(DisplayName = "Equipped"),
	EWS_EquippedSecondary UMETA(DisplayName = "Equipped Secondary"),
	EWS_Dropped UMETA(DisplayName = "Dropped"),

	EWS_MAX UMETA(DisplayName = "DefaultMAX")
};

UENUM(BlueprintType)
enum class EFireType : uint8
{
	EFT_HitScan UMETA(DisplayName = "Hit Scan Weapon"),
	EFT_Projectile UMETA(DisplayName = "Projectile Weapon"),
	EFT_Shotgun UMETA(DisplayName = "Shotgun Weapon"),

	EFT_MAX UMETA(DisplayName = "DefaultMAX")
};

UCLASS()
class BLASTER_API AWeapon : public AActor
{
	GENERATED_BODY()
public:	
	AWeapon();
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnRep_Owner() override; //武器被捡起时立刻触发
	
	bool bDestroyWeapon = false;  //是否销毁武器（初始武器死亡后要销毁）
	virtual void Dropped();
	
	FVector TraceEndWithScatter(const FVector& HitTarget);  //随机选取射线终点（射击扩散）
	
	UPROPERTY(EditAnywhere)
	class USoundCue* EquipSound;
	
	UPROPERTY(EditAnywhere)
	EFireType FireType;
	UPROPERTY(EditAnywhere, Category = Combat)
	bool bAutomatic = true;  //是否全自动开枪
	UPROPERTY(EditAnywhere, Category = Combat)
	float FireDelay = .15f;
	UPROPERTY(EditAnywhere, Category = "Weapon Scatter")
	bool bUseScatter = false;  //射击是否有扩散
	virtual void Fire(const FVector& HitTarget);
	
	void ShowPickupWidget(bool bShowWidget) const;
	
	void SetHUDAmmo();
	void AddAmmo(int32 AmmoToAdd);
	
					/*  十字准星UI渲染  */
	UPROPERTY(EditAnywhere, Category = Crosshairs)
	class UTexture2D* CrosshairsCenter;
	UPROPERTY(EditAnywhere, Category = Crosshairs)
	UTexture2D* CrosshairsLeft;
	UPROPERTY(EditAnywhere, Category = Crosshairs)
	UTexture2D* CrosshairsRight;
	UPROPERTY(EditAnywhere, Category = Crosshairs)
	UTexture2D* CrosshairsTop;
	UPROPERTY(EditAnywhere, Category = Crosshairs)
	UTexture2D* CrosshairsBottom;
	
					/*  瞄准时缩放 */
	UPROPERTY(EditAnywhere)
	float ZoomedFOV = 30.f;
	UPROPERTY(EditAnywhere)
	float ZoomInterpSpeed = 20.f;
	
	void EnableCustomDepth(bool bEnable); //是否显示武器轮廓
	
protected:
	virtual void BeginPlay() override;
	UPROPERTY(Replicated, EditAnywhere)
	bool bUseServerSideRewind = false;
	
	UPROPERTY()
	class ABlasterCharacter* BlasterOwnerCharacter;
	UPROPERTY()
	class ABlasterPlayerController* BlasterOwnerController;
	
	UPROPERTY(EditAnywhere)
	float Damage = 20.f;
	UPROPERTY(EditAnywhere)
	float HeadShotDamage = 40.f;
	
	//子弹扩散设置
	UPROPERTY(editAnywhere)
	bool isDrawScatter = false;
	UPROPERTY(EditAnywhere, Category = "Weapon Scatter")
	float DistanceToSphere = 800.f;
	UPROPERTY(EditAnywhere, Category = "Weapon Scatter")
	float SphereRadius = 75.f; //扩散范围
	
	virtual void OnWeaponStateSet();
	virtual void OnEquipped();
	virtual void OnEquippedSecondary();
	virtual void OnDropped();
	
	UFUNCTION()
	virtual void OnSphereOverlap(UPrimitiveComponent* OverlappedComponent,AActor* OtherActor,UPrimitiveComponent* OtherComp,int32 OtherBodyIndex,bool bFromSweep,const FHitResult& SweepResult);
	UFUNCTION()
	void OnSphereEndOverlap(UPrimitiveComponent* OverlappedComponent,AActor* OtherActor,UPrimitiveComponent* OtherComp,int32 OtherBodyIndex);

private:
	UPROPERTY(VisibleAnywhere, Category = "Weapon Properties")
	USkeletalMeshComponent* WeaponMesh; //武器贴图
	UPROPERTY(EditAnywhere, Category = "Weapon Properties")
	class UAnimationAsset* FireAnimation; //开火动画
	UPROPERTY(VisibleAnywhere, Category = "Weapon Properties")
	class USphereComponent* AreaSphere; //拾取范围
	UPROPERTY(VisibleAnywhere, Category = "Weapon Properties")
	class UWidgetComponent* PickupWidget; //拾取提示UI
	UPROPERTY(EditAnywhere)
	TSubclassOf<class ACasing> CasingClass; //弹壳
	
	UPROPERTY(EditAnywhere)
	ETeam Team;
	UPROPERTY(EditAnywhere)
	EWeaponType WeaponType;
	
	UPROPERTY(ReplicatedUsing = OnRep_WeaponState, VisibleAnywhere, Category = "Weapon Properties")
	EWeaponState WeaponState;
	UFUNCTION()
	void OnRep_WeaponState();
    	
	int32 Sequence = 0;  //客户端还未处理的来自服务器的更正请求
	UPROPERTY(EditAnywhere)
	int32 Ammo;  //子弹
	UPROPERTY(EditAnywhere)
	int32 MagCapacity;
	void SpendRound();  //消耗子弹
	UFUNCTION(Client, Reliable)
	void ClientUpdateAmmo(int32 ServerAmmo); //仅客户端执行（客户端预测）
	UFUNCTION(Client, Reliable)
	void ClientAddAmmo(int32 AmmoToAdd);
	
	

	UFUNCTION()
	void OnPingTooHigh(bool bPingTooHigh); //ping过高时停止使用服务器时间戳进行射击判定
	
public:
	void SetWeaponState(EWeaponState State);
	FORCEINLINE EWeaponType GetWeaponType() const { return WeaponType; }
	FORCEINLINE ETeam GetTeam() const { return Team; }
	
	bool IsFull(); //是否满弹药
	bool IsEmpty(); //是否空弹药
	
	FORCEINLINE float GetZoomedFOV() const { return ZoomedFOV; }
	FORCEINLINE float GetZoomInterpSpeed() const { return ZoomInterpSpeed; }
	FORCEINLINE int32 GetAmmo() const { return Ammo; }
	FORCEINLINE int32 GetMagCapacity() const { return MagCapacity; }
	FORCEINLINE float GetDamage() const { return Damage; }
	FORCEINLINE float GetHeadShotDamage() const { return HeadShotDamage; }
	
	FORCEINLINE UWidgetComponent* GetPickupWidget() const { return PickupWidget; }
	FORCEINLINE USphereComponent* GetAreaSphere() const { return AreaSphere; }
	FORCEINLINE USkeletalMeshComponent* GetWeaponMesh() const { return WeaponMesh; }


};
