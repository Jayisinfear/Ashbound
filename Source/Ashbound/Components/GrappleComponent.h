#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "GrappleComponent.generated.h"

class AGrapplePoint;
class ACharacter;

/**
 * Phase 6 Stretch Component: Scans visible AGrapplePoint actors and zips the shinobi across an arc.
 */
UCLASS(ClassGroup = (Ashbound), meta = (BlueprintSpawnableComponent))
class ASHBOUND_API UGrappleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGrappleComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grapple")
	float MaxGrappleRange = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grapple")
	float GrappleDurationSec = 0.45f;

	UFUNCTION(BlueprintCallable, Category = "Grapple")
	AGrapplePoint* FindBestGrapplePoint() const;

	UFUNCTION(BlueprintCallable, Category = "Grapple")
	bool TryStartGrapple();

	UFUNCTION(BlueprintPure, Category = "Grapple")
	bool IsGrappling() const { return bIsGrappling; }

private:
	bool bIsGrappling = false;
	float GrappleElapsed = 0.0f;
	FVector GrappleStartLoc = FVector::ZeroVector;
	FVector GrappleEndLoc = FVector::ZeroVector;
	TWeakObjectPtr<AGrapplePoint> ActiveTarget;
	EMovementMode PreviousMovementMode = MOVE_Walking;

	void EndGrapple(ACharacter* Char);
};
