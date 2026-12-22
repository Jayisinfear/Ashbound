#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "AshboundPilgrimCommandlet.generated.h"

/** Creates the self-contained Pilgrim's Trial map from assets already in the project. */
UCLASS()
class UAshboundPilgrimCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UAshboundPilgrimCommandlet();
	virtual int32 Main(const FString& Params) override;
};
