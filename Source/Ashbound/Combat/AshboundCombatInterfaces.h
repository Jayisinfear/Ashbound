#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Combat/AshboundCombatTypes.h"
#include "AshboundCombatInterfaces.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UAshboundDangerReceiver : public UInterface
{
	GENERATED_BODY()
};

/**
 * Adapted from Variant_Combat's NotifyDanger pattern for Perilous telegraphs and AI reaction cues.
 */
class ASHBOUND_API IAshboundDangerReceiver
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat|Danger")
	void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource, EPerilousType PerilousType);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat|Danger")
	void NotifyIncomingAttack(AActor* Attacker, FName AttackId, EPerilousType PerilousType, float StartupSec);
};

UINTERFACE(MinimalAPI, Blueprintable)
class UResettableCombatActor : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implemented by enemies, bosses, and arena gates for clean Sculptor's Idol & death resets.
 */
class ASHBOUND_API IResettableCombatActor
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat|Reset")
	void ResetCombatActor();
};
