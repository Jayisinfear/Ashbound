#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "AshboundImportNewAssetsCommandlet.generated.h"

/**
 * Deterministic UE 5.9 importer for Warhorse, Ashwing Drake, Giant Spider, Dire Wolf,
 * Medieval Buildings (Watchtower, Barracks), and Medieval Props (Barrel, Crates, Sacks, Hay Bale).
 * Also dumps Greystone skeleton bone rest transforms & ABP_Greystone graph summary for exact rider seating.
 */
UCLASS()
class UAshboundImportNewAssetsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UAshboundImportNewAssetsCommandlet();
	virtual int32 Main(const FString& Params) override;
};
