#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponTraceComponent.generated.h"

class UNiagaraComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnBladeHitActor, AActor*, HitActor, FVector, HitLocation, FName, AttackId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponClankedWall, FVector, HitLocation, FVector, HitNormal);

/**
 * Post-animation multi-point blade trace with per-swing deduplication.
 * Runs in TG_PostUpdateWork after skeletal pose evaluation so socket transforms are up to date.
 */
UCLASS(ClassGroup = (Ashbound), meta = (BlueprintSpawnableComponent))
class ASHBOUND_API UWeaponTraceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWeaponTraceComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace")
	FName BaseSocketName = TEXT("weapon_base");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace")
	FName TipSocketName = TEXT("weapon_tip");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace")
	FName FallbackHandSocket = TEXT("hand_r");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace", meta = (ClampMin = "2", ClampMax = "12"))
	int32 BladeSamplePoints = 7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace", meta = (ClampMin = "2.0"))
	float TraceRadius = 32.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace")
	float FallbackBladeLength = 105.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace|VFX")
	bool bEnableBladeTrail = false;

	UPROPERTY(BlueprintAssignable, Category = "WeaponTrace|Events")
	FOnBladeHitActor OnBladeHitActor;

	UPROPERTY(BlueprintAssignable, Category = "WeaponTrace|Events")
	FOnWeaponClankedWall OnWeaponClankedWall;

	UFUNCTION(BlueprintCallable, Category = "WeaponTrace")
	void SetActiveWeaponMesh(UStaticMeshComponent* InWeaponMesh);

	UFUNCTION(BlueprintCallable, Category = "WeaponTrace")
	void BeginSwingTrace(FName InAttackId, const UAnimSequenceBase* SourceAnim = nullptr);

	UFUNCTION(BlueprintCallable, Category = "WeaponTrace")
	void EndSwingTrace(const UAnimSequenceBase* SourceAnim = nullptr);

	UFUNCTION(BlueprintPure, Category = "WeaponTrace")
	bool IsSwingActive() const { return bSwingActive; }

	/** Validates socket presence at startup and warns on-screen if weapon sockets are missing. */
	void ValidateWeaponSockets() const;

private:
	TWeakObjectPtr<USkeletalMeshComponent> CachedMesh;
	TWeakObjectPtr<UStaticMeshComponent> ActiveWeaponMesh;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> ActiveTrailComp;

	bool bSwingActive = false;
	bool bClankedThisSwing = false;
	int32 ActiveSampleCount = 5;
	uint64 SwingGeneration = 0;
	FName ActiveAttackId = NAME_None;
	TWeakObjectPtr<const UAnimSequenceBase> ActiveTraceSourceAnim;

	TArray<FVector> PrevSampleLocations;
	TSet<TWeakObjectPtr<AActor>> HitActorsThisSwing;

	void SampleBladePoints(TArray<FVector>& OutPoints, int32 SampleCount) const;
	void ProcessHits(const TArray<FHitResult>& Hits, const FVector& FallbackLoc, uint64 TickGeneration);
};
