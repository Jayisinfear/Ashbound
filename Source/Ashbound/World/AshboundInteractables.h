#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshboundInteractables.generated.h"

class USphereComponent;
class UBoxComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class AAshboundCharacter;

/** Ringable Sanctuary Bell: [E] tolls bell, swing animation, chime SFX, camera shake, posture buff & Ash. */
UCLASS()
class ASHBOUND_API AAshboundInteractiveBell : public AActor
{
	GENERATED_BODY()

public:
	AAshboundInteractiveBell();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Bell")
	FName BellId;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Bell")
	FText BellDisplayName;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Bell")
	int32 FirstTollAsh = 250;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Bell")
	float InteractionRadius = 340.0f;

	UFUNCTION(BlueprintPure, Category = "Bell")
	bool IsRung() const { return bHasBeenRung; }

	UFUNCTION(BlueprintPure, Category = "Bell")
	bool CanInteract(const AActor* PlayerActor) const;

	UFUNCTION(BlueprintCallable, Category = "Bell")
	void TollBell(AAshboundCharacter* PlayerChar);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BellMesh;

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> InteractSphere;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> BellGlow;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> EmberVFX;

	bool bHasBeenRung = false;
	bool bPersistenceStateReady = false;
	float SwingTimer = 0.0f;
	float SwingDuration = 2.8f;
	FRotator BaseBellRot = FRotator::ZeroRotator;
	float CooldownTimer = 0.0f;
};

/** Lightable Signal Brazier: [E] ignites persistent flame vent, light, chime & +150 Ash. */
UCLASS()
class ASHBOUND_API AAshboundSignalBrazier : public AActor
{
	GENERATED_BODY()

public:
	AAshboundSignalBrazier();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Brazier")
	FName BrazierId;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Brazier")
	FText BrazierDisplayName;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Brazier")
	int32 IgniteAsh = 150;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Brazier")
	float InteractionRadius = 290.0f;

	UFUNCTION(BlueprintPure, Category = "Brazier")
	bool IsLit() const { return bIsLit; }

	UFUNCTION(BlueprintPure, Category = "Brazier")
	bool CanInteract(const AActor* PlayerActor) const;

	UFUNCTION(BlueprintCallable, Category = "Brazier")
	void Ignite(AAshboundCharacter* PlayerChar);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BrazierMesh;

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> InteractSphere;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> FlameLight;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UNiagaraComponent> FlameVFXComp;

	bool bIsLit = false;
	bool bPersistenceStateReady = false;
	float FlickerClock = 0.0f;
	void ApplyLitVisuals(bool bLit);
};

/** Breakable barrel, crate stack, grain sacks, or hay bale: shatters on sword hit OR horse gallop! */
UCLASS()
class ASHBOUND_API AAshboundBreakableProp : public AActor
{
	GENERATED_BODY()

public:
	AAshboundBreakableProp();
	virtual void BeginPlay() override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Breakable")
	int32 AshDrop = 20;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Breakable")
	FName PropKind = TEXT("Crate");

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PropMesh;

	UFUNCTION(BlueprintPure, Category = "Breakable")
	bool IsBroken() const { return bBroken; }

	UFUNCTION(BlueprintCallable, Category = "Breakable")
	void Shatter(AActor* Breaker, const FVector& ImpactDir = FVector::ForwardVector);

	UFUNCTION(BlueprintCallable, Category = "Breakable")
	void RestoreProp();

private:
	bool bBroken = false;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> DustVFX;
};

/** Torrent Spirit Spring: glowing emerald wind updraft launching horse or player sky-high with zero fall damage! */
UCLASS()
class ASHBOUND_API AAshboundSpiritSpring : public AActor
{
	GENERATED_BODY()

public:
	AAshboundSpiritSpring();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "SpiritSpring")
	float LaunchVelocityZ = 1900.0f;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "SpiritSpring")
	float SpringRadius = 310.0f;

	UFUNCTION(BlueprintPure, Category = "SpiritSpring")
	bool IsActorInside(const AActor* Actor) const;

	UFUNCTION(BlueprintCallable, Category = "SpiritSpring")
	bool TryLaunchActor(AActor* Actor);

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> TriggerSphere;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> RingMesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> SpringLight;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UNiagaraComponent> WindVFX;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> LaunchVFX;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> RingMaterial;

	float PulseClock = 0.0f;
	double LastLaunchWorldTime = -10.0;
};

/** Interactive carved stone tablet showing world lore banner + first-read Ash reward. */
UCLASS()
class ASHBOUND_API AAshboundLoreStone : public AActor
{
	GENERATED_BODY()

public:
	AAshboundLoreStone();
	virtual void BeginPlay() override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Lore")
	FName LoreId;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Lore")
	FText Title;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Lore")
	FText LoreBody;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Lore")
	int32 FirstReadAsh = 75;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Lore")
	float InteractionRadius = 260.0f;

	UFUNCTION(BlueprintPure, Category = "Lore")
	bool CanInteract(const AActor* PlayerActor) const;

	UFUNCTION(BlueprintCallable, Category = "Lore")
	void ReadLore(AAshboundCharacter* PlayerChar);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> TabletMesh;

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> InteractSphere;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> RuneLight;

	bool bReadOnce = false;
};
