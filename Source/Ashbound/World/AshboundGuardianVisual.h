#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AshboundGuardianVisual.generated.h"

class AAshboundBossCharacter;
struct FGuardianBossProfile;

/** Configures connected-world guardians with distinct AAA Paragon skins, rims, scales, and AI profiles. */
UCLASS()
class ASHBOUND_API UAshboundGuardianVisual : public UActorComponent
{
	GENERATED_BODY()
public:
	UAshboundGuardianVisual();
	bool InitializeVisual(FName GuardianId);
	bool IsReady() const;
	void PlayAwaken();
	static bool BuildGuardianProfile(FName GuardianId, FGuardianBossProfile& OutProfile);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTick) override;

private:
	TWeakObjectPtr<AAshboundBossCharacter> Guardian;
	FName ConfiguredGuardianId = NAME_None;
	bool bReady = false;
};
