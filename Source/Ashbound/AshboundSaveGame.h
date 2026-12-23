#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Combat/AshboundCombatTypes.h"
#include "World/AshboundRelicTypes.h"
#include "AshboundSaveGame.generated.h"

/**
 * Persists equipped weapon/armor, defeated boss progress, audio mixer levels, and graphics preset.
 */
UCLASS()
class ASHBOUND_API UAshboundSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* DefaultSlotName = TEXT("AshboundSave");
	static constexpr int32 DefaultUserIndex = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Equipment")
	EPlayerWeaponType EquippedWeapon = EPlayerWeaponType::Sword;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Equipment")
	EPlayerArmorType EquippedArmor = EPlayerArmorType::KnightPlate;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	bool bBossDefeated = false;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	TArray<FName> DefeatedWorldGuardians;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Relics")
	int32 WorldRelicMask = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Relics")
	EAshboundRelic EquippedWorldRelic = EAshboundRelic::None;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	bool bStoryStarted = false;

	/** Last rested position, restored safely after the next launch. */
	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	bool bHasCheckpoint = false;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	FTransform CheckpointTransform = FTransform::Identity;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	FName CheckpointMapName;

	/** Step in the optional first-play journey guide. Values above the final card mean complete. */
	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	uint8 JourneyGuideStep = 0;

	/** Legacy flag preventing the Arena side-route ember memory from being collected more than once. */
	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	bool bExplorationMemoryClaimed = false;

	/** Tracks all claimed one-time exploration rewards across maps by RewardId. */
	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	TSet<FName> ClaimedExplorationRewards;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	TSet<FName> DiscoveredGraces;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	TSet<FName> PlayedGuardianIntros;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	TSet<FName> RungBells;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	TSet<FName> LitBraziers;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	int32 BonusMaxGourds = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progress")
	int32 BonusMaxEmblems = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progression")
	int32 AshRunes = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progression")
	int32 VigorLevel = 1;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progression")
	int32 EnduranceLevel = 1;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Progression")
	int32 StrengthLevel = 1;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Audio")
	float MasterVolume = 1.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Audio")
	float SFXVolume = 1.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Audio")
	float AmbienceVolume = 0.70f;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Audio")
	float MusicVolume = 0.65f;

	/** 0 = Low, 1 = Medium, 2 = High (default tuned for 6 GB VRAM) */
	UPROPERTY(BlueprintReadWrite, Category = "Save|Graphics")
	int32 GraphicsPreset = 1;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Accessibility", meta = (ClampMin = "0.8", ClampMax = "1.5"))
	float SubtitleScale = 1.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Save|Accessibility")
	bool bReducedCameraShake = false;
};
