#include "World/AshboundGuardianVisual.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"

UAshboundGuardianVisual::UAshboundGuardianVisual()
{
	// No per-frame puppet rig override: Paragon skeletal meshes, AnimBP, montages, and grounded death drive visuals natively.
	PrimaryComponentTick.bCanEverTick = false;
}

bool UAshboundGuardianVisual::BuildGuardianProfile(FName GuardianId, FGuardianBossProfile& OutProfile)
{
	OutProfile = FGuardianBossProfile{};
	const TCHAR* SkinPath = nullptr;
	if (GuardianId == TEXT("GroveGuardian"))
	{
		// Vael, Warden of the Hollow — agile porcelain-masked Duelist reaper
		SkinPath = TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Skins/Tier_1_5/MaskedReaper/Mesh/MaskedReaper.MaskedReaper");
		OutProfile.MeshScale = 1.06f;
		OutProfile.RimColor = FLinearColor(0.28f, 0.92f, 0.62f, 1.0f);
		OutProfile.Phase2AuraColor = FLinearColor(0.22f, 0.95f, 0.58f, 1.0f);
		OutProfile.BaseStage2Morph = 0.0f;
		OutProfile.BaseStage3Morph = 0.0f;
		OutProfile.Phase2Stage2Morph = 0.7f;
		OutProfile.Phase2Stage3Morph = 0.4f;
		OutProfile.MaxHealth = 240.0f;
		OutProfile.MaxPosture = 155.0f;
		OutProfile.CombatStyle = ECombatAIStyle::Duelist;
		OutProfile.PreferredCombatDist = 185.0f;
		OutProfile.DecisionIntervalSec = 0.28f;
		OutProfile.DeflectReactionChance = 0.65f;
		OutProfile.BlockReactionChance = 0.20f;
	}
	else if (GuardianId == TEXT("FoundryGuardian"))
	{
		// Orun, the Cinder Keeper — relentless crimson-ember Aggressor reaper
		SkinPath = TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Skins/Tier_1/Sevarog_Red/Meshes/SevarogBloodred.SevarogBloodred");
		OutProfile.MeshScale = 1.15f;
		OutProfile.RimColor = FLinearColor(1.0f, 0.25f, 0.04f, 1.0f);
		OutProfile.Phase2AuraColor = FLinearColor(1.0f, 0.30f, 0.06f, 1.0f);
		OutProfile.BaseStage2Morph = 0.5f;
		OutProfile.BaseStage3Morph = 0.0f;
		OutProfile.Phase2Stage2Morph = 1.0f;
		OutProfile.Phase2Stage3Morph = 1.0f;
		OutProfile.MaxHealth = 285.0f;
		OutProfile.MaxPosture = 180.0f;
		OutProfile.CombatStyle = ECombatAIStyle::Aggressor;
		OutProfile.PreferredCombatDist = 165.0f;
		OutProfile.DecisionIntervalSec = 0.26f;
		OutProfile.DeflectReactionChance = 0.42f;
		OutProfile.BlockReactionChance = 0.22f;
	}
	else if (GuardianId == TEXT("CitadelGuardian"))
	{
		// Ithren, the Hollow Regent — towering obsidian astral Sentinel reaper
		SkinPath = TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Skins/Tier_1/Sevarog_Chronos/Meshes/SevarogChronos.SevarogChronos");
		OutProfile.MeshScale = 1.28f;
		OutProfile.RimColor = FLinearColor(0.75f, 0.55f, 1.0f, 1.0f);
		OutProfile.Phase2AuraColor = FLinearColor(0.68f, 0.48f, 1.0f, 1.0f);
		OutProfile.BaseStage2Morph = 0.8f;
		OutProfile.BaseStage3Morph = 0.5f;
		OutProfile.Phase2Stage2Morph = 1.0f;
		OutProfile.Phase2Stage3Morph = 1.0f;
		OutProfile.MaxHealth = 340.0f;
		OutProfile.MaxPosture = 210.0f;
		OutProfile.CombatStyle = ECombatAIStyle::Sentinel;
		OutProfile.PreferredCombatDist = 250.0f;
		OutProfile.DecisionIntervalSec = 0.44f;
		OutProfile.DeflectReactionChance = 0.68f;
		OutProfile.BlockReactionChance = 0.30f;
	}
	else
	{
		return false;
	}

	OutProfile.SkinMesh = LoadObject<USkeletalMesh>(nullptr, SkinPath);
	if (!OutProfile.SkinMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("Paragon skin missing for %s (%s); keeping default Sevarog mesh."),
			*GuardianId.ToString(), SkinPath);
	}
	OutProfile.RimMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashbound/World/M_GuardianRim.M_GuardianRim"));
	return true;
}

bool UAshboundGuardianVisual::InitializeVisual(FName GuardianId)
{
	AAshboundBossCharacter* Boss = Cast<AAshboundBossCharacter>(GetOwner());
	if (!Boss)
	{
		return false;
	}
	FGuardianBossProfile Profile;
	if (!BuildGuardianProfile(GuardianId, Profile))
	{
		return false;
	}

	Guardian = Boss;
	ConfiguredGuardianId = GuardianId;
	Boss->bUseArenaStoryEffects = false;
	Boss->ApplyGuardianVisualProfile(Profile);

	bReady = (Boss->GetMesh() != nullptr && Boss->GetMesh()->GetSkeletalMeshAsset() != nullptr);
	return bReady;
}

bool UAshboundGuardianVisual::IsReady() const
{
	const AAshboundBossCharacter* Boss = Guardian.Get();
	return bReady && Boss && Boss->GetMesh() && Boss->GetMesh()->GetSkeletalMeshAsset() != nullptr;
}

void UAshboundGuardianVisual::PlayAwaken()
{
	if (AAshboundBossCharacter* Boss = Guardian.Get())
	{
		Boss->TriggerAwakenFlourish();
	}
}

void UAshboundGuardianVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTick)
{
	Super::TickComponent(DeltaTime, TickType, ThisTick);
}
