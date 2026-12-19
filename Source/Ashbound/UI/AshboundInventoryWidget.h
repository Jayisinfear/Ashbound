#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/AshboundCombatTypes.h"
#include "AshboundInventoryWidget.generated.h"

class AAshboundCharacter;

/**
 * Pure-C++ Elden Ring-style Equipment & Inventory overlay (built via Slate in RebuildWidget,
 * requiring zero binary WidgetBlueprint assets). Supports switching between Greystone's Blade
 * (Sword) and Iron War Hammer, plus a visible unwired Armor slot reserved for future updates.
 */
UCLASS()
class ASHBOUND_API UAshboundInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void RefreshFromCharacter(AAshboundCharacter* PlayerChar);

	DECLARE_DELEGATE(FOnInventoryCloseRequested);
	FOnInventoryCloseRequested OnCloseRequested;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	TWeakObjectPtr<AAshboundCharacter> CachedPlayer;
	EPlayerWeaponType DisplayedWeapon = EPlayerWeaponType::Sword;
	TSharedPtr<class SBorder> RootOverlay;

	FReply HandleEquipSword();
	FReply HandleEquipHammer();
	FReply HandleCloseClicked();

	EPlayerWeaponType GetDisplayedWeapon() const;
	bool IsWeaponEquipped(EPlayerWeaponType Weapon) const { return GetDisplayedWeapon() == Weapon; }
	FText GetActiveWeaponTitle() const;
	FText GetActiveWeaponStats() const;
	FText GetSwordButtonLabel() const;
	FText GetHammerButtonLabel() const;
	FSlateColor GetCardBorderColor(EPlayerWeaponType Weapon) const;
	FSlateColor GetButtonFillColor(EPlayerWeaponType Weapon) const;
};
