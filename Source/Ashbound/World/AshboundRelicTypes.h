#pragma once

#include "CoreMinimal.h"
#include "AshboundRelicTypes.generated.h"

UENUM(BlueprintType)
enum class EAshboundRelic : uint8
{
	None,
	RootSeed,
	EmberSeal,
	HollowLens
};

inline int32 AshboundRelicBit(EAshboundRelic Relic)
{
	const uint8 Value = static_cast<uint8>(Relic);
	return Value >= 1 && Value <= 3 ? 1 << (Value - 1) : 0;
}
