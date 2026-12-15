#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "AshboundSetupCommandlet.generated.h"

/**
 * Automated UE 5.9 Editor asset builder & wirer for Ashbound:
 * - Adds weapon_base / weapon_tip sockets to SK_Mannequin
 * - Builds SM_AshboundKatana static mesh
 * - Imports SFX WAVs + Mixamo X Bot & Sword/Shield animations (with IK Rig + Retargeting to Manny)
 * - Generates UAnimMontage assets with Ashbound Combat Notifies & updates Data/DT_AttackData.csv
 * - Reparents ABP_Ashbound to UAshboundAnimInstance
 * - Builds UCombatFeedbackDataAsset, EnhancedInput Actions/MappingContext, and WBP_AshboundHUD
 * - Builds Character/Enemy/Boss/Controller/GameMode Blueprints and L_AshboundArena.umap with NavMesh
 */
UCLASS()
class UAshboundSetupCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UAshboundSetupCommandlet();
	virtual int32 Main(const FString& Params) override;
};
