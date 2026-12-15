#pragma once

#include "CoreMinimal.h"
#include "Shakes/DefaultCameraShakeBase.h"
#include "AshboundCameraShake.generated.h"

/** Crisp steel-clang deflect camera shake. */
UCLASS()
class ASHBOUND_API UAshboundDeflectCameraShake : public UDefaultCameraShakeBase
{
	GENERATED_BODY()

public:
	UAshboundDeflectCameraShake(const FObjectInitializer& ObjInit);
};

/** Heavy blade / Mikiri / Deathblow camera shake. */
UCLASS()
class ASHBOUND_API UAshboundHeavyHitCameraShake : public UDefaultCameraShakeBase
{
	GENERATED_BODY()

public:
	UAshboundHeavyHitCameraShake(const FObjectInitializer& ObjInit);
};
