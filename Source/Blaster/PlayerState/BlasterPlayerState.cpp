#include "BlasterPlayerState.h"

#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/PlayerController/BlasterPlayerController.h"
#include "Net/UnrealNetwork.h"

ABlasterPlayerState::ABlasterPlayerState()
{
	// PlayerState 承载 GAS 属性与 GE，需提高网络更新频率（默认 APlayerState 仅 ~1Hz）
	SetNetUpdateFrequency(100.f);
	SetMinNetUpdateFrequency(33.f);

	// Mixed：自己客户端拿完整 GE 信息（预测 + UI），其他客户端只拿最小信息
	AbilitySystemComponent = CreateDefaultSubobject<UBlasterAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet = CreateDefaultSubobject<UBlasterAttributeSet>(TEXT("AttributeSet"));
}

void ABlasterPlayerState::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	EnsureAttributeSetRegistered();
}

void ABlasterPlayerState::BeginPlay()
{
	Super::BeginPlay();
	EnsureAttributeSetRegistered();
}

void ABlasterPlayerState::EnsureAttributeSetRegistered()
{
	// 5.6 的 ASC 不再自动把 Owner 身上的 AttributeSet 当成自己的（OnRegister 里那段扫描已经没了）。
	// 不显式登记的话 GetSet<T>() 返回 null，GE 会报找不到属性。
	if (AbilitySystemComponent && AttributeSet)
	{
		AbilitySystemComponent->AddAttributeSetSubobject(AttributeSet);
	}
}

UAbilitySystemComponent* ABlasterPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ABlasterPlayerState::GetLifetimeReplicatedProps(TArray< FLifetimeProperty >& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ABlasterPlayerState, Defeats);
	//DOREPLIFETIME(ABlasterPlayerState, Team);
}

void ABlasterPlayerState::PushScoreToHUD()
{
	if (ABlasterPlayerController* BlasterPC = Cast<ABlasterPlayerController>(GetPlayerController()))
	{
		BlasterPC->SetHUDScore(GetScore());
	}
}

void ABlasterPlayerState::PushDefeatsToHUD()
{
	if (ABlasterPlayerController* BlasterPC = Cast<ABlasterPlayerController>(GetPlayerController()))
	{
		BlasterPC->SetHUDDefeats(Defeats);
	}
}

void ABlasterPlayerState::AddToScore(float ScoreAmount)
{
	SetScore(GetScore() + ScoreAmount);
	PushScoreToHUD();
}

void ABlasterPlayerState::AddToDefeats(int32 DefeatsAmount)
{
	Defeats += DefeatsAmount;
	PushDefeatsToHUD();
}

void ABlasterPlayerState::OnRep_Score()
{
	Super::OnRep_Score();
	PushScoreToHUD();
}

void ABlasterPlayerState::OnRep_Defeats()
{
	PushDefeatsToHUD();
}

void ABlasterPlayerState::SetTeam(ETeam TeamToSet)
{
	Team = TeamToSet;

	ABlasterCharacter* BCharacter = Cast <ABlasterCharacter>(GetPawn());
	if (BCharacter)
	{
		BCharacter->SetTeamColor(Team);
	}
}

void ABlasterPlayerState::OnRep_Team()
{
	ABlasterCharacter* BCharacter = Cast <ABlasterCharacter>(GetPawn());
	if (BCharacter)
	{
		BCharacter->SetTeamColor(Team);
	}
}