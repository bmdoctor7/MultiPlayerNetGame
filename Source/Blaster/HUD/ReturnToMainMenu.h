#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ReturnToMainMenu.generated.h"


UCLASS()
class BLASTER_API UReturnToMainMenu : public UUserWidget
{
	GENERATED_BODY()
public:
	void MenuSetup();  //打开菜单
	void MenuTearDown();  //关闭菜单

protected:
	virtual bool Initialize() override;

	UFUNCTION()
	void OnDestroySession(bool bWasSuccessful);
	UFUNCTION()
	void OnPlayerLeftGame();

private:
	UPROPERTY()
	class UMultiPlayerSessionSubsystem* MultiplayerSessionsSubsystem;
	UPROPERTY()
	class APlayerController* PlayerController;
	
	UPROPERTY(meta = (BindWidget))
	class UButton* ReturnButton;
	UFUNCTION()
	void ReturnButtonClicked();

};
