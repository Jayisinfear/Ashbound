#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "Combat/PostureComponent.h"

AAshboundBossCharacter::AAshboundBossCharacter()
{
	if (PostureComp)
	{
		PostureComp->MaxHealth = 220.0f;
		PostureComp->MaxPosture = 160.0f;
		PostureComp->BasePostureRegenPerSec = 14.0f;
		PostureComp->MaxDeathblowNodes = 2;
	}
	if (CombatAIComp)
	{
		CombatAIComp->bIsFeelGauntletDummy = false;
		CombatAIComp->bAwaitEncounterActivation = true;
		CombatAIComp->DeflectReactionChance = 0.60f;
		CombatAIComp->BlockReactionChance = 0.25f;
		CombatAIComp->DecisionIntervalSec = 0.35f;
	}
}

void AAshboundBossCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (PostureComp)
	{
		PostureComp->OnDeathblowNodesChanged.AddDynamic(this, &AAshboundBossCharacter::HandleDeathblowNodesChanged);
	}
}

void AAshboundBossCharacter::ResetCombatActor_Implementation()
{
	Super::ResetCombatActor_Implementation();
	OnBossPhaseChanged.Broadcast(1);
}

void AAshboundBossCharacter::HandleDeathblowNodesChanged(int32 RemainingNodes, int32 MaxNodes)
{
	if (MaxNodes >= 2 && RemainingNodes <= 1 && CombatAIComp && CombatAIComp->GetCurrentPhase() < 2)
	{
		CombatAIComp->SetPhase(2);
		CombatAIComp->DecisionIntervalSec = 0.26f;
		OnBossPhaseChanged.Broadcast(2);
	}
}
