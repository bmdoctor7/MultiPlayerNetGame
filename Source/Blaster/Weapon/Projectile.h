#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Projectile.generated.h"

UCLASS()
class BLASTER_API AProjectile : public AActor
{
	GENERATED_BODY()
	
public:	
	AProjectile();
	virtual void Destroyed() override;
	virtual void Tick(float DeltaTime) override;
	bool bUseServerSideRewind = false;
	
	UPROPERTY(EditAnywhere)
	float InitialSpeed = 15000;
	// Only set follow for Grenades and Rockets
	UPROPERTY(EditAnywhere)
	float Damage = 20.f;
	UPROPERTY(EditAnywhere)
	float HeadShotDamage = 40.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Damage")
	float MinimumDamage = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Damage", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float DamageFalloff = 1.f; //范围伤害衰减程度

	FVector_NetQuantize TraceStart;
	FVector_NetQuantize100 InitialVelocity;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	virtual void OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	void ExplodeDamage(); //爆炸范围伤害
	void StartDestroyTimer();
	void DestroyTimerFinished();
	
	UPROPERTY(EditAnywhere)
	class UBoxComponent* CollisionBox;
	UPROPERTY(VisibleAnywhere)
	class UProjectileMovementComponent* ProjectileMovementComponent; //UE自带发射物组件，可自动处理多人同步

	
	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* ProjectileMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Damage", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float DamageInnerRadius = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Damage", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float ExplosionRadius = 500.f; //爆炸最大范围
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Debug")
	bool bDrawDebugExplosionSphere = false;  //爆炸范围调试显示
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Debug", meta = (EditCondition = "bDrawDebugExplosionSphere", ClampMin = "0.0", UIMin = "0.0"))
	float DebugSphereLifeTime = 1.f;
	
	UPROPERTY(EditAnywhere)
	class UParticleSystem* ImpactParticles;  //击中特效
	UPROPERTY(EditAnywhere)
	class USoundCue* ImpactSound;  //击中音效
    	
	UPROPERTY(EditAnywhere)
	class UNiagaraSystem* TrailSystem; //发射物尾迹（火箭，榴弹）
	UPROPERTY()
	class UNiagaraComponent* TrailSystemComponent;
	void SpawnTrailSystem();
	
private:	
	UPROPERTY(EditAnywhere)
	UParticleSystem* Tracer; //子弹轨迹特效（突击步枪子弹，狙击枪子弹等）
	UPROPERTY()
	class UParticleSystemComponent* TracerComponent;

	FTimerHandle DestroyTimer;
	UPROPERTY(EditAnywhere)
	float DestroyTime = 3.f;
};
