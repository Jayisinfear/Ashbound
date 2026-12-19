#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Combat/AshboundCombatTypes.h"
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
};
