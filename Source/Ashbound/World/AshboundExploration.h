#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshboundExploration.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UBoxComponent;
class UPointLightComponent;

UCLASS()
class ASHBOUND_API AAshboundMapPin : public AActor
{
	GENERATED_BODY()
public:
	AAshboundMapPin();
	virtual void Tick(float DeltaSeconds) override;
	FText PinName;
private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY() TObjectPtr<UPointLightComponent> BeaconLight;
	float Phase = 0.f;
};

UCLASS()
class ASHBOUND_API AAshboundMapLandmark : public AActor
{
	GENERATED_BODY()
public:
	AAshboundMapLandmark();
	UPROPERTY(EditInstanceOnly, Category="Map") FText DisplayName;
	UPROPERTY(EditInstanceOnly, Category="Map") FName SiteType;
	UPROPERTY(EditInstanceOnly, Category="Map") FName GuardianId;
	UPROPERTY(EditInstanceOnly, Category="Map") FName GraceId;
};

UCLASS()
class ASHBOUND_API AAshboundWorldBoundary : public AActor
{
	GENERATED_BODY()
public:
	AAshboundWorldBoundary();
private:
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Walls;
};

/** Harmless ambient wildlife that follows a small ground-checked path. */
UCLASS()
class ASHBOUND_API AAshboundWildlife : public AActor
{
	GENERATED_BODY()
public:
	AAshboundWildlife();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY(EditInstanceOnly, Category="Wildlife") bool bMoth = false;
	UPROPERTY(EditInstanceOnly, Category="Wildlife", meta=(ClampMin="100")) float RoamRadius = 600.f;
private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> WalkMeshes;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> IdlePose;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> GrazingPose;
	FVector Home = FVector::ZeroVector;
	float Clock = 0.f;
	float ProbeTimer = 0.f;
	float GroundZ = 0.f;
	float GaitTimer = 0.f;
	float RestBlend = 0.f;
	int32 GaitFrame = 0;
};
