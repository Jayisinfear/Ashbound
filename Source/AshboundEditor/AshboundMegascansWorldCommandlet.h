#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "AshboundMegascansWorldCommandlet.generated.h"

/**
 * Rebuilds L_AshboundWorld into a dense Elden Ring / Sekiro inspired valley
 * using real migrated Megascans Dark Ruins, Medieval Village, Smart cliffs,
 * deadwood, foliage, PBR slope/biome ground blending, cohesive dusk lighting,
 * and real Paragon Sevarog-skin boss encounters.
 */
UCLASS()
class UAshboundMegascansWorldCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	UAshboundMegascansWorldCommandlet();
	virtual int32 Main(const FString& Params) override;
};
