#include "Projectile.h"

#include "NiagaraFunctionLibrary.h"
#include "Blaster/Blaster.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Components/BoxComponent.h"
#include "Sound/SoundCue.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Pawn.h"

AProjectile::AProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true; //客户端能看到子弹

	CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
	SetRootComponent(CollisionBox);
	CollisionBox->SetCollisionObjectType(ECollisionChannel::ECC_WorldDynamic);
	CollisionBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CollisionBox->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Ignore);
	CollisionBox->SetCollisionResponseToChannel(ECollisionChannel::ECC_Visibility, ECollisionResponse::ECR_Block);
	CollisionBox->SetCollisionResponseToChannel(ECollisionChannel::ECC_WorldStatic, ECollisionResponse::ECR_Block);
	CollisionBox->SetCollisionResponseToChannel(ECC_SkeletalMesh, ECollisionResponse::ECR_Block);
}

void AProjectile::BeginPlay()
{
	Super::BeginPlay();

	//忽略角色自身
	/*if (CollisionBox)
	{
		CollisionBox->IgnoreActorWhenMoving(GetOwner(), true);
	}*/
	
	if (Tracer)
	{
		TracerComponent = UGameplayStatics::SpawnEmitterAttached(
			Tracer,
			CollisionBox,
			FName(),
			GetActorLocation(),
			GetActorRotation(),
			EAttachLocation::KeepWorldPosition
		);
	}
	
	if (HasAuthority())
	{
		CollisionBox->OnComponentHit.AddDynamic(this, &AProjectile::OnHit);
	}
}

void AProjectile::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}
void AProjectile::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	Destroy();
}
void AProjectile::Destroyed()
{
	Super::Destroyed();

	if (ImpactParticles)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), ImpactParticles, GetActorTransform());
	}
	if (ImpactSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, GetActorLocation());
	}
}

void AProjectile::SpawnTrailSystem()
{
	if (TrailSystem)
	{
		TrailSystemComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
			TrailSystem,
			GetRootComponent(),
			FName(),
			GetActorLocation(),
			GetActorRotation(),
			EAttachLocation::KeepWorldPosition,
			false
		);
	}
}

void AProjectile::ExplodeDamage()
{
	APawn* FiringPawn = GetInstigator();
	if (FiringPawn && HasAuthority())
	{
		AController* FiringController = FiringPawn->GetController();
		if (FiringController)
		{
			const float ClampedInnerRadius = FMath::Clamp(DamageInnerRadius, 0.f, ExplosionRadius);
			const float ClampedOuterRadius = FMath::Max(ExplosionRadius, 0.f);
			const float ClampedMinimumDamage = FMath::Clamp(MinimumDamage, 0.f, Damage);

			if (bDrawDebugExplosionSphere)
			{
				// Outer radius (orange)
				DrawDebugSphere(GetWorld(), GetActorLocation(), ClampedOuterRadius, 36, FColor::Orange, false, DebugSphereLifeTime, 0, 6.f);
				// Inner radius (red) - only draw if > 0
				if (ClampedInnerRadius > KINDA_SMALL_NUMBER)
				{
					DrawDebugSphere(GetWorld(), GetActorLocation(), ClampedInnerRadius, 36, FColor::Red, false, DebugSphereLifeTime, 0, 4.f);
				}
			}

			UGameplayStatics::ApplyRadialDamageWithFalloff(
				this, // World context object
				Damage, // BaseDamage
				ClampedMinimumDamage, // MinimumDamage
				GetActorLocation(), // Origin
				ClampedInnerRadius, // DamageInnerRadius
				ClampedOuterRadius, // DamageOuterRadius
				DamageFalloff, // DamageFalloff
				UDamageType::StaticClass(), // DamageTypeClass
				TArray<AActor*>(), // IgnoreActors
				this, // DamageCauser
				FiringController // InstigatorController
			);

			// Debug: enumerate pawns in the world and log computed damage based on distance
			/*TArray<AActor*> AllPawns;
			UGameplayStatics::GetAllActorsOfClass(GetWorld(), APawn::StaticClass(), AllPawns);
			for (AActor* Actor : AllPawns)
			{
				if (!Actor) continue;
				const float Dist = FVector::Dist(Actor->GetActorLocation(), GetActorLocation());
				if (Dist > ClampedOuterRadius) continue;
				float ExpectedDamage = 0.f;
				if (Dist <= ClampedInnerRadius)
				{
					ExpectedDamage = Damage;
				}
				else
				{
					const float Range = FMath::Max(ClampedOuterRadius - ClampedInnerRadius, KINDA_SMALL_NUMBER);
					const float Factor = (Dist - ClampedInnerRadius) / Range; // 0..1
					const float Interp = FMath::Pow(Factor, DamageFalloff);
					ExpectedDamage = FMath::Lerp(Damage, ClampedMinimumDamage, Interp);
				}
				UE_LOG(LogTemp, Log, TEXT("ExplodeDamage Debug: Actor=%s Dist=%.1f Inner=%.1f Outer=%.1f ExpectedDamage=%.2f"), *Actor->GetName(), Dist, ClampedInnerRadius, ClampedOuterRadius, ExpectedDamage);
			}*/
		}
	}
}

void AProjectile::StartDestroyTimer()
{
	GetWorldTimerManager().SetTimer(
		DestroyTimer,
		this,
		&AProjectile::DestroyTimerFinished,
		DestroyTime
	);
}
void AProjectile::DestroyTimerFinished()
{
	Destroy();
}
