#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/AshboundCombatTypes.h"
#include "Styling/SlateBrush.h"
#include "AshboundInventoryWidget.generated.h"

class AAshboundCharacter;
class UTexture2D;

/**
 * Pure-C++ Elden Ring-style Equipment & Inventory overlay with SBackgroundBlur,
 * solid obsidian panels, rendered 2D weapon/armor icons, 3 swappable weapons
 * (Sword, Iron War Hammer, Executioner's Axe), and 4 real Paragon Greystone Armor sets.
 */
UCLASS()
class ASHBOUND_API UAshboundInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void RefreshFromCharacter(AAshboundCharacter* PlayerChar);

	DECLARE_DELEGATE(FOnInventoryCloseRequested);
	FOnInventoryCloseRequested OnCloseRequested;

	DECLARE_DELEGATE(FOnEquipmentChanged);
	FOnEquipmentChanged OnEquipmentChanged;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	TWeakObjectPtr<AAshboundCharacter> CachedPlayer;
	EPlayerWeaponType CachedWeapon = EPlayerWeaponType::Sword;
	EPlayerArmorType CachedArmor = EPlayerArmorType::KnightPlate;
	TSharedPtr<SWidget> RootOverlay;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> LoadedIconTextures;

	TSharedPtr<FSlateBrush> SwordBrush;
	TSharedPtr<FSlateBrush> HammerBrush;
	TSharedPtr<FSlateBrush> AxeBrush;
	TSharedPtr<FSlateBrush> ArmorBrush;
	bool bIconsLoaded = false;

	void EnsureIconsLoaded();
	const FSlateBrush* GetBrushForWeapon(EPlayerWeaponType W) const;
	EPlayerWeaponType GetDisplayedWeapon() const;
	EPlayerArmorType GetDisplayedArmor() const;

	FReply HandleEquipWeapon(EPlayerWeaponType Weapon);
	FReply HandleEquipArmor(EPlayerArmorType Armor);
	FReply HandleCloseClicked();

	FText GetActiveWeaponTitle() const;
	FText GetActiveWeaponStats() const;
	FText GetActiveArmorTitle() const;
	FText GetActiveArmorStats() const;
};
