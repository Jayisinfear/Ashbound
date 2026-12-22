#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "AshboundWorldCommandlet.generated.h"

/** Creates the connected Ashbound world and its terrain asset. */
UCLASS()
class UAshboundWorldCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	UAshboundWorldCommandlet();
	virtual int32 Main(const FString& Params) override;
};
