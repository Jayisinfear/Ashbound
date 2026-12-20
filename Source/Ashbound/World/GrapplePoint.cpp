#include "World/GrapplePoint.h"
#include "World/AshboundWorldSubsystem.h"
#include "Components/SphereComponent.h"

AGrapplePoint::AGrapplePoint()
{
	PrimaryActorTick.bCanEverTick = false;
	AnchorSphere = CreateDefaultSubobject<USphereComponent>(TEXT("AnchorSphere"));
	AnchorSphere->InitSphereRadius(32.0f);
	AnchorSphere->SetCollisionProfileName(TEXT("NoCollision"));
	RootComponent = AnchorSphere;
}

void AGrapplePoint::BeginPlay()
{
	Super::BeginPlay();
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->RegisterGrapplePoint(this);
	}
}

void AGrapplePoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->UnregisterGrapplePoint(this);
	}
	Super::EndPlay(EndPlayReason);
}
