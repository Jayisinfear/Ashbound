#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshboundShurikenProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

/**
 * Visible spinning Loaded Shuriken projectile with subtle target homing and steel-spark impact.
 */
UCLASS()
class ASHBOUND_API AAshboundShurikenProjectile : public AActor
{
	GENERATED_BODY()

public:
	AAshboundShurikenProjectile();

	void InitProjectile(AActor* InOwnerActor, AActor* InHomingTarget, float InDamage = 12.0f, float InPostureDamage = 18.0f);

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> CollisionSphere;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BladeMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProjectileMovementComponent> ProjectileMove;

	TWeakObjectPtr<AActor> InstigatorActor;
	float HealthDamage = 12.0f;
	float PostureDamage = 18.0f;
	bool bInitialized = false;
	bool bHasImpacted = false;

	void BindCollisionDelegates();
	bool ShouldIgnoreActor(const AActor* OtherActor) const;

	UFUNCTION()
	void OnSphereHit(
		UPrimitiveComponent* HitComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		FVector NormalImpulse,
		const FHitResult& Hit);

	UFUNCTION()
	void OnSphereOverlap(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	void HandleImpact(AActor* HitActor, const FVector& ImpactPoint);
};
