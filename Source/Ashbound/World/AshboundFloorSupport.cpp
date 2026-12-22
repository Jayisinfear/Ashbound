#include "World/AshboundFloorSupport.h"
#include "Components/BoxComponent.h"

AAshboundFloorSupport::AAshboundFloorSupport()
{
	PrimaryActorTick.bCanEverTick = false;
	FloorCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("FloorCollision"));
	SetRootComponent(FloorCollision);
	FloorCollision->SetMobility(EComponentMobility::Static);
	FloorCollision->SetCollisionProfileName(TEXT("BlockAll"));
	FloorCollision->SetBoxExtent(FVector(100.0f, 100.0f, 25.0f));
}

void AAshboundFloorSupport::SetFloorExtent(const FVector& Extent)
{
	FloorCollision->SetBoxExtent(Extent);
}
