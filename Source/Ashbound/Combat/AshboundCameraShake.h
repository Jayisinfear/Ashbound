#pragma once

#include "CoreMinimal.h"
#include "Shakes/DefaultCameraShakeBase.h"
#include "AshboundCameraShake.generated.h"

/** Crisp steel-clang deflect / light sword camera shake. */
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

/** Crunchy lateral chop shake for Executioner's Axe. */
UCLASS()
class ASHBOUND_API UAshboundAxeHitCameraShake : public UDefaultCameraShakeBase
{
	GENERATED_BODY()

public:
	UAshboundAxeHitCameraShake(const FObjectInitializer& ObjInit);
};

/** Deep vertical ground-shock shake for War Hammer slams & Boss aerial slams. */
UCLASS()
class ASHBOUND_API UAshboundHammerSlamCameraShake : public UDefaultCameraShakeBase
{
	GENERATED_BODY()

public:
	UAshboundHammerSlamCameraShake(const FObjectInitializer& ObjInit);
};

/** Sharp short rattle when a blade clanks off stone walls or columns. */
UCLASS()
class ASHBOUND_API UAshboundWallClankCameraShake : public UDefaultCameraShakeBase
{
	GENERATED_BODY()

public:
	UAshboundWallClankCameraShake(const FObjectInitializer& ObjInit);
};
