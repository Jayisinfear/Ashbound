#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GrapplePoint.generated.h"

class USphereComponent;
class UBillboardComponent;

/**
 * Phase 6 Stretch Actor: World grapple anchor scanned by UGrappleComponent.
 */
UCLASS()
class ASHBOUND_API AGrapplePoint : public AActor
{
	GENERATED_BODY()

public:
	AGrapplePoint();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grapple")
	FVector LandingOffset = FVector(0.0f, 0.0f, 95.0f);

	FVector GetLandingLocation() const { return GetActorLocation() + LandingOffset; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> AnchorSphere;
};
