// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Blaster/BlasterTypes/CombatState.h"
#include "Blaster/BlasterTypes/Team.h"
#include "Blaster/BlasterTypes/TurningInPlace.h"
#include "Blaster/Interfaces/InteractWithCrosshairsInterface.h"
#include "Blaster/Weapon/Weapon.h"
#include "Components/TimelineComponent.h"
#include "GameFramework/Character.h"
#include "BlasterCharacter.generated.h"

class UAbilitySystemComponent;
class UBlasterAbilitySystemComponent;
class UBlasterAttributeSet;
class UGameplayEffect;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLeftGame);

UENUM(BlueprintType)
enum class EViewMode : uint8
{
	ThirdPerson  UMETA(DisplayName = "第三人称"),
	FirstPerson  UMETA(DisplayName = "第一人称")
};

UCLASS()
class BLASTER_API ABlasterCharacter : public ACharacter, public IInteractWithCrosshairsInterface, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	void InitHitCollisionBox();
	ABlasterCharacter();
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Destroyed() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PostInitializeComponents() override; //组件装配完成后的依赖注入
	void SpawnDefaultWeapon();
	virtual void OnRep_ReplicatedMovement() override;

	/** IAbilitySystemInterface：转发到 PlayerState 上持久持有的 ASC */
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	UBlasterAbilitySystemComponent* GetBlasterAbilitySystemComponent() const;
	UBlasterAttributeSet* GetBlasterAttributeSet() const;

	/** GAS：服务器在占有角色时初始化 ASC 的 ActorInfo */
	virtual void PossessedBy(class AController* NewController) override;
	/** GAS：客户端等 PlayerState 复制到达后初始化 ASC 的 ActorInfo */
	virtual void OnRep_PlayerState() override;

	/** AttributeSet 结算完 IncomingDamage 后的服务端统一回调（受击表现 / 唯一淘汰入口） */
	void HandleGASDamageResolved(AController* AttackerController, AActor* DamageCauser, float TotalDamage, float ShieldDamage, float HealthDamage, bool bShieldBroken, bool bLethal);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayHitReact();
	
	UPROPERTY()
	TMap<FName, class UBoxComponent*> HitCollisionBoxes;
	UPROPERTY(Replicated)
	bool bDisableGameplay = false; //玩家是否离开游戏回到主菜单
	
	bool bFinishedSwapping = false;
	
	void Elim(bool bPlayerLeftGame); //死亡消失
	UFUNCTION(NetMulticast, Reliable)
	void MulticastElim(bool bPlayerLeftGame);
	
	UFUNCTION(NetMulticast, Reliable)
	void MulticastGainedTheLead();
	UFUNCTION(NetMulticast, Reliable)
	void MulticastLostTheLead();
	
						/*  Montage  */
	void PlayFireMontage(bool bAiming);
	void PlayHitReactMontage();
	void PlayElimMontage();
	void PlayReloadMontage(); //换弹
	void PlayThrowGrenadeMontage();  //扔手榴弹
	void PlaySwapMontage(); //切换武器
	
						/*  HUD  */
	void UpdateHUDHealth();
	void UpdateHUDShield();
	void UpdateHUDAmmo();
	UFUNCTION(BlueprintImplementableEvent)
	void ShowSniperScopeWidget(bool bShowScope);
	
						/*  Exit  */
	FOnLeftGame OnLeftGame; //离开游戏委托（退出时触发一系列事件）
	UFUNCTION(Server, Reliable)
	void ServerLeaveGame();  //退出时要告知服务器（）

	void SetTeamColor(ETeam Team);
	
					/*  EnhancedInput  */
	UPROPERTY(EditAnywhere, Category = Input)
	UInputMappingContext* BlasterMappingContext;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* MoveAction;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* LookAction;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* JumpAction;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* EPressedAction;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* CrouchAction;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* AimAction;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* FireAction;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* ReloadAction;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* ThrowGrenadeAction;
	UPROPERTY(EditAnywhere, Category = Input)
	UInputAction* ViewToggleAction;
	void Move(const struct FInputActionValue& Value);
	void Look(const struct FInputActionValue& Value);
	void JumpPressed(const struct FInputActionValue& Value);
	void JumpReleased(const struct FInputActionValue& Value);
	void EquipButtonPressed();
	void CrouchButtonPressed();
	void AimButtonPressed();
	void AimButtonReleased();
	void FireButtonPressed();
	void FireButtonReleased();
	void ReloadButtonPressed();
	void GrenadeButtonPressed();
	void ViewTogglePressed();
	void SwitchViewMode(EViewMode NewMode);

	
	
protected:
	virtual void BeginPlay() override;
	void PollInit();  //初始化
	void InitAbilityActorInfo(); //GAS：把 ASC 的 Owner/Avatar 指向 PlayerState / 本角色
	void InitializeDefaultAttributes(); //GAS：服务端按出生配置初始化血盾属性
	void OnPlayerStateInitialized();
	void SetSpawnPoint(); //设置队伍出生点
	UFUNCTION()
	void ReceiveDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, class AController* InstigatorController, AActor* DamageCauser);
	
	void RotateInPlace(float DeltaTime);
	void AimOffset(float DeltaTime);
	void CalculateAO_Pitch();
	void SimProxiesTurn();
						/*  Elim  */
	void DropOrDestroyWeapons();
	void DropOrDestroyWeapon(AWeapon* Weapon); //判断是否是初始武器（需要销毁）
	
	/**
	* Hit boxes used for server-side rewind
	*/
	UPROPERTY(EditAnywhere)
	class UBoxComponent* head;
	UPROPERTY(EditAnywhere)
	UBoxComponent* pelvis;
	UPROPERTY(EditAnywhere)
	UBoxComponent* spine_02;
	UPROPERTY(EditAnywhere)
	UBoxComponent* spine_03;
	UPROPERTY(EditAnywhere)
	UBoxComponent* upperarm_l;
	UPROPERTY(EditAnywhere)
	UBoxComponent* upperarm_r;
	UPROPERTY(EditAnywhere)
	UBoxComponent* lowerarm_l;
	UPROPERTY(EditAnywhere)
	UBoxComponent* lowerarm_r;
	UPROPERTY(EditAnywhere)
	UBoxComponent* hand_l;
	UPROPERTY(EditAnywhere)
	UBoxComponent* hand_r;
	UPROPERTY(EditAnywhere)
	UBoxComponent* backpack;
	UPROPERTY(EditAnywhere)
	UBoxComponent* blanket;
	UPROPERTY(EditAnywhere)
	UBoxComponent* thigh_l;
	UPROPERTY(EditAnywhere)
	UBoxComponent* thigh_r;
	UPROPERTY(EditAnywhere)
	UBoxComponent* calf_l;
	UPROPERTY(EditAnywhere)
	UBoxComponent* calf_r;
	UPROPERTY(EditAnywhere)
	UBoxComponent* foot_l;
	UPROPERTY(EditAnywhere)
	UBoxComponent* foot_r;

private:
	UPROPERTY()
	class ABlasterGameMode* BlasterGameMode;
	UPROPERTY()
	class ABlasterPlayerState* BlasterPlayerState;
	UPROPERTY()
	class ABlasterPlayerController* BlasterPlayerController;	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
	class UWidgetComponent* OverheadWidget; //显示角色的NetRole
	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* AttachedGrenade;
	
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0.0", ClampMax = "50.0"))
	float firstViewArmLength = 10.f; //第一人称视角时的摄像机臂长，相机沿头部前方偏移的距离
	FTransform SavedBoomTransform; //切换视角前保存的 CameraBoom 相对变换
	
					/*  Components */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
	class UCombatComponent* Combat;
	UPROPERTY(VisibleAnywhere)
	class UBuffComponent* Buff;
	UPROPERTY(VisibleAnywhere)
	class ULagCompensationComponent* LagCompensation;
	// Crown mesh shown over leader's head
	UPROPERTY(EditAnywhere)
	class UStaticMesh* CrownMesh;
	UPROPERTY(VisibleAnywhere)
	class UStaticMeshComponent* CrownMeshComponent;

	// Crown attach settings: only socket name (position adjusted in skeleton/socket editor)
	UPROPERTY(EditAnywhere, Category = "Crown")
	FName CrownSocketName = FName(TEXT("head"));

	UPROPERTY(EditAnywhere)
	float CameraThreshold = 200.f;
	
	bool bLeftGame = false; //是否离开游戏

	EViewMode CurrentViewMode = EViewMode::ThirdPerson;

	/** 出生配置基线（保留原字段名以兼容蓝图默认值覆盖，权威运行时数值归 UBlasterAttributeSet） */
	UPROPERTY(EditAnywhere, Category = "Player Stats")
	float MaxHealth = 100.f;
	UPROPERTY(EditAnywhere, Category = "Player Stats")
	float MaxShield = 100.f;
	UPROPERTY(EditAnywhere, Category = "Player Stats")
	float Shield = 0.f;

	/** 可选：蓝图配置的出生血盾初始化 GE；未配置时自动使用 C++ 默认 UGE_BlasterVitalInit */
	UPROPERTY(EditDefaultsOnly, Category = "GAS|Attributes")
	TSubclassOf<UGameplayEffect> DefaultVitalAttributesEffect;

	bool bAbilityActorInfoInitialized = false;
	bool bVitalAttributesInitialized = false;
	bool bEliminationClaimed = false;
	
						/*  Elim  */
	bool bElimmed = false;
	FTimerHandle ElimTimer;
	UPROPERTY(EditDefaultsOnly)
	float ElimDelay = 3.f;
	void ElimTimerFinished();
	/*  Dissolve  */
	UPROPERTY(VisibleAnywhere)
	UTimelineComponent* DissolveTimeline;
	FOnTimelineFloat DissolveTrack;
	UPROPERTY(EditAnywhere)
	UCurveFloat* DissolveCurve;
	UPROPERTY(VisibleAnywhere, Category = Elim)
	UMaterialInstanceDynamic* DynamicDissolveMaterialInstance;// Dynamic instance that we can change at runtime
	UPROPERTY(EditAnywhere, Category = Elim)
	UMaterialInstance* DissolveMaterialInstance;// Material instance set on the Blueprint, used with the dynamic material instance
	UFUNCTION()
	void UpdateDissolveMaterial(float DissolveValue);
	void StartDissolve();
	/*  ElimBot  */
	UPROPERTY(EditAnywhere)
	UParticleSystem* ElimBotEffect;
	UPROPERTY(VisibleAnywhere)
	UParticleSystemComponent* ElimBotComponent;
	UPROPERTY(EditAnywhere)
	class USoundCue* ElimBotSound;
	
				/*  Weapon  */
	UPROPERTY(ReplicatedUsing = OnRep_OverlappingWeapon)
	class AWeapon* OverlappingWeapon;
	UFUNCTION()
	void OnRep_OverlappingWeapon(AWeapon* LastWeapon) const; //变量被复制到客户端时，客户端调用（服务器不会调用）
	
	UPROPERTY(EditAnywhere)
	TSubclassOf<AWeapon> DefaultWeaponClass;
	
	UFUNCTION(Server, Reliable)
	void ServerEquipButtonPressed();

	//Look
	UPROPERTY(VisibleAnywhere, Category = Camera)
	class USpringArmComponent* CameraBoom;
	UPROPERTY(VisibleAnywhere, Category = Camera)
	class UCameraComponent* FollowCamera;
	void HideCameraIfCharacterClose() const; //背后靠墙时隐藏角色
	//AimOffset
	float AO_Yaw;
	float InterpAO_Yaw;
	float AO_Pitch;
	FRotator StartingAimRotation;
	
	//客户端转身设置
	bool bRotateRootBone;
	float TurnThreshold = 0.5f;
	FRotator ProxyRotationLastFrame;
	FRotator ProxyRotation;
	float ProxyYaw;
	float TimeSinceLastMovementReplication;
	//原地转身
	ETurningInPlace TurningInPlace;
	void TurnInPlace(float DeltaTime);
	
						/*  Anim Montage  */
	UPROPERTY(EditAnywhere, Category = Combat)
	class UAnimMontage* FireWeaponMontage;
	UPROPERTY(EditAnywhere, Category = Combat)
	UAnimMontage* ReloadMontage;
	UPROPERTY(EditAnywhere, Category = Combat)
	UAnimMontage* HitReactMontage;
	UPROPERTY(EditAnywhere, Category = Combat)
	UAnimMontage* ElimMontage;
	UPROPERTY(EditAnywhere, Category = Combat)
	UAnimMontage* ThrowGrenadeMontage;
	UPROPERTY(EditAnywhere, Category = Combat)
	UAnimMontage* SwapMontage;
	

	//团队颜色设置
	UPROPERTY(EditAnywhere, Category = Elim)
	UMaterialInstance* RedDissolveMatInst;
	UPROPERTY(EditAnywhere, Category = Elim)
	UMaterialInstance* RedMaterial;
	UPROPERTY(EditAnywhere, Category = Elim)
	UMaterialInstance* BlueDissolveMatInst;
	UPROPERTY(EditAnywhere, Category = Elim)
	UMaterialInstance* BlueMaterial;
	UPROPERTY(EditAnywhere, Category = Elim)
	UMaterialInstance* OriginalMaterial;

	
public:
	void SetOverlappingWeapon(AWeapon* Weapon); //设置拾取武器UI
	AWeapon* GetEquippedWeapon() const; //返回战斗组件正在装备的武器
	
	FORCEINLINE float GetAO_Yaw() const { return AO_Yaw; }
	FORCEINLINE float GetAO_Pitch() const { return AO_Pitch; }
	FORCEINLINE ETurningInPlace GetTurningInPlace() const { return TurningInPlace; }
	
	ETeam GetTeam();
	FVector GetHitTarget() const;
	ECombatState GetCombatState() const;
	FORCEINLINE UCameraComponent* GetFollowCamera() const { return FollowCamera; }
	FORCEINLINE UCombatComponent* GetCombat() const { return Combat; }
	FORCEINLINE UBuffComponent* GetBuff() const { return Buff; }
	FORCEINLINE ULagCompensationComponent* GetLagCompensation() const { return LagCompensation; }
	FORCEINLINE UAnimMontage* GetReloadMontage() const { return ReloadMontage; }
	FORCEINLINE UStaticMeshComponent* GetAttachedGrenade() const { return AttachedGrenade; }
	
	FORCEINLINE EViewMode GetViewMode() const { return CurrentViewMode; }
	
	float CalculateSpeed() const;
	float GetHealth() const;
	void SetHealth(float Amount);
	float GetMaxHealth() const;
	float GetShield() const;
	void SetShield(float Amount);
	float GetMaxShield() const;
	
	bool IsWeaponEquipped();
	bool IsAiming();
	bool IsLocallyReloading(); //是否在本地换弹
	FORCEINLINE bool IsElimmed() const { return bElimmed; }
	FORCEINLINE bool ShouldRotateRootBone() const { return bRotateRootBone; }
	FORCEINLINE bool GetDisableGameplay() const { return bDisableGameplay; }
	
	FORCEINLINE bool IsHoldingTheFlag() const;
	void SetHoldingTheFlag(bool bHolding);
};
