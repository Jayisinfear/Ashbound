#include "World/GrapplePoint.h"
#include "Components/SphereComponent.h"

AGrapplePoint::AGrapplePoint()
{
	PrimaryActorTick.bCanEverTick = false;
	AnchorSphere = CreateDefaultSubobject<USphereComponent>(TEXT("AnchorSphere"));
	AnchorSphere->InitSphereRadius(32.0f);
	AnchorSphere->SetCollisionProfileName(TEXT("NoCollision"));
	RootComponent = AnchorSphere;
}
