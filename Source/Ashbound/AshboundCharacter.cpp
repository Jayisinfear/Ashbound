#include "AshboundCharacter.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "MotionWarpingComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/PostureComponent.h"
#include "Combat/WeaponTraceComponent.h"
#include "Combat/InputBufferComponent.h"
#include "Combat/AshboundGameplayTags.h"
#include "Animation/AshboundAnimInstance.h"
#include "Components/ProstheticComponent.h"
#include "Components/GrappleComponent.h"
#include "World/SculptorsIdol.h"
#include "AI/AshboundEnemy.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/AshboundCreatureBoss.h"
#include "Mount/AshboundHorseMount.h"
#include "World/AshboundInteractables.h"
#include "AshboundPlayerController.h"
#include "NiagaraFunctionLibrary.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/StreamableManager.h"
#include "Engine/AssetManager.h"
#include "World/AshboundWorldSubsystem.h"
#include "Ashbound.h"

DEFINE_LOG_CATEGORY(LogTemplateCharacter);

AAshboundCharacter::AAshboundCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
	GetCapsuleComponent()->CanCharacterStepUpOn = ECB_No;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// Keep RelicMesh hidden rather than floating off the capsule during rolls, attacks, and deaths.
	RelicMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WorldRelic"));
	RelicMesh->SetupAttachment(GetCapsuleComponent());
	RelicMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RelicMesh->SetCastShadow(false);
	RelicMesh->SetHiddenInGame(true, true);
	RelicMesh->SetVisibility(false, true);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->JumpZVelocity = 520.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 460.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 68.0f, 90.0f);
	CameraBoom->ProbeSize = 18.0f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.0f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	CombatStateComp = CreateDefaultSubobject<UCombatStateComponent>(TEXT("CombatStateComp"));
	PostureComp = CreateDefaultSubobject<UPostureComponent>(TEXT("PostureComp"));
	WeaponTraceComp = CreateDefaultSubobject<UWeaponTraceComponent>(TEXT("WeaponTraceComp"));
	InputBufferComp = CreateDefaultSubobject<UInputBufferComponent>(TEXT("InputBufferComp"));
	MotionWarpingComp = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComp"));
	ProstheticComp = CreateDefaultSubobject<UProstheticComponent>(TEXT("ProstheticComp"));
	GrappleComp = CreateDefaultSubobject<UGrappleComponent>(TEXT("GrappleComp"));

	KatanaMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KatanaMeshComp"));
	KatanaMeshComp->SetupAttachment(GetMesh(), TEXT("weapon_base"));
	KatanaMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WarHammerMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarHammerMeshComp"));
	WarHammerMeshComp->SetupAttachment(GetMesh(), TEXT("FX_Sword_Bottom"));
	WarHammerMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WarHammerMeshComp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	WarHammerMeshComp->SetHiddenInGame(true, true);
	WarHammerMeshComp->SetVisibility(false, true);

	BattleAxeMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BattleAxeMeshComp"));
	BattleAxeMeshComp->SetupAttachment(GetMesh(), TEXT("FX_Sword_Bottom"));
	BattleAxeMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BattleAxeMeshComp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	BattleAxeMeshComp->SetHiddenInGame(true, true);
	BattleAxeMeshComp->SetVisibility(false, true);

	auto MakeGearComp = [&](const TCHAR* Name, FName SocketName) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(GetMesh(), SocketName);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		return Comp;
	};
	ScabbardMeshComp = MakeGearComp(TEXT("ScabbardMeshComp"), TEXT("pelvis"));
	HeadgearMeshComp = MakeGearComp(TEXT("HeadgearMeshComp"), TEXT("head"));
	BackGearMeshComp = MakeGearComp(TEXT("BackGearMeshComp"), TEXT("spine_03"));
	LeftPauldronComp = MakeGearComp(TEXT("LeftPauldronComp"), TEXT("upperarm_l"));
	RightPauldronComp = MakeGearComp(TEXT("RightPauldronComp"), TEXT("upperarm_r"));

	VisualBodyMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("VisualBodyMesh"));
	VisualBodyMesh->SetupAttachment(GetMesh());
	VisualBodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualBodyMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	VisualBodyMesh->bReceivesDecals = true;
}

void AAshboundCharacter::FellOutOfWorld(const UDamageType& DmgType)
{
	if (GetWorld() && IsPlayerControlled())
	{
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			const FVector Start = It->GetActorLocation();
			FHitResult Ground;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(FallRecovery), false, this);
			if (!GetWorld()->LineTraceSingleByChannel(Ground, Start + FVector(0, 0, 100), Start - FVector(0, 0, 500), ECC_Pawn, Params)) { continue; }
			FVector SafeLocation = Ground.ImpactPoint + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f);
			const FRotator Rotation = It->GetActorRotation();
			if (GetWorld()->FindTeleportSpot(this, SafeLocation, Rotation) && TeleportTo(SafeLocation, Rotation, false, true))
			{
				GetCharacterMovement()->StopMovementImmediately();
				if (Controller) { Controller->SetControlRotation(Rotation); }
				return;
			}
		}
	}
	Super::FellOutOfWorld(DmgType);
}

void AAshboundCharacter::BeginPlay()
{
	Super::BeginPlay();
	LastRealTickWallTime = FPlatformTime::Seconds();
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	if (CombatStateComp)
	{
		CombatStateComp->OnCombatHitResolved.AddUniqueDynamic(this, &AAshboundCharacter::HandleOwnCombatHitResolved);
	}
	if (PostureComp)
	{
		BaseMaxHealth = PostureComp->MaxHealth;
		BaseMaxStamina = PostureComp->MaxStamina;
		BaseStaminaRegen = PostureComp->StaminaRegenPerSec;
	}
	// Preload all 4 armor skin meshes asynchronously so mid-game armor swaps never hitch!
	if (UAssetManager* AM = UAssetManager::GetIfInitialized())
	{
		TArray<FSoftObjectPath> ArmorPaths = {
			FSoftObjectPath(TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone.Greystone")),
			FSoftObjectPath(TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/Dragonlord/Meshes/Greystone_Dragonlord.Greystone_Dragonlord")),
			FSoftObjectPath(TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/Novaborn/Meshes/Greystone_Novaborn.Greystone_Novaborn")),
			FSoftObjectPath(TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/WhiteTiger/Meshes/Greystone_WhiteTiger.Greystone_WhiteTiger"))
		};
		ArmorPreloadHandle = AM->GetStreamableManager().RequestAsyncLoad(ArmorPaths, FStreamableDelegate());
	}
	if (WarHammerMeshComp)
	{
		if (GetMesh() && GetMesh()->DoesSocketExist(TEXT("FX_Sword_Bottom")))
		{
			WarHammerMeshComp->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("FX_Sword_Bottom"));
		}
		if (!WarHammerMeshComp->GetStaticMesh())
		{
			if (UStaticMesh* HammerSM = Cast<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Ashbound/Meshes/SM_AshboundWarHammer.SM_AshboundWarHammer")).TryLoad()))
			{
				WarHammerMeshComp->SetStaticMesh(HammerSM);
			}
		}
	}
	if (BattleAxeMeshComp)
	{
		if (GetMesh() && GetMesh()->DoesSocketExist(TEXT("FX_Sword_Bottom")))
		{
			BattleAxeMeshComp->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("FX_Sword_Bottom"));
		}
		if (!BattleAxeMeshComp->GetStaticMesh())
		{
			if (UStaticMesh* AxeSM = Cast<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Ashbound/Meshes/SM_AshboundBattleAxe.SM_AshboundBattleAxe")).TryLoad()))
			{
				BattleAxeMeshComp->SetStaticMesh(AxeSM);
			}
		}
	}
	EquipArmor(EquippedArmor, /*bPlayAudio=*/false);
	EquipWeapon(GetEquippedWeapon(), /*bPlayAudio=*/false);
	ValidateInputBindings();
}

void AAshboundCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ActiveMount.IsValid())
	{
		ActiveMount->DismountRider(true, true);
		ActiveMount.Reset();
	}
	RestoreDeathblowTimeDilation();
	Super::EndPlay(EndPlayReason);
}

void AAshboundCharacter::RestoreDeathblowTimeDilation()
{
	if (bDeathblowSlowMoApplied)
	{
		bDeathblowSlowMoApplied = false;
		if (GetWorld())
		{
			UGameplayStatics::SetGlobalTimeDilation(GetWorld(), PreDeathblowTimeDilation);
		}
		PreDeathblowTimeDilation = 1.0f;
	}
}

void AAshboundCharacter::UpdateDeathblowCutsceneCamera(float RealDelta)
{
	if (!CombatStateComp || !CameraBoom || !FollowCamera)
	{
		return;
	}
	const bool bInDeathblow = CombatStateComp->IsPerformingDeathblow();
	if (!bInDeathblow)
	{
		if (bDeathblowCameraActive)
		{
			bDeathblowCameraActive = false;
			bDeathblowImpactPunchDone = false;
			RestoreDeathblowTimeDilation();
			bRestoreCameraLagNextTick = bPreDeathblowCameraLag;
		}
		return;
	}

	const float T = CombatStateComp->GetDeathblowElapsedRealTime();
	if (!bDeathblowCameraActive)
	{
		bDeathblowCameraActive = true;
		bDeathblowImpactPunchDone = false;
		DeathblowBaseArm = CameraBoom->TargetArmLength;
		DeathblowBaseFOV = FollowCamera->FieldOfView;
		DeathblowBaseOffset = CameraBoom->SocketOffset;
		bPreDeathblowCameraLag = CameraBoom->bEnableCameraLag;
		CameraBoom->bEnableCameraLag = false;

		FVector PairDir = GetActorForwardVector().GetSafeNormal2D();
		if (const AActor* Victim = CombatStateComp->GetActiveDeathblowVictim())
		{
			const FVector ToVictim = (Victim->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (!ToVictim.IsNearlyZero())
			{
				PairDir = ToVictim;
			}
		}
		// Start on a heroic 3/4 side profile perpendicular to the attacker->victim clash axis.
		DeathblowOrbitStartYaw = PairDir.Rotation().Yaw - 78.0f;
	}

	// Micro slow-motion beat right on blade impact (~0.50s..0.74s real time).
	if (T >= 0.50f && !bDeathblowImpactPunchDone)
	{
		bDeathblowImpactPunchDone = true;
		ImpactFOVPunch = -10.5f;
		if (GetWorld())
		{
			PreDeathblowTimeDilation = UGameplayStatics::GetGlobalTimeDilation(GetWorld());
			UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 0.28f);
			bDeathblowSlowMoApplied = true;
		}
	}
	else if (bDeathblowSlowMoApplied && T >= 0.74f)
	{
		RestoreDeathblowTimeDilation();
	}

	float TargetArm = DeathblowBaseArm;
	float TargetFOV = DeathblowBaseFOV;
	float TargetPitch = -4.0f;
	float OrbitOffsetYaw = 0.0f;
	FVector TargetSocketOffset(0.0f, 18.0f, 20.0f);

	if (T < 0.50f)
	{
		// Phase 1: Dramatic zoom-in & low-angle hero framing pushing around the pair (never clips silhouettes!).
		const float A = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(T / 0.50f, 0.0f, 1.0f), 2.0f);
		TargetArm = FMath::Lerp(DeathblowBaseArm, 330.0f, A);
		TargetFOV = FMath::Lerp(DeathblowBaseFOV, 60.0f, A);
		TargetPitch = FMath::Lerp(-14.0f, -6.5f, A);
		OrbitOffsetYaw = FMath::Lerp(0.0f, 52.0f, A);
		TargetSocketOffset = FMath::Lerp(DeathblowBaseOffset, FVector(0.0f, 38.0f, 40.0f), A);
	}
	else if (T < 0.96f)
	{
		// Phase 2: Slow-mo impact tight punch followed by sweeping orbital reveal.
		const float A = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp((T - 0.50f) / 0.46f, 0.0f, 1.0f), 1.8f);
		const float Punch = (T < 0.64f) ? FMath::Lerp(330.0f, 305.0f, (T - 0.50f) / 0.14f) : FMath::Lerp(305.0f, 375.0f, (T - 0.64f) / 0.32f);
		TargetArm = Punch;
		TargetFOV = FMath::Lerp(58.0f, 68.0f, A) + ImpactFOVPunch * 0.45f;
		TargetPitch = FMath::Lerp(-6.5f, -11.5f, A);
		OrbitOffsetYaw = FMath::Lerp(52.0f, 140.0f, A);
		TargetSocketOffset = FVector(0.0f, 42.0f, 44.0f);
	}
	else
	{
		// Phase 3: Smooth arc out and release cleanly behind attacker.
		const float A = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp((T - 0.96f) / 0.56f, 0.0f, 1.0f), 2.0f);
		TargetArm = FMath::Lerp(375.0f, 460.0f, A);
		TargetFOV = FMath::Lerp(68.0f, 86.0f, A);
		TargetPitch = FMath::Lerp(-11.5f, -15.0f, A);
		OrbitOffsetYaw = FMath::Lerp(140.0f, 182.0f, A);
		TargetSocketOffset = FMath::Lerp(FVector(0.0f, 42.0f, 44.0f), DeathblowBaseOffset, A);
	}

	const float Alpha = FMath::Clamp(RealDelta * 14.0f, 0.0f, 1.0f);
	CameraBoom->TargetArmLength = FMath::Lerp(CameraBoom->TargetArmLength, TargetArm, Alpha);
	CameraBoom->SocketOffset = FMath::Lerp(CameraBoom->SocketOffset, TargetSocketOffset, Alpha);
	ImpactFOVPunch = FMath::FInterpTo(ImpactFOVPunch, 0.0f, RealDelta, 9.0f);
	FollowCamera->SetFieldOfView(FMath::Lerp(FollowCamera->FieldOfView, TargetFOV, Alpha));

	if (AController* Ctrl = GetController())
	{
		const FRotator DesiredRot(TargetPitch, DeathblowOrbitStartYaw + OrbitOffsetYaw, 0.0f);
		Ctrl->SetControlRotation(FMath::RInterpTo(Ctrl->GetControlRotation(), DesiredRot, RealDelta, 12.0f));
	}
}

void AAshboundCharacter::HandleOwnCombatHitResolved(EResolveHitOutcome Outcome, AActor* Attacker, FVector HitLocation)
{
	if (Outcome == EResolveHitOutcome::Deflected)
	{
		ImpactFOVPunch = -5.5f;
	}
	else if (Outcome == EResolveHitOutcome::MikiriCountered || Outcome == EResolveHitOutcome::JumpKickCountered)
	{
		ImpactFOVPunch = -8.5f;
	}
	else if (Outcome == EResolveHitOutcome::Hit)
	{
		ImpactFOVPunch = 3.5f;
	}
}

void AAshboundCharacter::ValidateInputBindings() const
{
	if (!GEngine)
	{
		return;
	}
	TArray<FString> Missing;
	if (!AttackAction) Missing.Add(TEXT("AttackAction"));
	if (!GuardAction) Missing.Add(TEXT("GuardAction"));
	if (!DodgeAction) Missing.Add(TEXT("DodgeAction"));
	if (!LockOnAction) Missing.Add(TEXT("LockOnAction"));
	if (!HealAction) Missing.Add(TEXT("HealAction"));

	if (Missing.Num() > 0)
	{
		const FString Msg = FString::Printf(
			TEXT("[Ashbound] %s missing EnhancedInput actions in Blueprint: %s"),
			*GetNameSafe(this),
			*FString::Join(Missing, TEXT(", ")));
		UE_LOG(LogAshbound, Warning, TEXT("%s"), *Msg);
		GEngine->AddOnScreenDebugMessage(-1, 8.0f, FColor::Yellow, Msg);
	}
}

void AAshboundCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double NowWall = FPlatformTime::Seconds();
	const float RealDelta = (LastRealTickWallTime > 0.0) ? FMath::Clamp(static_cast<float>(NowWall - LastRealTickWallTime), 0.001f, 0.05f) : FMath::Clamp(DeltaSeconds, 0.001f, 0.05f);
	LastRealTickWallTime = NowWall;
	if (bRestoreCameraLagNextTick && CameraBoom)
	{
		CameraBoom->bEnableCameraLag = true;
		bRestoreCameraLagNextTick = false;
	}
	const bool bIsDead = CombatStateComp && CombatStateComp->HasTag(AshboundTags::Status_Dead);
	if (bIsDead && LockedTarget.IsValid())
	{
		ClearLockOn();
	}
	const bool bExplorationWorld = GetWorld() && UWorld::RemovePIEPrefix(GetWorld()->GetMapName()).Contains(TEXT("L_AshboundWorld"));
	if (bExplorationWorld && IsPlayerControlled())
	{
		ExplorationGroundCheckTimer -= DeltaSeconds;
		if (ExplorationGroundCheckTimer <= 0.f)
		{
			ExplorationGroundCheckTimer = 0.25f;
			const FVector P = GetActorLocation();
			FCollisionQueryParams Query(SCENE_QUERY_STAT(ExplorationRecovery), false, this);
			FHitResult Ground;
			const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			if (GetCharacterMovement()->IsMovingOnGround() && GetWorld()->LineTraceSingleByChannel(Ground, P, P - FVector(0,0,HalfHeight + 100.f), ECC_Pawn, Query))
			{
				LastExplorationSafeTransform = GetActorTransform();
				bHasExplorationSafeTransform = true;
			}
			else if (GetCharacterMovement()->IsFalling())
			{
				const bool bSurfaceAbove = GetWorld()->LineTraceSingleByChannel(Ground, P + FVector(0,0,3000), P - FVector(0,0,1000), ECC_Pawn, Query) && Ground.ImpactPoint.Z > P.Z + 100.f;
				if ((bSurfaceAbove || P.Z < -15000.f) && !bHasExplorationSafeTransform)
				{
					for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
					{
						const FVector Start = It->GetActorLocation();
						if (!GetWorld()->LineTraceSingleByChannel(Ground, Start + FVector(0,0,500), Start - FVector(0,0,3000), ECC_Pawn, Query)) { continue; }
						FVector Safe = Ground.ImpactPoint + FVector(0,0,HalfHeight + 5.f);
						if (GetWorld()->FindTeleportSpot(this, Safe, It->GetActorRotation()) && TeleportTo(Safe, It->GetActorRotation(), false, false))
						{
							GetCharacterMovement()->StopMovementImmediately();
							break;
						}
					}
				}
				else if (bSurfaceAbove || P.Z < -15000.f)
				{
					FVector Safe = LastExplorationSafeTransform.GetLocation();
					const FRotator Rot = LastExplorationSafeTransform.Rotator();
					if (GetWorld()->FindTeleportSpot(this, Safe, Rot) && TeleportTo(Safe, Rot, false, false))
					{
						GetCharacterMovement()->StopMovementImmediately();
						UE_LOG(LogTemp, Warning, TEXT("[Exploration] Recovered from invalid ground at %s"), *P.ToString());
					}
				}
			}
		}
	}
	// The compact arena uses a different elevation range.
	if (!bExplorationWorld && GetActorLocation().Z < -320.0f)
	{
		FVector SafeLoc(-1620.0f, 0.0f, 110.0f);
		const FRotator RescueRot = FRotator::ZeroRotator;
		if (UWorld* World = GetWorld(); World && World->FindTeleportSpot(this, SafeLoc, RescueRot))
		{
			const bool bHadLag = CameraBoom && CameraBoom->bEnableCameraLag;
			if (CameraBoom) { CameraBoom->bEnableCameraLag = false; }
			if (TeleportTo(SafeLoc, RescueRot, false, false))
			{
				if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
				{
					MoveComp->StopMovementImmediately();
				}
				bRestoreCameraLagNextTick = bHadLag;
			}
			else if (CameraBoom)
			{
				CameraBoom->bEnableCameraLag = bHadLag;
			}
		}
	}
	const bool bDeadOrBroken = bIsDead || (CombatStateComp && CombatStateComp->HasTag(AshboundTags::Status_PostureBroken));
	const bool bCancelHeavyCharge = CombatStateComp && (
		CombatStateComp->HasTag(AshboundTags::Status_HitStun) ||
		CombatStateComp->HasTag(AshboundTags::Action_Dodging) ||
		CombatStateComp->HasTag(AshboundTags::Action_Healing) ||
		CombatStateComp->HasTag(AshboundTags::Action_Deathblow) ||
		CombatStateComp->HasTag(AshboundTags::Action_Grappling));
	if (bCancelHeavyCharge)
	{
		bChargingHeavy = false;
	}
	if (bDeadOrBroken)
	{
		bGuardInputHeld = false;
		bChargingHeavy = false;
		if (bIsSprinting)
		{
			OnSprintEnd();
		}
	}
	else if (bChargingHeavy && CombatStateComp && !CombatStateComp->bEnableSekiroDeflect && GetWorld())
	{
		// Auto-release Charged Heavy (R2) once fully charged after 0.50s!
		if ((GetWorld()->GetTimeSeconds() - HeavyChargeStartWorldTime) >= 0.50)
		{
			bChargingHeavy = false;
			CombatStateComp->TryStartHeavyAttack(/*bCharged=*/true);
		}
	}
	else if (bGuardInputHeld && CombatStateComp && CombatStateComp->bEnableSekiroDeflect)
	{
		CombatStateComp->TryResumeHeldGuard();
	}
	UpdateDeathblowCutsceneCamera(RealDelta);
	// Crisp procedural footstep SFX synchronized with ground velocity (zero montage edits required!)
	if (!ActiveMount.IsValid() && !bIsDead && !bInventoryOpen && IsLocallyControlled() && GetWorld() && CombatStateComp && CombatStateComp->FeedbackData &&
		(CombatStateComp->FeedbackData->FootstepSFX || CombatStateComp->FeedbackData->FootstepStoneSFX ||
		 CombatStateComp->FeedbackData->FootstepDirtSFX || CombatStateComp->FeedbackData->FootstepWoodSFX ||
		 CombatStateComp->FeedbackData->FootstepFoliageSFX))
	{
		if (const UCharacterMovementComponent* MoveComp = GetCharacterMovement(); MoveComp && !MoveComp->IsFalling())
		{
			const float Speed2D = GetVelocity().Size2D();
			if (Speed2D > 85.0f && !CombatStateComp->HasTag(AshboundTags::Action_Dodging))
			{
				const float StepInterval = (Speed2D > 580.0f) ? 0.27f : 0.41f;
				FootstepTimer += DeltaSeconds;
				if (FootstepTimer >= StepInterval)
				{
					FootstepTimer = 0.0f;
					const FVector FootStart = GetActorLocation() - FVector(0.0f, 0.0f, 60.0f);
					const FVector FootEnd = FootStart - FVector(0.0f, 0.0f, 65.0f);
					FHitResult StepHit;
					FCollisionQueryParams StepParams(SCENE_QUERY_STAT(AshboundFootstepSurf), false, this);
					StepParams.bReturnPhysicalMaterial = true;
					const UCombatFeedbackDataAsset* FB = CombatStateComp->FeedbackData.Get();
					USoundBase* StepSound = FB->FootstepStoneSFX ? FB->FootstepStoneSFX.Get() : FB->FootstepSFX.Get();
					if (GetWorld()->LineTraceSingleByChannel(StepHit, FootStart, FootEnd, ECC_Visibility, StepParams))
					{
						if (const UPhysicalMaterial* PM = StepHit.PhysMaterial.Get())
						{
							const FString PMName = PM->GetName();
							if (PMName.Contains(TEXT("Dirt")) && FB->FootstepDirtSFX) { StepSound = FB->FootstepDirtSFX.Get(); }
							else if (PMName.Contains(TEXT("Wood")) && FB->FootstepWoodSFX) { StepSound = FB->FootstepWoodSFX.Get(); }
							else if (PMName.Contains(TEXT("Undergrowth")) && FB->FootstepFoliageSFX) { StepSound = FB->FootstepFoliageSFX.Get(); }
							else if (PMName.Contains(TEXT("Cobblestone")) && FB->FootstepStoneSFX) { StepSound = FB->FootstepStoneSFX.Get(); }
						}
					}
					if (StepSound)
					{
						UGameplayStatics::PlaySoundAtLocation(
							GetWorld(),
							StepSound,
							GetActorLocation() - FVector(0.0f, 0.0f, 92.0f),
							(Speed2D > 580.0f ? 0.28f : 0.22f) * CombatStateComp->SFXVolumeScale,
							FMath::FRandRange(0.92f, 1.04f),
							0.0f,
							FB->FootstepAttenuation.Get());
					}
				}
			}
			else
			{
				FootstepTimer = 0.18f;
			}
		}
	}
	// Thread-safe FootIK + upper-body breath + Torrent rider seating pose update executed strictly on game thread!
	if (GetMesh())
	{
		if (UAshboundAnimInstance* AnimInst = Cast<UAshboundAnimInstance>(GetMesh()->GetAnimInstance()))
		{
			if (AAshboundHorseMount* Horse = ActiveMount.Get())
			{
				const bool bAttackingNow = CombatStateComp && CombatStateComp->HasTag(AshboundTags::Action_Attacking);
				AnimInst->SetMountedPoseState(true, Horse->GetNormalizedSpeed(), Horse->GetRiderBankRoll(), Horse->GetRiderLeanPitch(), Horse->GetRiderGaitBob(), bAttackingNow);
			}
			else
			{
				AnimInst->SetMountedPoseState(false, 0.0f, 0.0f, 0.0f, 0.0f, false);
			}
			AnimInst->UpdateFootIKGameThread(DeltaSeconds);
		}
	}
	// Smooth boss fog-wall stride
	if (FogGateWalkRemaining > 0.0f && !ActiveMount.IsValid())
	{
		FogGateWalkRemaining = FMath::Max(0.0f, FogGateWalkRemaining - DeltaSeconds);
		AddMovementInput(GetActorForwardVector().GetSafeNormal2D(), 0.72f);
	}
	if (!bDeathblowCameraActive)
	{
		if (AAshboundHorseMount* Horse = ActiveMount.Get())
		{
			if (CameraBoom)
			{
				const bool bGallop = Horse->IsGalloping();
				CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, bGallop ? 645.0f : 565.0f, DeltaSeconds, 6.0f);
				CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, FVector(0.0f, 62.0f, 92.0f), DeltaSeconds, 6.0f);
			}
			if (FollowCamera)
			{
				const float TargetFOV = Horse->IsGalloping() ? 100.0f : 92.0f;
				FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFOV, DeltaSeconds, 7.0f));
			}
		}
		else
		{
			UpdateLockOnCamera(DeltaSeconds);
			UpdateMovementOrientation(DeltaSeconds);
			EnforceMeleeCapsuleSeparation(DeltaSeconds);
			if (CameraBoom)
			{
				const bool bLockedBoss = LockedTarget.IsValid() && Cast<AAshboundBossCharacter>(LockedTarget.Get()) != nullptr;
				const bool bHeavyWindup = bChargingHeavy || (CombatStateComp && CombatStateComp->HasTag(AshboundTags::Action_Attacking) && GetEquippedWeapon() != EPlayerWeaponType::Sword);
				const float TargetArm = (bLockedBoss ? 595.0f : (LockedTarget.IsValid() ? 515.0f : 460.0f)) + (bHeavyWindup ? 32.0f : 0.0f);
				const FVector TargetOffset = bLockedBoss
					? FVector(0.0f, 102.0f, 134.0f)
					: (LockedTarget.IsValid() ? FVector(0.0f, 90.0f, 114.0f) : FVector(0.0f, 68.0f, 90.0f));
				CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArm, DeltaSeconds, 7.5f);
				CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, TargetOffset, DeltaSeconds, 7.5f);
			}
			if (FollowCamera)
			{
				ImpactFOVPunch = FMath::FInterpTo(ImpactFOVPunch, 0.0f, DeltaSeconds, 11.0f);
				const float TargetFOV = (LockedTarget.IsValid() ? 86.0f : (bIsSprinting ? 95.0f : 90.0f)) + ImpactFOVPunch;
				FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFOV, DeltaSeconds, 10.0f));
			}
		}
	}
}

void AAshboundCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (JumpAction)
		{
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AAshboundCharacter::DoJumpStart);
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AAshboundCharacter::DoJumpEnd);
		}
		if (MoveAction)
		{
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AAshboundCharacter::Move);
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &AAshboundCharacter::ClearMoveInput);
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Canceled, this, &AAshboundCharacter::ClearMoveInput);
		}
		if (LookAction)
		{
			EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AAshboundCharacter::Look);
		}
		if (MouseLookAction)
		{
			EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AAshboundCharacter::Look);
		}
		if (SprintAction)
		{
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnSprintStart);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AAshboundCharacter::OnSprintEnd);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AAshboundCharacter::OnSprintEnd);
		}
		if (AttackAction)
		{
			EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnAttackPressed);
		}
		if (ChargedAttackAction)
		{
			EnhancedInputComponent->BindAction(ChargedAttackAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnChargedAttackPressed);
		}
		if (GuardAction)
		{
			EnhancedInputComponent->BindAction(GuardAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnGuardPressed);
			EnhancedInputComponent->BindAction(GuardAction, ETriggerEvent::Completed, this, &AAshboundCharacter::OnGuardReleased);
			EnhancedInputComponent->BindAction(GuardAction, ETriggerEvent::Canceled, this, &AAshboundCharacter::OnGuardReleased);
		}
		if (DodgeAction)
		{
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnDodgePressed);
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Completed, this, &AAshboundCharacter::OnDodgeReleased);
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Canceled, this, &AAshboundCharacter::OnDodgeReleased);
		}
		if (LockOnAction)
		{
			EnhancedInputComponent->BindAction(LockOnAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnLockOnPressed);
		}
		if (SwitchTargetAction)
		{
			EnhancedInputComponent->BindAction(SwitchTargetAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnSwitchTarget);
		}
		if (HealAction)
		{
			EnhancedInputComponent->BindAction(HealAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnHealPressed);
		}
		if (InteractAction)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnInteractPressed);
		}
		if (ProstheticAction)
		{
			EnhancedInputComponent->BindAction(ProstheticAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnProstheticPressed);
		}
		if (GrappleAction)
		{
			EnhancedInputComponent->BindAction(GrappleAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnGrapplePressed);
		}
		if (CombatArtAction)
		{
			EnhancedInputComponent->BindAction(CombatArtAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnCombatArtPressed);
		}
		if (CycleProstheticAction)
		{
			EnhancedInputComponent->BindAction(CycleProstheticAction, ETriggerEvent::Started, this, &AAshboundCharacter::OnCycleProstheticPressed);
		}
	}
	else
	{
		UE_LOG(LogAshbound, Error, TEXT("'%s' Failed to find EnhancedInputComponent!"), *GetNameSafe(this));
	}
}

void AAshboundCharacter::Move(const FInputActionValue& Value)
{
	LastMoveInput = Value.Get<FVector2D>();
	if (!LastMoveInput.IsNearlyZero())
	{
		if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController()))
		{
			AshPC->NotifyJourneyAction(EAshboundJourneyAction::Move);
		}
	}
	DoMove(LastMoveInput.X, LastMoveInput.Y);
}

void AAshboundCharacter::ClearMoveInput()
{
	LastMoveInput = FVector2D::ZeroVector;
	if (AAshboundHorseMount* Horse = ActiveMount.Get())
	{
		const FRotator CtrlRot = GetController() ? GetController()->GetControlRotation() : GetActorRotation();
		Horse->FeedMoveInput(0.0f, 0.0f, CtrlRot);
	}
}

void AAshboundCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

EPlayerWeaponType AAshboundCharacter::GetEquippedWeapon() const
{
	return CombatStateComp ? CombatStateComp->GetEquippedWeapon() : EPlayerWeaponType::Sword;
}

void AAshboundCharacter::EquipWeapon(EPlayerWeaponType NewWeapon, bool bPlayAudio)
{
	if (CombatStateComp)
	{
		CombatStateComp->SetEquippedWeapon(NewWeapon);
	}

	const bool bUseHammer = (NewWeapon == EPlayerWeaponType::WarHammer);
	const bool bUseAxe = (NewWeapon == EPlayerWeaponType::BattleAxe);
	const bool bHideNativeSword = (bUseHammer || bUseAxe);
	if (GetMesh())
	{
		// Hide Greystone's sword AND oversized back shield whenever wielding a 2H Hammer or Battle Axe
		// so the camera stays clear and silhouettes match the equipped weapon cleanly!
		for (const TCHAR* BoneName : { TEXT("sword_bottom"), TEXT("shield_inner"), TEXT("shield_outer") })
		{
			if (GetMesh()->GetBoneIndex(BoneName) != INDEX_NONE)
			{
				if (bHideNativeSword)
				{
					GetMesh()->HideBoneByName(BoneName, PBO_None);
				}
				else
				{
					GetMesh()->UnHideBoneByName(BoneName);
				}
			}
		}
	}
	if (WarHammerMeshComp)
	{
		WarHammerMeshComp->SetHiddenInGame(!bUseHammer, true);
		WarHammerMeshComp->SetVisibility(bUseHammer, true);
		if (bUseHammer && GetMesh() && GetMesh()->DoesSocketExist(TEXT("FX_Sword_Bottom")))
		{
			WarHammerMeshComp->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("FX_Sword_Bottom"));
			WarHammerMeshComp->SetRelativeLocation(FVector(0.0f, 0.0f, -12.0f));
			WarHammerMeshComp->SetRelativeRotation(FRotator(0.0f, 0.0f, 0.0f));
		}
	}
	if (BattleAxeMeshComp)
	{
		BattleAxeMeshComp->SetHiddenInGame(!bUseAxe, true);
		BattleAxeMeshComp->SetVisibility(bUseAxe, true);
		if (bUseAxe && GetMesh() && GetMesh()->DoesSocketExist(TEXT("FX_Sword_Bottom")))
		{
			BattleAxeMeshComp->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("FX_Sword_Bottom"));
			BattleAxeMeshComp->SetRelativeLocation(FVector(0.0f, 0.0f, -10.0f));
			// Flip 180 deg around Z haft so the curved cutting crescent faces forward toward the enemy!
			BattleAxeMeshComp->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));
		}
	}
	if (WeaponTraceComp)
	{
		WeaponTraceComp->SetActiveWeaponMesh(bUseHammer ? WarHammerMeshComp.Get() : (bUseAxe ? BattleAxeMeshComp.Get() : nullptr));
		WeaponTraceComp->FallbackBladeLength = bUseHammer ? 138.0f : (bUseAxe ? 130.0f : 120.0f);
	}

	if (bPlayAudio && GetWorld() && CombatStateComp && CombatStateComp->FeedbackData)
	{
		USoundBase* EquipSFX = bHideNativeSword
			? (CombatStateComp->FeedbackData->UIEquipHammerSFX ? CombatStateComp->FeedbackData->UIEquipHammerSFX.Get() : CombatStateComp->FeedbackData->UIEquipSFX.Get())
			: CombatStateComp->FeedbackData->UIEquipSFX.Get();
		if (EquipSFX)
		{
			UGameplayStatics::PlaySound2D(GetWorld(), EquipSFX, 0.85f * CombatStateComp->SFXVolumeScale, bUseAxe ? 0.96f : 1.0f);
		}
		if (UNiagaraSystem* Glint = CombatStateComp->FeedbackData->WallClankSparkVFX ? CombatStateComp->FeedbackData->WallClankSparkVFX.Get() : CombatStateComp->FeedbackData->ParryGlintVFX.Get())
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Glint, GetActorLocation() + GetActorForwardVector() * 42.0f + FVector(0.0f, 0.0f, 22.0f), FRotator::ZeroRotator, FVector(0.55f));
		}
	}
}

void AAshboundCharacter::EquipArmor(EPlayerArmorType NewArmor, bool bPlayAudio)
{
	EquippedArmor = NewArmor;
	const TCHAR* MeshPath = TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone.Greystone");
	float DmgTakenMult = 1.0f;
	float PostureTakenMult = 1.0f;
	float RollSpeedMult = 1.0f;
	float BonusHP = 0.0f;
	float StamRegenMult = 1.0f;

	switch (NewArmor)
	{
	case EPlayerArmorType::Dragonlord:
		MeshPath = TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/Dragonlord/Meshes/Greystone_Dragonlord.Greystone_Dragonlord");
		DmgTakenMult = 0.72f;
		PostureTakenMult = 0.75f;
		RollSpeedMult = 0.90f;
		BonusHP = 35.0f;
		StamRegenMult = 0.92f;
		break;
	case EPlayerArmorType::Novaborn:
		MeshPath = TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/Novaborn/Meshes/Greystone_Novaborn.Greystone_Novaborn");
		DmgTakenMult = 1.08f;
		PostureTakenMult = 1.05f;
		RollSpeedMult = 1.14f;
		BonusHP = 10.0f;
		StamRegenMult = 1.25f;
		break;
	case EPlayerArmorType::WhiteTiger:
		MeshPath = TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/WhiteTiger/Meshes/Greystone_WhiteTiger.Greystone_WhiteTiger");
		DmgTakenMult = 0.85f;
		PostureTakenMult = 0.88f;
		RollSpeedMult = 1.04f;
		BonusHP = 20.0f;
		StamRegenMult = 1.08f;
		break;
	default:
		break;
	}

	if (GetMesh())
	{
		if (USkeletalMesh* SkinMesh = Cast<USkeletalMesh>(FSoftObjectPath(MeshPath).TryLoad()))
		{
			UClass* PrevAnimClass = GetMesh()->GetAnimClass();
			GetMesh()->SetSkeletalMeshAsset(SkinMesh);
			GetMesh()->EmptyOverrideMaterials();
			if (PrevAnimClass)
			{
				GetMesh()->SetAnimInstanceClass(PrevAnimClass);
			}
		}
		// Re-apply weapon bone hiding & socket attachment after swapping skeletal mesh!
		EquipWeapon(GetEquippedWeapon(), /*bPlayAudio=*/false);
	}
	if (CombatStateComp)
	{
		CombatStateComp->SetArmorMultipliers(DmgTakenMult, PostureTakenMult, RollSpeedMult);
	}
	if (PostureComp)
	{
		const float VigorBonusHP = (VigorLevel - 1) * 15.0f;
		const float EndBonusStam = (EnduranceLevel - 1) * 12.0f;
		const float EndBonusRegen = (EnduranceLevel - 1) * 2.5f;
		PostureComp->MaxHealth = BaseMaxHealth + VigorBonusHP + BonusHP + (WorldRelic == EAshboundRelic::RootSeed ? 20.f : 0.f);
		PostureComp->MaxStamina = BaseMaxStamina + EndBonusStam + (WorldRelic == EAshboundRelic::EmberSeal ? 18.f : 0.f);
		PostureComp->StaminaRegenPerSec = (BaseStaminaRegen + EndBonusRegen) * StamRegenMult *
			(WorldRelic == EAshboundRelic::HollowLens ? 1.15f : 1.f);
		// Clamp cleanly without granting free heal exploits when swapping armor sets!
		PostureComp->ClampHealthToMax();
		PostureComp->ClampStaminaToMax();
	}
	if (bPlayAudio && GetWorld() && CombatStateComp && CombatStateComp->FeedbackData)
	{
		USoundBase* ArmorSFX = CombatStateComp->FeedbackData->UIEquipHammerSFX
			? CombatStateComp->FeedbackData->UIEquipHammerSFX.Get()
			: CombatStateComp->FeedbackData->UIEquipSFX.Get();
		if (ArmorSFX)
		{
			UGameplayStatics::PlaySound2D(GetWorld(), ArmorSFX, 0.72f * CombatStateComp->SFXVolumeScale, 1.02f);
		}
	}
}

void AAshboundCharacter::AddAshRunes(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	AshRunes += Amount;
	RecentAshGainAmount = Amount;
	RecentAshGainEndWorldTime = GetWorld() ? (GetWorld()->GetTimeSeconds() + 3.0) : 0.0;
	if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetController()))
	{
		PC->SavePlayerProgress();
	}
}

int32 AAshboundCharacter::GetRecentAshGain(float& OutRemainingAlpha) const
{
	OutRemainingAlpha = 0.0f;
	if (RecentAshGainAmount <= 0 || !GetWorld())
	{
		return 0;
	}
	const double Left = RecentAshGainEndWorldTime - GetWorld()->GetTimeSeconds();
	if (Left <= 0.0)
	{
		return 0;
	}
	OutRemainingAlpha = FMath::Clamp(static_cast<float>(Left / 3.0), 0.0f, 1.0f);
	return RecentAshGainAmount;
}

void AAshboundCharacter::SetWorldRelic(EAshboundRelic Relic)
{
	WorldRelic = AshboundRelicBit(Relic) ? Relic : EAshboundRelic::None;
	// Relics are represented via stats and the crisp HUD badge instead of a capsule-floating prop.
	if (RelicMesh)
	{
		RelicMesh->SetStaticMesh(nullptr);
		RelicMesh->SetHiddenInGame(true, true);
		RelicMesh->SetVisibility(false, true);
	}
	EquipArmor(EquippedArmor, false);
}

void AAshboundCharacter::ApplyStatLevels(int32 InVigor, int32 InEndurance, int32 InStrength, int32 InAshRunes)
{
	VigorLevel = FMath::Clamp(InVigor, 1, 99);
	EnduranceLevel = FMath::Clamp(InEndurance, 1, 99);
	StrengthLevel = FMath::Clamp(InStrength, 1, 99);
	AshRunes = FMath::Max(0, InAshRunes);
	if (CombatStateComp)
	{
		CombatStateComp->SetStrengthMultiplier(1.0f + (StrengthLevel - 1) * 0.05f);
	}
	EquipArmor(EquippedArmor, /*bPlayAudio=*/false);
}

bool AAshboundCharacter::TryLevelUpStat(int32 StatIdx)
{
	int32* TargetLevel = nullptr;
	switch (StatIdx)
	{
	case 0: TargetLevel = &VigorLevel; break;
	case 1: TargetLevel = &EnduranceLevel; break;
	case 2: TargetLevel = &StrengthLevel; break;
	default: return false;
	}
	if (*TargetLevel >= 99)
	{
		return false;
	}
	const int32 Cost = GetLevelUpCost();
	if (AshRunes < Cost)
	{
		return false;
	}
	*TargetLevel += 1;
	AshRunes -= Cost;
	ApplyStatLevels(VigorLevel, EnduranceLevel, StrengthLevel, AshRunes);
	if (PostureComp && PostureComp->IsAlive())
	{
		PostureComp->RestoreAll();
	}
	if (UWorld* World = GetWorld(); World && CombatStateComp && CombatStateComp->FeedbackData)
	{
		if (CombatStateComp->FeedbackData->LevelUpSFX)
		{
			UGameplayStatics::PlaySound2D(World, CombatStateComp->FeedbackData->LevelUpSFX, 0.90f * CombatStateComp->SFXVolumeScale, 1.0f);
		}
		if (CombatStateComp->FeedbackData->HammerSlamImpactVFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, CombatStateComp->FeedbackData->HammerSlamImpactVFX, GetActorLocation() - FVector(0.0f, 0.0f, 80.0f), FRotator::ZeroRotator, FVector(0.85f));
		}
	}
	if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetController()))
	{
		PC->NotifyJourneyAction(EAshboundJourneyAction::LevelUp);
		PC->SavePlayerProgress();
	}
	return true;
}

void AAshboundCharacter::SetInventoryOpen(bool bOpen)
{
	bInventoryOpen = bOpen;
	if (bOpen)
	{
		bGuardInputHeld = false;
		bChargingHeavy = false;
		ClearMoveInput();
		if (CombatStateComp)
		{
			CombatStateComp->StopGuard();
		}
		if (bIsSprinting)
		{
			OnSprintEnd();
		}
	}
}

void AAshboundCharacter::TriggerFogGateWalkThrough(float DurationSec)
{
	FogGateWalkRemaining = FMath::Clamp(DurationSec, 0.25f, 2.0f);
	ImpactFOVPunch = -7.5f;
}

void AAshboundCharacter::ResetExplorationSafeTransform()
{
	LastExplorationSafeTransform = GetActorTransform();
	bHasExplorationSafeTransform = true;
	ExplorationGroundCheckTimer = 0.25f;
}

void AAshboundCharacter::ToggleHorseMount()
{
	if (!GetWorld() || bInventoryOpen || bDeathblowCameraActive) { return; }
	if (CombatStateComp && (CombatStateComp->HasTag(AshboundTags::Status_Dead) || CombatStateComp->HasTag(AshboundTags::Status_PostureBroken)))
	{
		return;
	}
	if (ActiveMount.IsValid())
	{
		if (ActiveMount->DismountRider(true))
		{
			ActiveMount.Reset();
			bShiftGallopHeld = false;
			bCtrlGallopHeld = false;
		}
		return;
	}
	// Spawn armored warhorse cleanly beneath player's facing vector!
	FVector SpawnLoc = GetActorLocation();
	FHitResult Hit;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(HorseSpawn), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, SpawnLoc + FVector(0, 0, 140), SpawnLoc - FVector(0, 0, 260), ECC_WorldStatic, QP))
	{
		SpawnLoc.Z = Hit.ImpactPoint.Z + 98.0f;
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAshboundHorseMount* Horse = GetWorld()->SpawnActor<AAshboundHorseMount>(SpawnLoc, FRotator(0.0f, GetActorRotation().Yaw, 0.0f), SP);
	if (Horse)
	{
		bShiftGallopHeld = false;
		bCtrlGallopHeld = false;
		ActiveMount = Horse;
		Horse->MountRider(this);
	}
}

void AAshboundCharacter::TriggerHorseRear()
{
	if (ActiveMount.IsValid())
	{
		ActiveMount->TriggerRearFlourish();
	}
}

void AAshboundCharacter::DoMove(float Right, float Forward)
{
	if (!GetController() || !CombatStateComp)
	{
		return;
	}
	if (bInventoryOpen || bDeathblowCameraActive || CombatStateComp->HasTag(AshboundTags::Status_Dead) || CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
	{
		return;
	}

	if (AAshboundHorseMount* Horse = ActiveMount.Get())
	{
		Horse->FeedMoveInput(Right, Forward, GetController()->GetControlRotation());
		return;
	}

	const FRotator Rotation = GetController()->GetControlRotation();
	const FRotator YawRotation(0.0f, Rotation.Yaw, 0.0f);
	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	AddMovementInput(ForwardDirection, Forward);
	AddMovementInput(RightDirection, Right);
}

void AAshboundCharacter::DoLook(float Yaw, float Pitch)
{
	if (!GetController() || bDeathblowCameraActive || bInventoryOpen)
	{
		return;
	}
	if (!LockedTarget.IsValid())
	{
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AAshboundCharacter::DoJumpStart()
{
	if (bInventoryOpen || bDeathblowCameraActive || (CombatStateComp && (CombatStateComp->HasTag(AshboundTags::Status_Dead) || CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))))
	{
		return;
	}
	if (AAshboundHorseMount* Horse = ActiveMount.Get())
	{
		Horse->TriggerMountJump();
		return;
	}
	if (GetWorld())
	{
		for (TActorIterator<AAshboundSpiritSpring> It(GetWorld()); It; ++It)
		{
			if (It->TryLaunchActor(this)) { return; }
		}
	}
	Jump();
}

void AAshboundCharacter::DoJumpEnd()
{
	StopJumping();
}

void AAshboundCharacter::OnSprintStart()
{
	if (bInventoryOpen || (CombatStateComp && (CombatStateComp->HasTag(AshboundTags::Status_Dead) || CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))))
	{
		OnSprintEnd();
		return;
	}
	bIsSprinting = true;
	bCtrlGallopHeld = true;
	if (ActiveMount.IsValid())
	{
		ActiveMount->SetGallopHeld(bShiftGallopHeld || bCtrlGallopHeld);
		return;
	}
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = SprintSpeed;
	}
	if (CombatStateComp)
	{
		CombatStateComp->AddStatusTag(AshboundTags::Status_Sprinting);
	}
}

void AAshboundCharacter::OnSprintEnd()
{
	bIsSprinting = false;
	bCtrlGallopHeld = false;
	if (ActiveMount.IsValid())
	{
		ActiveMount->SetGallopHeld(bShiftGallopHeld || bCtrlGallopHeld);
	}
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = WalkSpeed;
	}
	if (CombatStateComp)
	{
		CombatStateComp->RemoveStatusTag(AshboundTags::Status_Sprinting);
	}
}

void AAshboundCharacter::OnAttackPressed()
{
	if (bInventoryOpen || !CombatStateComp || CombatStateComp->HasTag(AshboundTags::Status_Dead) || CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
	{
		return;
	}
	if (ActiveMount.IsValid())
	{
		ActiveMount->TriggerMountedSlash(true);
		return;
	}

	// Airborne attack executes v1.1 Jump-Kick against Sweep threats.
	if (const UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		if (MoveComp->IsFalling())
		{
			if (CombatStateComp->TryStartJumpKick())
			{
				if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::Attack); }
			}
			return;
		}
	}

	// Guard + LMB triggers Combat Art (Whirlwind Slash), like Sekiro.
	if (bGuardInputHeld)
	{
		if (CombatStateComp->TryStartCombatArt())
		{
			if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::Attack); }
		}
		return;
	}

	// Check if locked target OR any nearby enemy in range is Deathblow-eligible (posture broken or stealth backstab).
	AActor* DeathblowTarget = LockedTarget.Get();
	if (DeathblowTarget && CombatStateComp->TryStartDeathblow(DeathblowTarget))
	{
		if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController()))
		{
			AshPC->NotifyJourneyAction(EAshboundJourneyAction::Deathblow);
			AshPC->NotifyJourneyAction(EAshboundJourneyAction::Attack);
		}
		return;
	}
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		const float MaxDistSq = FMath::Square(CombatStateComp->DeathblowMaxRange);
		TArray<AAshboundEnemy*> Enemies;
		Reg->GetRegisteredEnemies(Enemies);
		for (AAshboundEnemy* EnemyActor : Enemies)
		{
			if (IsValid(EnemyActor) && EnemyActor != DeathblowTarget &&
				FVector::DistSquared(GetActorLocation(), EnemyActor->GetActorLocation()) <= MaxDistSq &&
				CombatStateComp->TryStartDeathblow(EnemyActor))
			{
				if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController()))
				{
					AshPC->NotifyJourneyAction(EAshboundJourneyAction::Deathblow);
					AshPC->NotifyJourneyAction(EAshboundJourneyAction::Attack);
				}
				return;
			}
		}
	}

	// Sprinting LMB unleashes Chasing Slice!
	if (bIsSprinting)
	{
		if (CombatStateComp->TryStartAttackById(TEXT("Player_SprintSlash")))
		{
			if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::Attack); }
			return;
		}
	}

	if (CombatStateComp->TryStartLightAttack())
	{
		if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::Attack); }
	}
}

void AAshboundCharacter::OnChargedAttackPressed()
{
	if (bInventoryOpen || !CombatStateComp || CombatStateComp->HasTag(AshboundTags::Status_Dead) || CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
	{
		return;
	}
	if (ActiveMount.IsValid())
	{
		ActiveMount->TriggerMountedSlash(true);
		return;
	}
	if (CombatStateComp->TryStartChargedThrust())
	{
		if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::Attack); }
	}
}

void AAshboundCharacter::OnGuardPressed()
{
	if (bInventoryOpen || !CombatStateComp)
	{
		return;
	}
	if (ActiveMount.IsValid())
	{
		ActiveMount->TriggerMountedSlash(false);
		return;
	}
	if (!CombatStateComp->bEnableSekiroDeflect)
	{
		// Pure Elden Ring mode: RMB charges Heavy Attack (R2) instead of Sekiro block/parry!
		if (!CombatStateComp->HasTag(AshboundTags::Status_Dead) && !CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
		{
			bChargingHeavy = true;
			HeavyChargeStartWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		}
		return;
	}
	bGuardInputHeld = true;
	CombatStateComp->TryStartGuard();
}

void AAshboundCharacter::OnGuardReleased()
{
	if (CombatStateComp && !CombatStateComp->bEnableSekiroDeflect)
	{
		const bool bInterrupted =
			CombatStateComp->HasTag(AshboundTags::Status_Dead) ||
			CombatStateComp->HasTag(AshboundTags::Status_PostureBroken) ||
			CombatStateComp->HasTag(AshboundTags::Status_HitStun) ||
			CombatStateComp->HasTag(AshboundTags::Action_Dodging) ||
			CombatStateComp->HasTag(AshboundTags::Action_Healing) ||
			CombatStateComp->HasTag(AshboundTags::Action_Deathblow) ||
			CombatStateComp->HasTag(AshboundTags::Action_Grappling);
		if (bInterrupted)
		{
			bChargingHeavy = false;
			return;
		}
		if (bChargingHeavy)
		{
			const bool bCharged = GetWorld() && ((GetWorld()->GetTimeSeconds() - HeavyChargeStartWorldTime) >= 0.34);
			bChargingHeavy = false;
			if (CombatStateComp->TryStartHeavyAttack(bCharged))
			{
				if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::Attack); }
			}
		}
		return;
	}
	bGuardInputHeld = false;
	if (CombatStateComp)
	{
		CombatStateComp->StopGuard();
	}
}

void AAshboundCharacter::OnDodgePressed()
{
	if (ActiveMount.IsValid())
	{
		if (!bInventoryOpen && CombatStateComp &&
			!CombatStateComp->HasTag(AshboundTags::Status_Dead) &&
			!CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
		{
			// Elden Ring ergonomics: LeftShift gallops on horseback, dodges on foot!
			bShiftGallopHeld = true;
			ActiveMount->SetGallopHeld(true);
		}
		return;
	}
	if (bInventoryOpen || !CombatStateComp ||
		CombatStateComp->HasTag(AshboundTags::Status_Dead) ||
		CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
	{
		return;
	}

	FVector DodgeDir = FVector::ZeroVector;
	if (!LastMoveInput.IsNearlyZero())
	{
		const FRotator YawRot = GetController() ? FRotator(0.0f, GetController()->GetControlRotation().Yaw, 0.0f) : FRotator(0.0f, GetActorRotation().Yaw, 0.0f);
		const FVector Fwd = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
		const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
		DodgeDir = (Fwd * LastMoveInput.Y + Right * LastMoveInput.X).GetSafeNormal2D();
	}
	if (DodgeDir.IsNearlyZero())
	{
		DodgeDir = GetPendingMovementInputVector().GetSafeNormal2D();
	}
	if (DodgeDir.IsNearlyZero())
	{
		DodgeDir = GetActorForwardVector().GetSafeNormal2D();
	}
	if (CombatStateComp->TryStartDodge(DodgeDir))
	{
		if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::Dodge); }
	}
}

void AAshboundCharacter::OnDodgeReleased()
{
	bShiftGallopHeld = false;
	if (ActiveMount.IsValid())
	{
		ActiveMount->SetGallopHeld(bShiftGallopHeld || bCtrlGallopHeld);
	}
}

void AAshboundCharacter::OnLockOnPressed()
{
	ToggleLockOn();
	if (LockedTarget.IsValid())
	{
		if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::LockOn); }
	}
}

void AAshboundCharacter::OnSwitchTarget(const FInputActionValue& Value)
{
	if (!LockedTarget.IsValid())
	{
		return;
	}
	const float Dir = Value.Get<float>();
	if (FMath::Abs(Dir) > 0.25f)
	{
		if (AActor* Next = FindBestLockOnTarget(Dir))
		{
			LockedTarget = Next;
			if (CombatStateComp)
			{
				CombatStateComp->SetCurrentTarget(Next);
			}
		}
	}
}

void AAshboundCharacter::OnHealPressed()
{
	if (!bInventoryOpen && CombatStateComp && !CombatStateComp->HasTag(AshboundTags::Status_Dead) && !CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
	{
		if (CombatStateComp->TryStartHeal())
		{
			if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::Heal); }
		}
	}
}

void AAshboundCharacter::OnInteractPressed()
{
	if (PostureComp && !PostureComp->IsAlive())
	{
		if (PostureComp->TryConsumeResurrection())
		{
			if (CombatStateComp)
			{
				CombatStateComp->NotifyResurrected();
			}
			return;
		}

		// No resurrection nodes left: respawn cleanly at nearest Sculptor's Idol if present.
		if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
		{
			TArray<ASculptorsIdol*> Idols;
			Reg->GetRegisteredIdols(Idols);
			ASculptorsIdol* NearestDiscoveredIdol = nullptr;
			float BestDiscoveredDistSq = FLT_MAX;
			ASculptorsIdol* NearestAnyIdol = nullptr;
			float BestAnyDistSq = FLT_MAX;
			for (ASculptorsIdol* Idol : Idols)
			{
				if (IsValid(Idol))
				{
					const float DistSq = FVector::DistSquared(GetActorLocation(), Idol->GetActorLocation());
					if (Idol->IsDiscovered() && DistSq < BestDiscoveredDistSq)
					{
						BestDiscoveredDistSq = DistSq;
						NearestDiscoveredIdol = Idol;
					}
					if (DistSq < BestAnyDistSq)
					{
						BestAnyDistSq = DistSq;
						NearestAnyIdol = Idol;
					}
				}
			}
			ASculptorsIdol* NearestIdol = NearestDiscoveredIdol ? NearestDiscoveredIdol : NearestAnyIdol;
			if (NearestIdol && GetWorld())
			{
				ClearLockOn();
				const FRotator RespawnRotation = NearestIdol->GetActorRotation();
				const auto TryRespawnAt = [this, &RespawnRotation](FVector Candidate) -> bool
				{
					return GetWorld() && GetWorld()->FindTeleportSpot(this, Candidate, RespawnRotation) && TeleportTo(Candidate, RespawnRotation, false, true);
				};

				if (CameraBoom)
				{
					CameraBoom->bEnableCameraLag = false;
				}
				const FVector PrimaryLoc = NearestIdol->GetActorLocation() + NearestIdol->GetActorForwardVector() * 140.0f + FVector(0.0f, 0.0f, 100.0f);
				const FVector FallbackLoc = NearestIdol->GetActorLocation() + FVector(0.0f, 0.0f, 105.0f);
				if (TryRespawnAt(PrimaryLoc) || TryRespawnAt(FallbackLoc))
				{
					bRestoreCameraLagNextTick = (CameraBoom != nullptr);
					NearestIdol->RestAtIdol(this);
					if (CombatStateComp)
					{
						CombatStateComp->NotifyResurrected();
					}
					if (Controller)
					{
						Controller->SetControlRotation(FRotator(-14.0f, RespawnRotation.Yaw, 0.0f));
					}
					if (APlayerController* PC = Cast<APlayerController>(GetController()))
					{
						if (PC->PlayerCameraManager)
						{
							PC->PlayerCameraManager->SetGameCameraCutThisFrame();
						}
					}
				}
				else if (CameraBoom)
				{
					CameraBoom->bEnableCameraLag = true;
					bRestoreCameraLagNextTick = false;
				}
				return;
			}
		}
		return;
	}

	if (!GetWorld())
	{
		return;
	}

	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		TArray<ASculptorsIdol*> Idols;
		Reg->GetRegisteredIdols(Idols);
		for (ASculptorsIdol* Idol : Idols)
		{
			if (IsValid(Idol) && FVector::Dist(GetActorLocation(), Idol->GetActorLocation()) <= Idol->InteractionRadius)
			{
				if (ActiveMount.IsValid()) { ToggleHorseMount(); }
				if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetController()))
				{
					PC->OpenGraceMenu(Idol);
				}
				else
				{
					Idol->RestAtIdol(this);
				}
				return;
			}
		}
	}
	for (TActorIterator<AAshboundInteractiveBell> It(GetWorld()); It; ++It)
	{
		if (It->CanInteract(this)) { It->TollBell(this); return; }
	}
	for (TActorIterator<AAshboundSignalBrazier> It(GetWorld()); It; ++It)
	{
		if (It->CanInteract(this)) { It->Ignite(this); return; }
	}
	for (TActorIterator<AAshboundLoreStone> It(GetWorld()); It; ++It)
	{
		if (It->CanInteract(this)) { It->ReadLore(this); return; }
	}
	if (ActiveMount.IsValid())
	{
		ToggleHorseMount();
	}
}

void AAshboundCharacter::OnProstheticPressed()
{
	if (bInventoryOpen)
	{
		return;
	}
	if (CombatStateComp && (CombatStateComp->HasTag(AshboundTags::Status_Dead) || CombatStateComp->HasTag(AshboundTags::Status_PostureBroken)))
	{
		return;
	}
	if (ProstheticComp)
	{
		ProstheticComp->TryUseActiveProsthetic(LockedTarget.Get());
	}
}

void AAshboundCharacter::OnCycleProstheticPressed()
{
	if (!bInventoryOpen && ProstheticComp)
	{
		ProstheticComp->CycleProsthetic();
	}
}

void AAshboundCharacter::OnCombatArtPressed()
{
	if (!bInventoryOpen && CombatStateComp && !CombatStateComp->HasTag(AshboundTags::Status_Dead) && !CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
	{
		CombatStateComp->TryStartCombatArt();
	}
}

void AAshboundCharacter::OnGrapplePressed()
{
	if (bInventoryOpen)
	{
		return;
	}
	if (CombatStateComp && (CombatStateComp->HasTag(AshboundTags::Status_Dead) || CombatStateComp->HasTag(AshboundTags::Status_PostureBroken)))
	{
		return;
	}
	if (GrappleComp)
	{
		GrappleComp->TryStartGrapple();
	}
}

void AAshboundCharacter::NotifyDanger_Implementation(const FVector& DangerLocation, AActor* DangerSource, EPerilousType PerilousType)
{
	if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetController())) { AshPC->NotifyJourneyAction(EAshboundJourneyAction::PerilousRead); }
	if (CombatStateComp)
	{
		CombatStateComp->BroadcastPerilousTelegraph(PerilousType, DangerSource);
	}
}

void AAshboundCharacter::NotifyIncomingAttack_Implementation(AActor* Attacker, FName AttackId, EPerilousType PerilousType, float StartupSec)
{
	if (CombatStateComp)
	{
		CombatStateComp->BroadcastIncomingAttackTelegraph(Attacker, AttackId, PerilousType, StartupSec);
	}
}

void AAshboundCharacter::ToggleLockOn()
{
	if (LockedTarget.IsValid())
	{
		ClearLockOn();
		return;
	}

	if (AActor* Target = FindBestLockOnTarget(0.0f))
	{
		LockedTarget = Target;
		OccludedSeconds = 0.0f;
		if (CombatStateComp)
		{
			CombatStateComp->SetCurrentTarget(Target);
			CombatStateComp->AddStatusTag(AshboundTags::Status_LockedOn);
		}
	}
}

void AAshboundCharacter::ClearLockOn()
{
	LockedTarget.Reset();
	OccludedSeconds = 0.0f;
	if (CombatStateComp)
	{
		CombatStateComp->SetCurrentTarget(nullptr);
		CombatStateComp->RemoveStatusTag(AshboundTags::Status_LockedOn);
	}
}

AActor* AAshboundCharacter::FindBestLockOnTarget(float ScreenDirBias) const
{
	if (!GetWorld())
	{
		return nullptr;
	}

	const APlayerController* PC = Cast<APlayerController>(GetController());
	TArray<AActor*> Candidates;
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		TArray<AAshboundEnemy*> Enemies;
		Reg->GetRegisteredEnemies(Enemies);
		for (AAshboundEnemy* E : Enemies) { Candidates.Add(E); }
	}
	// Also allow lock-on against real skeletal creature bosses & minions!
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AAshboundCreatureBoss> It(W); It; ++It)
		{
			if (IsValid(*It) && It->IsCreatureAlive()) { Candidates.Add(*It); }
		}
	}

	struct FCandidateTarget
	{
		AActor* Actor = nullptr;
		float ScreenX = 0.0f;
		float CenterScore = 0.0f;
	};
	TArray<FCandidateTarget> ValidTargets;
	const FVector MyLoc = GetActorLocation();

	for (AActor* Candidate : Candidates)
	{
		if (!IsValid(Candidate) || Candidate == this)
		{
			continue;
		}
		const UPostureComponent* TargetPosture = Candidate->FindComponentByClass<UPostureComponent>();
		if (!TargetPosture || !TargetPosture->IsAlive())
		{
			continue;
		}

		const float Dist = FVector::Dist(MyLoc, Candidate->GetActorLocation());
		if (Dist > LockOnRange)
		{
			continue;
		}

		float ScreenX = 0.0f;
		float CenterScore = Dist;
		if (PC)
		{
			FVector2D ScreenPos;
			int32 ViewW = 0, ViewH = 0;
			PC->GetViewportSize(ViewW, ViewH);
			if (!PC->ProjectWorldLocationToScreen(Candidate->GetActorLocation(), ScreenPos) ||
				ViewW <= 0 || ViewH <= 0 ||
				ScreenPos.X < 0.0f || ScreenPos.X > ViewW ||
				ScreenPos.Y < 0.0f || ScreenPos.Y > ViewH)
			{
				continue;
			}
			FHitResult VisHit;
			FCollisionQueryParams VisParams(SCENE_QUERY_STAT(AshboundLockOnVis), false, this);
			VisParams.AddIgnoredActor(Candidate);
			const FVector CamStart = FollowCamera ? FollowCamera->GetComponentLocation() : (MyLoc + FVector(0.0f, 0.0f, 55.0f));
			if (GetWorld()->LineTraceSingleByChannel(VisHit, CamStart, Candidate->GetActorLocation() + FVector(0.0f, 0.0f, 35.0f), ECC_Visibility, VisParams))
			{
				continue;
			}
			ScreenX = ScreenPos.X;
			CenterScore = FMath::Abs(ScreenPos.X - (ViewW * 0.5f)) + Dist * 0.25f;
		}
		ValidTargets.Add({Candidate, ScreenX, CenterScore});
	}

	if (ValidTargets.Num() == 0)
	{
		return nullptr;
	}

	if (FMath::Abs(ScreenDirBias) > 0.1f && LockedTarget.IsValid() && ValidTargets.Num() > 1)
	{
		ValidTargets.Sort([](const FCandidateTarget& A, const FCandidateTarget& B) { return A.ScreenX < B.ScreenX; });
		const int32 CurIdx = ValidTargets.IndexOfByPredicate([this](const FCandidateTarget& T) { return T.Actor == LockedTarget.Get(); });
		if (CurIdx != INDEX_NONE)
		{
			const int32 Step = (ScreenDirBias > 0.0f) ? 1 : -1;
			const int32 NextIdx = (CurIdx + Step + ValidTargets.Num()) % ValidTargets.Num();
			return ValidTargets[NextIdx].Actor;
		}
	}

	AActor* Best = nullptr;
	float BestScore = MAX_flt;
	for (const FCandidateTarget& T : ValidTargets)
	{
		if (T.CenterScore < BestScore && (FMath::Abs(ScreenDirBias) > 0.1f || T.Actor != LockedTarget.Get()))
		{
			BestScore = T.CenterScore;
			Best = T.Actor;
		}
	}
	return Best;
}

void AAshboundCharacter::UpdateLockOnCamera(float DeltaSeconds)
{
	if (!LockedTarget.IsValid() || !GetController() || !GetWorld())
	{
		return;
	}

	const UPostureComponent* TargetPosture = LockedTarget->FindComponentByClass<UPostureComponent>();
	if (!TargetPosture || !TargetPosture->IsAlive())
	{
		ClearLockOn();
		return;
	}

	const float Dist = FVector::Dist(GetActorLocation(), LockedTarget->GetActorLocation());
	if (Dist > LockOnRange * 1.35f)
	{
		ClearLockOn();
		return;
	}

	// Line-of-sight occlusion grace timer
	FHitResult LoSHit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AshboundLockOnLoS), false, this);
	Params.AddIgnoredActor(LockedTarget.Get());
	const FVector CamLoc = FollowCamera ? FollowCamera->GetComponentLocation() : GetActorLocation();
	const bool bBlocked = GetWorld() && GetWorld()->LineTraceSingleByChannel(
		LoSHit, CamLoc, LockedTarget->GetActorLocation() + FVector(0.0f, 0.0f, 50.0f), ECC_Visibility, Params);
	if (bBlocked)
	{
		OccludedSeconds += DeltaSeconds;
		if (OccludedSeconds >= LockOnLoSGraceSec)
		{
			ClearLockOn();
			return;
		}
	}
	else
	{
		OccludedSeconds = 0.0f;
	}

	const FVector ToTarget2D = (LockedTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector RightVec = FVector::CrossProduct(FVector::UpVector, ToTarget2D).GetSafeNormal();
	const FVector OverShoulderOrigin = GetActorLocation() + RightVec * 36.0f + FVector(0.0f, 0.0f, 44.0f);
	const FVector TargetAimLoc = LockedTarget->GetActorLocation() + FVector(0.0f, 0.0f, 38.0f);
	FRotator DesiredRot = (TargetAimLoc - OverShoulderOrigin).Rotation();
	// Maintain elevated downward Sekiro duel framing (-30 to -9 deg) so player never blocks enemy center-screen.
	DesiredRot.Pitch = FMath::ClampAngle(DesiredRot.Pitch - 7.0f, -30.0f, -9.0f);
	DesiredRot.Roll = 0.0f;

	const FRotator CurrentCtrl = GetController()->GetControlRotation();
	const FRotator SmoothCtrl = FMath::RInterpTo(CurrentCtrl, DesiredRot, DeltaSeconds, LockOnCameraInterpSpeed);
	GetController()->SetControlRotation(SmoothCtrl);
}

void AAshboundCharacter::UpdateMovementOrientation(float DeltaSeconds)
{
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	const bool bDeadOrBroken = CombatStateComp && (CombatStateComp->HasTag(AshboundTags::Status_Dead) || CombatStateComp->HasTag(AshboundTags::Status_PostureBroken));
	if (bDeadOrBroken)
	{
		bGuardInputHeld = false;
		if (bIsSprinting)
		{
			OnSprintEnd();
		}
		ClearMoveInput();
		MoveComp->bOrientRotationToMovement = false;
		return;
	}

	const bool bStrafeLocked = LockedTarget.IsValid() && !bIsSprinting;
	const bool bGuarding = CombatStateComp && CombatStateComp->HasTag(AshboundTags::Action_Guarding);
	const bool bDodging = CombatStateComp && CombatStateComp->HasTag(AshboundTags::Action_Dodging);
	MoveComp->bOrientRotationToMovement = !bStrafeLocked && !bGuarding && !bDodging;

	if (bDodging)
	{
		// Keep roll facing aligned with DodgeWorldDir mid-roll so directional rolls look authentic!
		return;
	}
	if (bStrafeLocked)
	{
		FVector ToTarget = LockedTarget->GetActorLocation() - GetActorLocation();
		ToTarget.Z = 0.0f;
		if (!ToTarget.IsNearlyZero())
		{
			const FRotator DesiredActorRot(0.0f, ToTarget.Rotation().Yaw, 0.0f);
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), DesiredActorRot, DeltaSeconds, 14.0f));
		}
	}
	else if (bGuarding && GetController())
	{
		const FRotator DesiredActorRot(0.0f, GetController()->GetControlRotation().Yaw, 0.0f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), DesiredActorRot, DeltaSeconds, 16.0f));
	}
}

void AAshboundCharacter::EnforceMeleeCapsuleSeparation(float DeltaSeconds)
{
	if (!GetWorld() || !PostureComp || !PostureComp->IsAlive() || (GrappleComp && GrappleComp->IsGrappling()))
	{
		return;
	}
	if (CombatStateComp && (CombatStateComp->IsPerformingDeathblow() || CombatStateComp->HasTag(AshboundTags::Status_Dead)))
	{
		return;
	}
	// Accumulate a bounded horizontal separation vector across nearby living duelists so bodies never fuse.
	const FVector MyLoc = GetActorLocation();
	TArray<AActor*> Enemies;
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		TArray<AAshboundEnemy*> RegEnemies;
		Reg->GetRegisteredEnemies(RegEnemies);
		for (AAshboundEnemy* E : RegEnemies) { Enemies.Add(E); }
	}
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AAshboundCreatureBoss> It(W); It; ++It)
		{
			if (IsValid(*It) && It->IsCreatureAlive()) { Enemies.Add(*It); }
		}
	}
	FVector AccumulatedPush = FVector::ZeroVector;
	for (AActor* Enemy : Enemies)
	{
		const UPostureComponent* EnemyPosture = IsValid(Enemy) ? Enemy->FindComponentByClass<UPostureComponent>() : nullptr;
		const UCombatStateComponent* EnemyState = IsValid(Enemy) ? Enemy->FindComponentByClass<UCombatStateComponent>() : nullptr;
		if (!IsValid(Enemy) || !EnemyPosture || !EnemyPosture->IsAlive() || (EnemyState && EnemyState->HasTag(AshboundTags::Status_Dead)))
		{
			continue;
		}
		const FVector Delta = MyLoc - Enemy->GetActorLocation();
		const float Dist2D = Delta.Size2D();
		const float HeightDiff = FMath::Abs(Delta.Z);
		const float MinSeparation = 128.0f;
		if (Dist2D < MinSeparation && HeightDiff < 175.0f)
		{
			FVector PushDir = FVector(Delta.X, Delta.Y, 0.0f).GetSafeNormal();
			if (PushDir.IsNearlyZero())
			{
				PushDir = -GetActorForwardVector().GetSafeNormal2D();
			}
			AccumulatedPush += PushDir * (MinSeparation - Dist2D);
		}
	}
	if (!AccumulatedPush.IsNearlyZero())
	{
		const float StepScale = FMath::Clamp(DeltaSeconds * 10.0f, 0.1f, 0.55f);
		const FVector BoundedStep = AccumulatedPush.GetClampedToMaxSize(48.0f) * StepScale;
		AddActorWorldOffset(BoundedStep, true);
	}
}
