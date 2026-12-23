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
		// Vael, Frostblade Ronin — fast undead samurai duelist on Kwang's skeleton
		OutProfile.DisplayName = NSLOCTEXT("Ashbound", "GroveGuardianName", "VAEL, FROSTBLADE RONIN");
		OutProfile.RigType = EAshboundBossRigType::Kwang;
		SkinPath = TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Skins/Tier2/Kwang_Manbun_Zombie/Meshes/KwangFrostwalker.KwangFrostwalker");
		OutProfile.AnimBPClass = FSoftClassPath(TEXT("/Game/Ashbound/Animations/Kwang/ABP_Kwang.ABP_Kwang_C"));
		OutProfile.FeedbackDataPath = FSoftObjectPath(TEXT("/Game/Ashbound/Data/DA_KwangFeedback.DA_KwangFeedback"));
		OutProfile.MeshScale = 1.22f;
		OutProfile.RimColor = FLinearColor(0.24f, 0.90f, 0.68f, 1.0f);
		OutProfile.Phase2AuraColor = FLinearColor(0.20f, 0.94f, 0.72f, 1.0f);
		OutProfile.BaseStage2Morph = 0.0f;
		OutProfile.BaseStage3Morph = 0.0f;
		OutProfile.Phase2Stage2Morph = 0.0f;
		OutProfile.Phase2Stage3Morph = 0.0f;
		OutProfile.MaxHealth = 260.0f;
		OutProfile.MaxPosture = 165.0f;
		OutProfile.CombatStyle = ECombatAIStyle::Duelist;
		OutProfile.PreferredCombatDist = 185.0f;
		OutProfile.DecisionIntervalSec = 0.26f;
		OutProfile.DeflectReactionChance = 0.65f;
		OutProfile.BlockReactionChance = 0.20f;
	}
	else if (GuardianId == TEXT("FoundryGuardian"))
	{
		// Orun, Dragonlord of Ash — brutal heavy dragon knight on Greystone's skeleton
		OutProfile.DisplayName = NSLOCTEXT("Ashbound", "FoundryGuardianName", "ORUN, DRAGONLORD OF ASH");
		OutProfile.RigType = EAshboundBossRigType::Greystone;
		SkinPath = TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/Dragonlord/Meshes/Greystone_Dragonlord.Greystone_Dragonlord");
		OutProfile.AnimBPClass = FSoftClassPath(TEXT("/Game/Ashbound/Animations/Greystone/ABP_Greystone.ABP_Greystone_C"));
		OutProfile.FeedbackDataPath = FSoftObjectPath(TEXT("/Game/Ashbound/Data/DA_GreystoneFeedback.DA_GreystoneFeedback"));
		// Hide Greystone's built-in sword/shield when swapping in SM_AshboundWarHammer so weapons never double-stack.
		OutProfile.WeaponMeshPath = FSoftObjectPath(TEXT("/Game/Ashbound/Meshes/SM_AshboundWarHammer.SM_AshboundWarHammer"));
		OutProfile.WeaponSocketName = TEXT("FX_Sword_Bottom");
		OutProfile.MeshScale = 1.30f;
		OutProfile.RimColor = FLinearColor(1.0f, 0.28f, 0.05f, 1.0f);
		OutProfile.Phase2AuraColor = FLinearColor(1.0f, 0.34f, 0.06f, 1.0f);
		OutProfile.BaseStage2Morph = 0.0f;
		OutProfile.BaseStage3Morph = 0.0f;
		OutProfile.Phase2Stage2Morph = 0.0f;
		OutProfile.Phase2Stage3Morph = 0.0f;
		OutProfile.MaxHealth = 320.0f;
		OutProfile.MaxPosture = 210.0f;
		OutProfile.CombatStyle = ECombatAIStyle::Aggressor;
		OutProfile.PreferredCombatDist = 175.0f;
		OutProfile.DecisionIntervalSec = 0.26f;
		OutProfile.DeflectReactionChance = 0.42f;
		OutProfile.BlockReactionChance = 0.22f;
	}
	else if (GuardianId == TEXT("CitadelGuardian"))
	{
		// Ithren, the Hollow Regent — towering astral reaper on Sevarog's skeleton
		OutProfile.DisplayName = NSLOCTEXT("Ashbound", "CitadelGuardianName", "ITHREN, THE HOLLOW REGENT");
		OutProfile.RigType = EAshboundBossRigType::Sevarog;
		SkinPath = TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Skins/Tier_1/Sevarog_Chronos/Meshes/SevarogChronos.SevarogChronos");
		OutProfile.AnimBPClass = FSoftClassPath(TEXT("/Game/Ashbound/Animations/Sevarog/ABP_Sevarog.ABP_Sevarog_C"));
		OutProfile.FeedbackDataPath = FSoftObjectPath(TEXT("/Game/Ashbound/Data/DA_SevarogFeedback.DA_SevarogFeedback"));
		OutProfile.MeshScale = 1.28f;
		OutProfile.RimColor = FLinearColor(0.76f, 0.52f, 1.0f, 1.0f);
		OutProfile.Phase2AuraColor = FLinearColor(0.70f, 0.46f, 1.0f, 1.0f);
		OutProfile.BaseStage2Morph = 0.8f;
		OutProfile.BaseStage3Morph = 0.5f;
		OutProfile.Phase2Stage2Morph = 1.0f;
		OutProfile.Phase2Stage3Morph = 1.0f;
		OutProfile.MaxHealth = 360.0f;
		OutProfile.MaxPosture = 225.0f;
		OutProfile.CombatStyle = ECombatAIStyle::Sentinel;
		OutProfile.PreferredCombatDist = 250.0f;
		OutProfile.DecisionIntervalSec = 0.42f;
		OutProfile.DeflectReactionChance = 0.68f;
		OutProfile.BlockReactionChance = 0.30f;
	}
	else if (GuardianId == TEXT("CrossroadsWarden"))
	{
		// Malakor, Gate Reaver — Ruined Gate mini-boss on SevarogBloodred skin (no relic required)
		OutProfile.DisplayName = NSLOCTEXT("Ashbound", "CrossroadsWardenName", "MALAKOR, GATE REAVER");
		OutProfile.RigType = EAshboundBossRigType::Sevarog;
		SkinPath = TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Skins/Tier_1/Sevarog_Red/Meshes/SevarogBloodred.SevarogBloodred");
		OutProfile.AnimBPClass = FSoftClassPath(TEXT("/Game/Ashbound/Animations/Sevarog/ABP_Sevarog.ABP_Sevarog_C"));
		OutProfile.FeedbackDataPath = FSoftObjectPath(TEXT("/Game/Ashbound/Data/DA_SevarogFeedback.DA_SevarogFeedback"));
		OutProfile.MeshScale = 1.04f;
		OutProfile.RimColor = FLinearColor(0.92f, 0.18f, 0.18f, 1.0f);
		OutProfile.Phase2AuraColor = FLinearColor(0.96f, 0.22f, 0.14f, 1.0f);
		OutProfile.BaseStage2Morph = 0.0f;
		OutProfile.BaseStage3Morph = 0.0f;
		OutProfile.Phase2Stage2Morph = 0.7f;
		OutProfile.Phase2Stage3Morph = 0.4f;
		OutProfile.MaxHealth = 210.0f;
		OutProfile.MaxPosture = 140.0f;
		OutProfile.CombatStyle = ECombatAIStyle::Duelist;
		OutProfile.PreferredCombatDist = 185.0f;
		OutProfile.DecisionIntervalSec = 0.30f;
		OutProfile.DeflectReactionChance = 0.58f;
		OutProfile.BlockReactionChance = 0.22f;
	}
	else if (GuardianId == TEXT("MossrootBlade"))
	{
		// Kaelen, Pale Blade — agile frost-silver duelist mini-boss on KwangAlbino skin
		OutProfile.DisplayName = NSLOCTEXT("Ashbound", "MossrootBladeName", "KAELEN, PALE BLADE");
		OutProfile.RigType = EAshboundBossRigType::Kwang;
		SkinPath = TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Meshes/KwangAlbino.KwangAlbino");
		OutProfile.AnimBPClass = FSoftClassPath(TEXT("/Game/Ashbound/Animations/Kwang/ABP_Kwang.ABP_Kwang_C"));
		OutProfile.FeedbackDataPath = FSoftObjectPath(TEXT("/Game/Ashbound/Data/DA_KwangFeedback.DA_KwangFeedback"));
		OutProfile.MeshScale = 1.12f;
		OutProfile.RimColor = FLinearColor(0.76f, 0.86f, 1.0f, 1.0f);
		OutProfile.Phase2AuraColor = FLinearColor(0.76f, 0.86f, 1.0f, 1.0f);
		OutProfile.BaseStage2Morph = 0.0f;
		OutProfile.BaseStage3Morph = 0.0f;
		OutProfile.Phase2Stage2Morph = 0.0f;
		OutProfile.Phase2Stage3Morph = 0.0f;
		OutProfile.MaxHealth = 235.0f;
		OutProfile.MaxPosture = 155.0f;
		OutProfile.CombatStyle = ECombatAIStyle::Duelist;
		OutProfile.PreferredCombatDist = 185.0f;
		OutProfile.DecisionIntervalSec = 0.27f;
		OutProfile.DeflectReactionChance = 0.62f;
		OutProfile.BlockReactionChance = 0.20f;
	}
	else if (GuardianId == TEXT("CitadelKnight"))
	{
		// Ser Aldric, Ashbound Knight — pale-gold heavy axe mini-boss on Greystone_Novaborn skin
		OutProfile.DisplayName = NSLOCTEXT("Ashbound", "CitadelKnightName", "SER ALDRIC, ASHBOUND KNIGHT");
		OutProfile.RigType = EAshboundBossRigType::Greystone;
		SkinPath = TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/Novaborn/Meshes/Greystone_Novaborn.Greystone_Novaborn");
		OutProfile.AnimBPClass = FSoftClassPath(TEXT("/Game/Ashbound/Animations/Greystone/ABP_Greystone.ABP_Greystone_C"));
		OutProfile.FeedbackDataPath = FSoftObjectPath(TEXT("/Game/Ashbound/Data/DA_GreystoneFeedback.DA_GreystoneFeedback"));
		OutProfile.WeaponMeshPath = FSoftObjectPath(TEXT("/Game/Ashbound/Meshes/SM_AshboundBattleAxe.SM_AshboundBattleAxe"));
		OutProfile.WeaponSocketName = TEXT("FX_Sword_Bottom");
		OutProfile.MeshScale = 1.18f;
		OutProfile.RimColor = FLinearColor(0.96f, 0.82f, 0.48f, 1.0f);
		OutProfile.Phase2AuraColor = FLinearColor(0.96f, 0.82f, 0.48f, 1.0f);
		OutProfile.BaseStage2Morph = 0.0f;
		OutProfile.BaseStage3Morph = 0.0f;
		OutProfile.Phase2Stage2Morph = 0.0f;
		OutProfile.Phase2Stage3Morph = 0.0f;
		OutProfile.MaxHealth = 255.0f;
		OutProfile.MaxPosture = 175.0f;
		OutProfile.CombatStyle = ECombatAIStyle::Aggressor;
		OutProfile.PreferredCombatDist = 175.0f;
		OutProfile.DecisionIntervalSec = 0.28f;
		OutProfile.DeflectReactionChance = 0.42f;
		OutProfile.BlockReactionChance = 0.24f;
	}
	else
	{
		return false;
	}

	OutProfile.SkinMesh = LoadObject<USkeletalMesh>(nullptr, SkinPath);
	if (!OutProfile.SkinMesh)
	{
		UE_LOG(LogTemp, Error, TEXT("Required Paragon skin missing for %s (%s); refusing mismatched skeleton fallback."),
			*GuardianId.ToString(), SkinPath);
		return false;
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
