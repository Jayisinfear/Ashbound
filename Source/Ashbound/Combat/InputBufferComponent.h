#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/AshboundCombatTypes.h"
#include "InputBufferComponent.generated.h"

/**
 * Player-only input queue and timestamp recorder for responsive FromSoftware combat feel.
 */
UCLASS(ClassGroup = (Ashbound), meta = (BlueprintSpawnableComponent))
class ASHBOUND_API UInputBufferComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInputBufferComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InputBuffer")
	float BufferExpirationSec = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deflect")
	float BaseDeflectWindowSec = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deflect")
	float MinDeflectWindowSec = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deflect")
	float SpamWindowDecaySec = 0.025f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deflect")
	float SpamResetIdleSec = 0.45f;

	UFUNCTION(BlueprintCallable, Category = "InputBuffer")
	void BufferInput(EBufferedCombatInput InputType);

	UFUNCTION(BlueprintCallable, Category = "InputBuffer")
	EBufferedCombatInput PeekValidInput() const;

	UFUNCTION(BlueprintCallable, Category = "InputBuffer")
	EBufferedCombatInput ConsumeBufferedInput();

	UFUNCTION(BlueprintCallable, Category = "InputBuffer")
	void ClearBuffer();

	/** Records the exact wall-clock/world timestamp of a guard press for timestamp-driven deflects. */
	UFUNCTION(BlueprintCallable, Category = "Deflect")
	void RecordGuardPress();

	UFUNCTION(BlueprintPure, Category = "Deflect")
	double GetLastGuardPressTime() const { return LastGuardPressTime; }

	UFUNCTION(BlueprintPure, Category = "Deflect")
	float GetEffectiveDeflectWindowSec() const;

	UFUNCTION(BlueprintPure, Category = "Deflect")
	int32 GetRecentSpamCount() const;

private:
	EBufferedCombatInput BufferedInput = EBufferedCombatInput::None;
	double BufferedTimestamp = -10.0;

	double LastGuardPressTime = -10.0;
	TArray<double> RecentGuardPressTimestamps;

	double GetNowSeconds() const;
};
