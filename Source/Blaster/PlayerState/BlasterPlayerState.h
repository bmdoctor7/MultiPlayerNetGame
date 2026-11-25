#pragma once

#include "CoreMinimal.h"
#include "Blaster/BlasterTypes/Team.h"
#include "AbilitySystemInterface.h"
#include "Blaster/AbilitySystem/BlasterAbilitySystemComponent.h"
#include "Blaster/AbilitySystem/BlasterAttributeSet.h"
#include "GameFramework/PlayerState.h"
#include "BlasterPlayerState.generated.h"


UCLASS()
class BLASTER_API ABlasterPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()
public:
	ABlasterPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray< FLifetimeProperty >& OutLifetimeProps) const override;

	/** IAbilitySystemInterface：ASC 挂在 PlayerState 上，Character 通过它拿到 GAS 组件 */
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	FORCEINLINE UBlasterAbilitySystemComponent* GetBlasterAbilitySystemComponent() const { return AbilitySystemComponent; }
	FORCEINLINE UBlasterAttributeSet* GetAttributeSet() const { return AttributeSet; }
	virtual void OnRep_Score() override;
	UFUNCTION()
	virtual void OnRep_Defeats();
	
	void AddToScore(float ScoreAmount);
	void AddToDefeats(int32 DefeatsAmount);
	
private:
	UPROPERTY(ReplicatedUsing = OnRep_Defeats)
	int32 Defeats = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Team)
	ETeam Team = ETeam::ET_NoTeam;
	UFUNCTION()
	void OnRep_Team(); //每次改变阵营时要服务器同步

public:
	FORCEINLINE ETeam GetTeam() const { return Team; }
	void SetTeam(ETeam TeamToSet);

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

private:
	void EnsureAttributeSetRegistered();
	void PushScoreToHUD();
	void PushDefeatsToHUD();

	/** GAS：ASC 挂在 PlayerState 上，Character 复活重建时属性和 GE 都保得住 */
	UPROPERTY(VisibleAnywhere, Category = "GAS")
	UBlasterAbilitySystemComponent* AbilitySystemComponent;

	UPROPERTY()
	UBlasterAttributeSet* AttributeSet;
};
