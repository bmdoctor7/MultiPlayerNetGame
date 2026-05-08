// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Casing.generated.h"

UCLASS()
class BLASTER_API ACasing : public AActor
{
	GENERATED_BODY()
	
public:	
	ACasing();
	virtual void Tick(float DeltaTime) override;
	
protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	virtual void OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	
private:	
	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* CasingMesh;

	// Whether the casing has already played its impact sound / been processed on first hit
	bool bHasPlayedSound;
	
	UPROPERTY(EditAnywhere)
	float ShellEjectionImpulse; //飞出去力度
	UPROPERTY(EditAnywhere)
	class USoundCue* ShellSound;

};
