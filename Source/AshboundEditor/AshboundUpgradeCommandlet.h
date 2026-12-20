#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "AshboundUpgradeCommandlet.generated.h"

/**
 * Idempotent UE 5.9 asset upgrade commandlet:
 * - Weapon static mesh sockets (SM_AshboundWarHammer, SM_AshboundBattleAxe)
 * - ABP_Greystone AnimGraph Leg/TwoBoneIK + upper-body breathing ModifyBone (reads UAshboundAnimInstance)
 * - Authentic UEFN directional evade retargeting -> AM_GS_Dodge_Back/Left/Right
 * - Imports 6 v3 foley/combat WAVs (Stone/Dirt/Wood/Foliage footsteps, WallClank, BossFeintGlint)
 * - Pure Niagara VFX assets replacing all remaining Cascade references on Feedback DataAssets
 */
UCLASS()
class UAshboundUpgradeCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UAshboundUpgradeCommandlet();
	virtual int32 Main(const FString& Params) override;
};
