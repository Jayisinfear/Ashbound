#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "AshboundAIController.generated.h"

/**
 * Lightweight C++ AIController (replaces binary StateTree from template).
 */
UCLASS()
class ASHBOUND_API AAshboundAIController : public AAIController
{
	GENERATED_BODY()

public:
	AAshboundAIController();
};
