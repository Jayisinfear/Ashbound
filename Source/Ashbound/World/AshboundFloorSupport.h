#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshboundFloorSupport.generated.h"

class UBoxComponent;

/** Simple collision support for a map's walkable floor. */
UCLASS()
class ASHBOUND_API AAshboundFloorSupport : public AActor
{
	GENERATED_BODY()

public:
	AAshboundFloorSupport();
	void SetFloorExtent(const FVector& Extent);

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> FloorCollision;
};
