#include "Mount/AshboundHorseMount.h"
#include "AshboundCharacter.h"
#include "AI/AshboundCreatureBoss.h"
#include "AI/AshboundEnemy.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace1D.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "World/AshboundInteractables.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

AAshboundHorseMount::AAshboundHorseMount()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(54.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> HorseMesh(TEXT("/Game/Ashbound/Mounts/Warhorse/SK_Warhorse.SK_Warhorse"));
	if (HorseMesh.Succeeded()) { GetMesh()->SetSkeletalMesh(HorseMesh.Object); }

	static ConstructorHelpers::FObjectFinder<UAnimSequence> AIdle(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Idle.AS_Horse_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AWalk(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Walk.AS_Horse_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ATrot(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Trot.AS_Horse_Trot"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ACanter(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Canter.AS_Horse_Canter"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AGallop(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Gallop.AS_Horse_Gallop"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AJStart(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_JumpStart.AS_Horse_JumpStart"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AJAir(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_JumpAir.AS_Horse_JumpAir"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AJLand(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_JumpLand.AS_Horse_JumpLand"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ARear(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Rear.AS_Horse_Rear"));
	if (AIdle.Succeeded())   { AnimIdle = AIdle.Object; }
	if (AWalk.Succeeded())   { AnimWalk = AWalk.Object; }
	if (ATrot.Succeeded())   { AnimTrot = ATrot.Object; }
	if (ACanter.Succeeded()) { AnimCanter = ACanter.Object; }
	if (AGallop.Succeeded()) { AnimGallop = AGallop.Object; }
	if (AJStart.Succeeded()) { AnimJumpStart = AJStart.Object; }
	if (AJAir.Succeeded())   { AnimJumpAir = AJAir.Object; }
	if (AJLand.Succeeded())  { AnimJumpLand = AJLand.Object; }
	if (ARear.Succeeded())   { AnimRear = ARear.Object; }

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Embers(TEXT("/Game/Ashbound/VFX/NS_AshEmbers.NS_AshEmbers"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Dust(TEXT("/Game/Ashbound/VFX/NS_DodgeDust.NS_DodgeDust"));
	static ConstructorHelpers::FObjectFinder<UBlendSpace1D> LocoBS(TEXT("/Game/Ashbound/Mounts/Warhorse/BS_Warhorse_Locomotion.BS_Warhorse_Locomotion"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> HoofDec(TEXT("/Game/Ashbound/Materials/M_HoofScuffDecal.M_HoofScuffDecal"));
	if (Embers.Succeeded())  { EmberVFX = Embers.Object; }
	if (Dust.Succeeded())    { DustVFX = Dust.Object; }
	if (LocoBS.Succeeded())  { LocomotionBS = LocoBS.Object; }
	if (HoofDec.Succeeded()) { HoofDecalMat = HoofDec.Object; }

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bRunPhysicsWithNoController = true;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.0f, 260.0f, 0.0f);
	Move->MaxWalkSpeed = 820.0f;
	Move->MaxAcceleration = 1650.0f;
	Move->BrakingDecelerationWalking = 1400.0f;
	Move->GroundFriction = 8.0f;
	Move->JumpZVelocity = 760.0f;
	Move->AirControl = 0.65f;
	Move->GravityScale = 1.65f;
	Move->SetWalkableFloorAngle(58.0f);
	Move->MaxStepHeight = 72.0f;
}

void AAshboundHorseMount::AutoAlignMeshForward()
{
	USkeletalMeshComponent* MC = GetMesh();
	if (!MC || !MC->GetSkeletalMeshAsset()) { return; }
	const FReferenceSkeleton& Ref = MC->GetSkeletalMeshAsset()->GetRefSkeleton();
	const auto GetCompLoc = [&](FName Bone) -> TOptional<FVector>
	{
		int32 Idx = Ref.FindBoneIndex(Bone);
		if (Idx == INDEX_NONE) { return {}; }
		FTransform Acc = FTransform::Identity;
		while (Idx != INDEX_NONE)
		{
			Acc = Acc * Ref.GetRefBonePose()[Idx];
			Idx = Ref.GetParentIndex(Idx);
		}
		return Acc.GetLocation();
	};
	const TOptional<FVector> Head = GetCompLoc(TEXT("head"));
	const TOptional<FVector> Tail = GetCompLoc(TEXT("tail_01"));
	if (Head && Tail)
	{
		const FVector FwdLocal = (*Head - *Tail).GetSafeNormal2D();
		if (!FwdLocal.IsNearlyZero())
		{
			BaseMeshYaw = -FwdLocal.Rotation().Yaw;
			MC->SetRelativeRotation(FRotator(0.0f, BaseMeshYaw, 0.0f));
		}
	}
}

void AAshboundHorseMount::BeginPlay()
{
	Super::BeginPlay();
	if (GetMesh())
	{
		GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}
	AutoAlignMeshForward();
	LastYaw = GetActorRotation().Yaw;
	PlayGaitClip(AnimIdle, true, 1.0f);
	SpawnSummonBurst(GetActorLocation(), 1.6f);
}

void AAshboundHorseMount::SpawnSummonBurst(const FVector& Loc, float Scale)
{
	if (!GetWorld()) { return; }
	if (EmberVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), EmberVFX, Loc + FVector(0, 0, 55), FRotator::ZeroRotator, FVector(Scale));
	}
	if (DustVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), DustVFX, Loc - FVector(0, 0, 65), FRotator::ZeroRotator, FVector(Scale * 0.9f));
	}
}

void AAshboundHorseMount::PlayMountedSFX(bool bJump)
{
	if (!GetWorld() || !Rider.IsValid()) { return; }
	if (UCombatStateComponent* CS = Rider->GetCombatStateComponent())
	{
		if (CS->FeedbackData)
		{
			// Subtle deep leather/wind whoosh (NEVER LevelUpSFX coin ding!).
			USoundBase* SFX = bJump
				? (CS->FeedbackData->RollClothSFX ? CS->FeedbackData->RollClothSFX.Get() : CS->FeedbackData->DashStepSFX.Get())
				: CS->FeedbackData->RollClothSFX.Get();
			if (SFX)
			{
				UGameplayStatics::PlaySoundAtLocation(
					GetWorld(), SFX, GetActorLocation(),
					(bJump ? 0.42f : 0.34f) * CS->SFXVolumeScale,
					bJump ? FMath::FRandRange(0.72f, 0.84f) : FMath::FRandRange(0.58f, 0.68f),
					0.0f,
					CS->FeedbackData->FootstepAttenuation.Get());
			}
		}
	}
}

void AAshboundHorseMount::MountRider(AAshboundCharacter* NewRider)
{
	if (!NewRider || Rider.Get() == NewRider || Rider.IsValid()) { return; }
	Rider = NewRider;
	NewRider->ClearLockOn();
	if (UCombatStateComponent* CS = NewRider->GetCombatStateComponent())
	{
		CS->StopGuard();
	}
	NewRider->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NewRider->GetCharacterMovement()->SetMovementMode(MOVE_None);
	NewRider->GetCharacterMovement()->StopMovementImmediately();

	// Snap rider directly onto Warhorse saddle_socket!
	USkeletalMeshComponent* HorseMesh = GetMesh();
	const FName SaddleSock = (HorseMesh && HorseMesh->DoesSocketExist(TEXT("saddle_socket"))) ? FName(TEXT("saddle_socket")) : NAME_None;
	NewRider->AttachToComponent(HorseMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SaddleSock);
	// Rider capsule origin is 96 cm above pelvis; offset cleanly so rider hips seat flush in leather saddle!
	NewRider->SetActorRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
	NewRider->SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
	if (NewRider->GetMesh())
	{
		SavedRiderMeshRelLoc = NewRider->GetMesh()->GetRelativeLocation();
		bHasSavedRiderMeshLoc = true;
		NewRider->GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -108.0f));
		// Hide bulky left-back shield while riding so it never clips into the rider's shoulder or saddle!
		// Track each bone's prior hidden state so dismounting never reveals a bone hidden elsewhere.
		bHidShieldInner = false;
		bHidShieldOuter = false;
		if (NewRider->GetEquippedWeapon() == EPlayerWeaponType::Sword)
		{
			USkeletalMeshComponent* RiderMesh = NewRider->GetMesh();
			if (RiderMesh->GetBoneIndex(TEXT("shield_inner")) != INDEX_NONE && !RiderMesh->IsBoneHiddenByName(TEXT("shield_inner")))
			{
				RiderMesh->HideBoneByName(TEXT("shield_inner"), PBO_None);
				bHidShieldInner = true;
			}
			if (RiderMesh->GetBoneIndex(TEXT("shield_outer")) != INDEX_NONE && !RiderMesh->IsBoneHiddenByName(TEXT("shield_outer")))
			{
				RiderMesh->HideBoneByName(TEXT("shield_outer"), PBO_None);
				bHidShieldOuter = true;
			}
		}
	}

	PlayMountedSFX(false);
	SpawnSummonBurst(GetActorLocation(), 0.72f);
	LastYaw = GetActorRotation().Yaw;
}

bool AAshboundHorseMount::DismountRider(bool bDismissHorse, bool bForce)
{
	if (AAshboundCharacter* R = Rider.Get())
	{
		// Probe clear ground beside horse (Left -> Right -> Rear) before detaching/re-enabling collision!
		FVector SafeLoc = GetActorLocation() + FVector(0.0f, 0.0f, 100.0f);
		bool bFoundSafeSpot = false;
		if (GetWorld())
		{
			const FVector Offsets[] = { -GetActorRightVector() * 115.0f, GetActorRightVector() * 115.0f, -GetActorForwardVector() * 155.0f, FVector(0.0f, 0.0f, 160.0f) };
			FCollisionQueryParams QP(SCENE_QUERY_STAT(HorseDismount), false, this);
			QP.AddIgnoredActor(R);
			for (const FVector& Off : Offsets)
			{
				const FVector Base = GetActorLocation() + Off;
				FHitResult Hit;
				const bool bHitGround = GetWorld()->LineTraceSingleByChannel(Hit, Base + FVector(0, 0, 260), Base - FVector(0, 0, 520), ECC_WorldStatic, QP) && Hit.ImpactNormal.Z > 0.55f;
				if (!bHitGround)
				{
					continue;
				}
				FVector Candidate = Hit.ImpactPoint + FVector(0.0f, 0.0f, 100.0f);
				if (GetWorld()->FindTeleportSpot(R, Candidate, FRotator(0.0f, GetActorRotation().Yaw, 0.0f)))
				{
					SafeLoc = Candidate;
					bFoundSafeSpot = true;
					break;
				}
			}
		}
		if (!bFoundSafeSpot && !bForce)
		{
			UE_LOG(LogTemp, Warning, TEXT("[HorseMount] Dismount blocked: no clear spot beside horse; keeping rider mounted."));
			return false;
		}
		R->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		if (R->GetMesh())
		{
			R->GetMesh()->SetRelativeLocation(bHasSavedRiderMeshLoc ? SavedRiderMeshRelLoc : FVector(0.0f, 0.0f, -96.0f));
			bHasSavedRiderMeshLoc = false;
			if (bHidShieldInner && R->GetMesh()->GetBoneIndex(TEXT("shield_inner")) != INDEX_NONE)
			{
				R->GetMesh()->UnHideBoneByName(TEXT("shield_inner"));
			}
			if (bHidShieldOuter && R->GetMesh()->GetBoneIndex(TEXT("shield_outer")) != INDEX_NONE)
			{
				R->GetMesh()->UnHideBoneByName(TEXT("shield_outer"));
			}
			bHidShieldInner = false;
			bHidShieldOuter = false;
		}
		const FVector FinalLoc = bFoundSafeSpot ? SafeLoc : (GetActorLocation() + FVector(0.0f, 0.0f, 120.0f));
		R->SetActorLocationAndRotation(FinalLoc, FRotator(0.0f, GetActorRotation().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		R->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		R->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		R->ResetExplorationSafeTransform();
		Rider.Reset();
	}
	SetGallopHeld(false);
	if (bDismissHorse)
	{
		SpawnSummonBurst(GetActorLocation(), 1.3f);
		Destroy();
	}
	return true;
}

void AAshboundHorseMount::FeedMoveInput(float Right, float Forward, const FRotator& ControlRot)
{
	const FRotator YawRot(0.0f, ControlRot.Yaw, 0.0f);
	const FVector FwdDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector RightDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	PendingMoveDir = (FwdDir * Forward + RightDir * Right).GetClampedToMaxSize(1.0f);
	InputHoldTimer = PendingMoveDir.IsNearlyZero() ? 0.0f : 0.09f;
	// Disable CMC friction/braking BEFORE its next tick runs so it doesn't damp our velocity back toward zero.
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		const bool bKeepSteering = !PendingMoveDir.IsNearlyZero() || InputHoldTimer > 0.0f;
		Move->GroundFriction = bKeepSteering ? 0.0f : 8.0f;
		Move->BrakingDecelerationWalking = bKeepSteering ? 0.0f : 1400.0f;
	}
}

void AAshboundHorseMount::SetGallopHeld(bool bHeld)
{
	bGallopHeld = bHeld;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = bHeld ? 1220.0f : 820.0f;
	}
}

bool AAshboundHorseMount::IsHorseAirborne() const
{
	return GetCharacterMovement() && GetCharacterMovement()->IsFalling();
}

void AAshboundHorseMount::TriggerMountJump()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move) { return; }

	// Check if standing inside a Spirit Spring column first!
	if (GetWorld())
	{
		for (TActorIterator<AAshboundSpiritSpring> It(GetWorld()); It; ++It)
		{
			if (It->TryLaunchActor(this)) { return; }
		}
	}

	if (!Move->IsFalling())
	{
		AirJumpsRemaining = 1;
		Jump();
		OneShotTimer = 0.28f;
		PlayGaitClip(AnimJumpStart, false, 1.15f);
		PlayMountedSFX(true);
		if (DustVFX && GetWorld())
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), DustVFX, GetActorLocation() - FVector(0, 0, 75), FRotator::ZeroRotator, FVector(1.2f));
		}
	}
	else if (AirJumpsRemaining > 0)
	{
		// Torrent mid-air double jump w/ golden ember ring!
		--AirJumpsRemaining;
		LaunchCharacter(FVector(GetVelocity().X * 0.35f, GetVelocity().Y * 0.35f, 820.0f), false, true);
		OneShotTimer = 0.25f;
		PlayGaitClip(AnimJumpStart, false, 1.25f);
		PlayMountedSFX(false);
		if (EmberVFX && GetWorld())
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), EmberVFX, GetActorLocation() - FVector(0, 0, 75), FRotator::ZeroRotator, FVector(1.9f));
		}
	}
}

void AAshboundHorseMount::LaunchFromSpiritSpring(float LaunchZ)
{
	AirJumpsRemaining = 1;
	bSpringProtected = true;
	LaunchCharacter(FVector(GetVelocity().X * 0.25f, GetVelocity().Y * 0.25f, LaunchZ), false, true);
	OneShotTimer = 0.35f;
	PlayGaitClip(AnimJumpStart, false, 1.1f);
	PlayMountedSFX(false);
}

void AAshboundHorseMount::TriggerRearFlourish()
{
	if (IsHorseAirborne() || GetVelocity().Size2D() > 120.0f) { return; }
	OneShotTimer = 1.6f;
	PlayGaitClip(AnimRear, false, 1.15f);
	PlayMountedSFX(false);
}

void AAshboundHorseMount::TriggerMountedSlash(bool bRightSide)
{
	if (MountedSlashCooldown > 0.0f || !Rider.IsValid() || !GetWorld()) { return; }
	AAshboundCharacter* R = Rider.Get();
	UCombatStateComponent* CS = R->GetCombatStateComponent();
	if (!CS || !CS->TryStartAttackById(bRightSide ? TEXT("Player_Light_1") : TEXT("Player_Light_2")))
	{
		return;
	}
	MountedSlashCooldown = 0.42f;
	SlashRecoilTimer = 0.34f;
	SlashRecoilSide = bRightSide ? 1.0f : -1.0f;
	if (CS->FeedbackData && CS->FeedbackData->HeavyHitCameraShake)
	{
		if (APlayerController* PC = Cast<APlayerController>(R->GetController()))
		{
			PC->ClientStartCameraShake(CS->FeedbackData->HeavyHitCameraShake, 0.11f);
		}
	}
	const FVector SideDir = GetActorRightVector() * (bRightSide ? 1.0f : -1.0f);
	const FVector SweepOrigin = GetActorLocation() + GetActorForwardVector() * 110.0f + SideDir * 105.0f + FVector(0, 0, 45);
	const float Radius = 210.0f;
	const float Dmg = (bRightSide ? 32.0f : 42.0f) * CS->GetStrengthMultiplier();

	for (TActorIterator<AAshboundEnemy> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), SweepOrigin) <= Radius)
		{
			if (UPostureComponent* EP = It->GetPostureComponent(); EP && EP->IsAlive())
			{
				EP->ApplyHealthDamage(Dmg);
				EP->ApplyPostureDamage(Dmg * 0.85f);
			}
		}
	}
	for (TActorIterator<AAshboundCreatureBoss> It(GetWorld()); It; ++It)
	{
		if (It->IsCreatureAlive() && FVector::Dist(It->GetActorLocation(), SweepOrigin) <= Radius + 110.0f)
		{
			It->ReceiveCreatureDamage(R, Dmg, Dmg * 0.8f, It->GetActorLocation());
		}
	}
	for (TActorIterator<AAshboundBreakableProp> It(GetWorld()); It; ++It)
	{
		if (!It->IsBroken() && FVector::Dist(It->GetActorLocation(), SweepOrigin) <= Radius + 60.0f)
		{
			It->Shatter(this, GetActorForwardVector());
		}
	}
}

void AAshboundHorseMount::PlayGaitClip(UAnimSequence* Seq, bool bLoop, float Rate)
{
	if (!Seq || !GetMesh()) { return; }
	bUsingBlendSpace = false;
	if (CurrentClip == Seq && bLoop && GetMesh()->IsPlaying())
	{
		GetMesh()->SetPlayRate(Rate);
		return;
	}
	CurrentClip = Seq;
	GetMesh()->PlayAnimation(Seq, bLoop);
	GetMesh()->SetPlayRate(Rate);
}

void AAshboundHorseMount::UpdateSlopeAndBank(float DeltaSeconds)
{
	if (!GetWorld() || !GetMesh()) { return; }
	const float CurYaw = GetActorRotation().Yaw;
	const float YawDelta = FMath::FindDeltaAngleDegrees(LastYaw, CurYaw);
	LastYaw = CurYaw;
	const float SpeedNorm = GetNormalizedSpeed();
	const float TargetBank = FMath::Clamp((YawDelta / FMath::Max(DeltaSeconds, 0.001f)) * 0.095f * SpeedNorm, -16.0f, 16.0f);
	CurrentBankRoll = FMath::FInterpTo(CurrentBankRoll, TargetBank, DeltaSeconds, 7.5f);

	float TargetSlope = 0.0f;
	if (!IsHorseAirborne())
	{
		const FVector Fwd = GetActorForwardVector();
		const FVector P = GetActorLocation();
		FHitResult HF, HB;
		FCollisionQueryParams QP(SCENE_QUERY_STAT(HorseSlope), false, this);
		const bool bF = GetWorld()->LineTraceSingleByChannel(HF, P + Fwd * 95 + FVector(0, 0, 140), P + Fwd * 95 - FVector(0, 0, 220), ECC_WorldStatic, QP);
		const bool bB = GetWorld()->LineTraceSingleByChannel(HB, P - Fwd * 95 + FVector(0, 0, 140), P - Fwd * 95 - FVector(0, 0, 220), ECC_WorldStatic, QP);
		if (bF && bB)
		{
			TargetSlope = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(HF.ImpactPoint.Z - HB.ImpactPoint.Z, 190.0f)), -26.0f, 26.0f);
		}
	}
	else
	{
		TargetSlope = FMath::Clamp(GetVelocity().Z * 0.022f, -18.0f, 22.0f);
	}
	CurrentSlopePitch = FMath::FInterpTo(CurrentSlopePitch, TargetSlope, DeltaSeconds, 8.0f);
	CurrentLeanPitch = FMath::FInterpTo(CurrentLeanPitch, IsGalloping() ? 18.0f : (SpeedNorm * 10.0f), DeltaSeconds, 6.0f);

	// Subtle horse shoulder/pitch recoil when rider swings so mount feels physically connected!
	float RecoilPitch = 0.0f;
	float RecoilRoll = 0.0f;
	float RecoilYaw = 0.0f;
	if (SlashRecoilTimer > 0.0f)
	{
		SlashRecoilTimer = FMath::Max(0.0f, SlashRecoilTimer - DeltaSeconds);
		const float P = FMath::Sin(FMath::Clamp(SlashRecoilTimer / 0.34f, 0.0f, 1.0f) * PI);
		RecoilPitch = -3.4f * P;
		RecoilRoll = SlashRecoilSide * 4.2f * P;
		RecoilYaw = SlashRecoilSide * 3.8f * P;
	}

	// Apply slope pitch, turn banking & slash recoil cleanly around actor forward regardless of BaseMeshYaw!
	const FQuat BaseQ(FRotator(0.0f, BaseMeshYaw + RecoilYaw, 0.0f));
	const FQuat TiltQ(FRotator(CurrentSlopePitch + RecoilPitch, 0.0f, CurrentBankRoll + RecoilRoll));
	GetMesh()->SetRelativeRotation((TiltQ * BaseQ).Rotator());
}

void AAshboundHorseMount::UpdateGaitAndHoofsteps(float DeltaSeconds)
{
	const bool bAir = IsHorseAirborne();
	if (bWasAirborne && !bAir)
	{
		AirJumpsRemaining = 1;
		bSpringProtected = false;
		OneShotTimer = 0.24f;
		PlayGaitClip(AnimJumpLand, false, 1.25f);
		if (HoofDecalMat && GetWorld())
		{
			FHitResult GroundHit;
			FCollisionQueryParams QP(SCENE_QUERY_STAT(HorseLandDecal), false, this);
			const FVector Base = GetActorLocation();
			if (GetWorld()->LineTraceSingleByChannel(GroundHit, Base + FVector(0, 0, 80.0f), Base - FVector(0, 0, 260.0f), ECC_WorldStatic, QP) && GroundHit.ImpactNormal.Z > 0.55f)
			{
				UGameplayStatics::SpawnDecalAtLocation(GetWorld(), HoofDecalMat, FVector(28.0f, 68.0f, 68.0f),
					GroundHit.ImpactPoint + GroundHit.ImpactNormal * 1.0f, GroundHit.ImpactNormal.Rotation(), 7.0f);
			}
		}
		if (Rider.IsValid())
		{
			if (UCombatStateComponent* CS = Rider->GetCombatStateComponent(); CS && CS->FeedbackData)
			{
				if (CS->FeedbackData->HeavyHitCameraShake)
				{
					if (APlayerController* PC = Cast<APlayerController>(Rider->GetController()))
					{
						PC->ClientStartCameraShake(CS->FeedbackData->HeavyHitCameraShake, 0.24f);
					}
				}
				if (CS->FeedbackData->RollClothSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), CS->FeedbackData->RollClothSFX, GetActorLocation(), 0.22f * CS->SFXVolumeScale, FMath::FRandRange(0.75f, 0.90f), 0.0f, CS->FeedbackData->FootstepAttenuation.Get());
				}
			}
		}
	}
	bWasAirborne = bAir;

	if (OneShotTimer > 0.0f)
	{
		OneShotTimer = FMath::Max(0.0f, OneShotTimer - DeltaSeconds);
		return;
	}

	const float Speed = GetVelocity().Size2D();
	if (bAir)
	{
		PlayGaitClip(AnimJumpAir, true, 1.0f);
		GaitBobOffset = 0.0f;
		return;
	}

	// Smooth 1D BlendSpace crossfading across Idle/Walk/Trot/Canter/Gallop (falls back to discrete clips if BS or SingleNodeInstance missing).
	SmoothedGaitSpeed = FMath::FInterpTo(SmoothedGaitSpeed, Speed, DeltaSeconds, 9.0f);
	bool bBlendSpaceActive = false;
	if (LocomotionBS && GetMesh())
	{
		if (!bUsingBlendSpace)
		{
			GetMesh()->PlayAnimation(LocomotionBS, true);
			bUsingBlendSpace = true;
			CurrentClip = nullptr;
		}
		if (UAnimSingleNodeInstance* Single = GetMesh()->GetSingleNodeInstance())
		{
			Single->SetBlendSpacePosition(FVector(FMath::Clamp(SmoothedGaitSpeed, 0.0f, 1220.0f), 0.0f, 0.0f));
			Single->SetPlayRate(FMath::Clamp(0.92f + (SmoothedGaitSpeed / 2600.0f), 0.92f, 1.32f));
			bBlendSpaceActive = true;
		}
		else
		{
			bUsingBlendSpace = false;
		}
	}
	if (bBlendSpaceActive)
	{
		if (Speed < 30.0f)       { GaitBobOffset = FMath::FInterpTo(GaitBobOffset, 0.0f, DeltaSeconds, 8.0f); }
		else if (Speed < 340.0f) { GaitPhase += DeltaSeconds * 6.5f;  GaitBobOffset = FMath::Sin(GaitPhase) * 2.2f; }
		else if (Speed < 560.0f) { GaitPhase += DeltaSeconds * 9.5f;  GaitBobOffset = FMath::Sin(GaitPhase) * 3.8f; }
		else if (Speed < 740.0f) { GaitPhase += DeltaSeconds * 11.5f; GaitBobOffset = FMath::Sin(GaitPhase) * 5.2f; }
		else                     { GaitPhase += DeltaSeconds * 14.0f; GaitBobOffset = FMath::Sin(GaitPhase) * 6.4f; }
	}
	else if (Speed < 30.0f)
	{
		PlayGaitClip(AnimIdle, true, 1.0f);
		GaitBobOffset = FMath::FInterpTo(GaitBobOffset, 0.0f, DeltaSeconds, 8.0f);
	}
	else if (Speed < 340.0f)
	{
		PlayGaitClip(AnimWalk, true, FMath::Clamp(Speed / 220.0f, 0.7f, 1.3f));
		GaitPhase += DeltaSeconds * 6.5f;
		GaitBobOffset = FMath::Sin(GaitPhase) * 2.2f;
	}
	else if (Speed < 590.0f)
	{
		PlayGaitClip(AnimTrot, true, FMath::Clamp(Speed / 460.0f, 0.8f, 1.3f));
		GaitPhase += DeltaSeconds * 9.5f;
		GaitBobOffset = FMath::Sin(GaitPhase) * 3.8f;
	}
	else if (Speed < 740.0f)
	{
		PlayGaitClip(AnimCanter, true, FMath::Clamp(Speed / 640.0f, 0.85f, 1.25f));
		GaitPhase += DeltaSeconds * 11.5f;
		GaitBobOffset = FMath::Sin(GaitPhase) * 5.2f;
	}
	else
	{
		PlayGaitClip(AnimGallop, true, FMath::Clamp(Speed / 920.0f, 0.95f, 1.40f));
		GaitPhase += DeltaSeconds * 14.0f;
		GaitBobOffset = FMath::Sin(GaitPhase) * 6.4f;
	}

	if (Speed > 80.0f && Rider.IsValid())
	{
		HoofTimer -= DeltaSeconds;
		if (HoofTimer <= 0.0f)
		{
			HoofTimer = (Speed > 850.0f) ? 0.25f : (Speed > 560.0f ? 0.32f : 0.44f);
			// Grounded hoof scuff decals on canter/gallop + subtle gallop micro-shake + armor foley!
			if (Speed > 540.0f && GetWorld())
			{
				const FVector RearHoof = GetActorLocation() - GetActorForwardVector() * 52.0f + GetActorRightVector() * FMath::FRandRange(-20.0f, 20.0f);
				FHitResult GroundHit;
				FCollisionQueryParams QP(SCENE_QUERY_STAT(HorseHoofDecal), false, this);
				if (GetWorld()->LineTraceSingleByChannel(GroundHit, RearHoof + FVector(0, 0, 80.0f), RearHoof - FVector(0, 0, 240.0f), ECC_WorldStatic, QP) && GroundHit.ImpactNormal.Z > 0.55f)
				{
					if (HoofDecalMat)
					{
						UGameplayStatics::SpawnDecalAtLocation(GetWorld(), HoofDecalMat, FVector(24.0f, 38.0f, 38.0f),
							GroundHit.ImpactPoint + GroundHit.ImpactNormal * 1.0f, GroundHit.ImpactNormal.Rotation(), 5.5f);
					}
					if (Speed > 760.0f && DustVFX)
					{
						UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), DustVFX,
							GroundHit.ImpactPoint + GroundHit.ImpactNormal * 8.0f, FRotator::ZeroRotator, FVector(0.30f), true, true);
					}
				}
			}
			if (UCombatStateComponent* CS = Rider->GetCombatStateComponent(); CS && CS->FeedbackData)
			{
				USoundBase* SFX = CS->FeedbackData->FootstepDirtSFX ? CS->FeedbackData->FootstepDirtSFX.Get() : CS->FeedbackData->FootstepSFX.Get();
				if (SFX)
				{
					UGameplayStatics::PlaySoundAtLocation(
						GetWorld(), SFX, GetActorLocation() - FVector(0, 0, 85),
						FMath::Lerp(0.20f, 0.38f, GetNormalizedSpeed()) * CS->SFXVolumeScale,
						FMath::FRandRange(0.56f, 0.70f),
						0.0f,
						CS->FeedbackData->FootstepAttenuation.Get());
				}
				if (Speed > 780.0f)
				{
					if (CS->FeedbackData->RollClothSFX)
					{
						UGameplayStatics::PlaySoundAtLocation(GetWorld(), CS->FeedbackData->RollClothSFX, GetActorLocation(), 0.13f * CS->SFXVolumeScale, FMath::FRandRange(0.82f, 1.04f), 0.0f, CS->FeedbackData->FootstepAttenuation.Get());
					}
					if (CS->FeedbackData->HeavyHitCameraShake)
					{
						if (APlayerController* PC = Cast<APlayerController>(Rider->GetController()))
						{
							PC->ClientStartCameraShake(CS->FeedbackData->HeavyHitCameraShake, 0.075f);
						}
					}
				}
			}
		}
	}
}

void AAshboundHorseMount::CheckGallopTrample()
{
	if (!IsGalloping() || !GetWorld()) { return; }
	const FVector Pos = GetActorLocation();
	for (TActorIterator<AAshboundBreakableProp> It(GetWorld()); It; ++It)
	{
		if (!It->IsBroken() && FVector::Dist2D(It->GetActorLocation(), Pos) < 175.0f && FMath::Abs(It->GetActorLocation().Z - Pos.Z) < 160.0f)
		{
			It->Shatter(this, GetActorForwardVector());
		}
	}
}

void AAshboundHorseMount::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	MountedSlashCooldown = FMath::Max(0.0f, MountedSlashCooldown - DeltaSeconds);

	// The horse stays unpossessed (bRunPhysicsWithNoController = true) so the rider retains camera/UI/input ownership,
	// meaning AddMovementInput is ignored; FeedMoveInput disables CMC friction/braking while steering, and we restore it when InputHoldTimer expires.
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		const bool bHasInput = !PendingMoveDir.IsNearlyZero();
		const float MaxSpd = bGallopHeld ? 1220.0f : 820.0f;
		const FVector DesiredVel2D = PendingMoveDir.GetSafeNormal2D() * MaxSpd;
		const float Rate = bHasInput ? 7.2f : 7.5f;
		const FVector CurVel2D(Move->Velocity.X, Move->Velocity.Y, 0.0f);
		const FVector NewVel2D = FMath::VInterpTo(CurVel2D, DesiredVel2D, DeltaSeconds, Rate);
		Move->Velocity.X = NewVel2D.X;
		Move->Velocity.Y = NewVel2D.Y;
		Move->MaxWalkSpeed = MaxSpd;
		if (bHasInput)
		{
			const FRotator DesiredYaw(0.0f, PendingMoveDir.Rotation().Yaw, 0.0f);
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), DesiredYaw, DeltaSeconds, 6.0f));
		}
		if (InputHoldTimer > 0.0f)
		{
			InputHoldTimer = FMath::Max(0.0f, InputHoldTimer - DeltaSeconds);
		}
		else if (bHasInput)
		{
			PendingMoveDir = FVector::ZeroVector;
			Move->GroundFriction = 8.0f;
			Move->BrakingDecelerationWalking = 1400.0f;
		}
	}

	UpdateSlopeAndBank(DeltaSeconds);
	UpdateGaitAndHoofsteps(DeltaSeconds);
	TrampleTimer -= DeltaSeconds;
	if (TrampleTimer <= 0.0f)
	{
		TrampleTimer = 0.12f;
		CheckGallopTrample();
	}

	// Keep rider firmly facing along horse heading!
	if (AAshboundCharacter* R = Rider.Get())
	{
		R->SetActorRotation(GetActorRotation());
	}
}
