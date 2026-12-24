#include "AI/AshboundCreatureBoss.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "Combat/AshboundGameplayTags.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

AAshboundCreatureBoss::AAshboundCreatureBoss()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(65.0f, 100.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 320.0f, 0.0f);

	PostureComp = CreateDefaultSubobject<UPostureComponent>(TEXT("PostureComp"));
	PostureComp->MaxDeathblowNodes = 1;

	BreathVFXComp = CreateDefaultSubobject<UNiagaraComponent>(TEXT("BreathVFXComp"));
	BreathVFXComp->SetupAttachment(GetMesh());
	BreathVFXComp->bAutoActivate = false;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Flame(TEXT("/Game/Ashbound/VFX/NS_FlameVent.NS_FlameVent"));
	if (Flame.Succeeded()) { BreathVFXComp->SetAsset(Flame.Object); }

	CreatureLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CreatureLight"));
	CreatureLight->SetupAttachment(GetMesh());
	CreatureLight->SetRelativeLocation(FVector(0.0f, 0.0f, 180.0f));
	CreatureLight->SetIntensity(0.0f);
	CreatureLight->SetAttenuationRadius(1200.0f);
	CreatureLight->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> HitFX(TEXT("/Game/Ashbound/VFX/NS_FleshHit.NS_FleshHit"));
	if (HitFX.Succeeded()) { ImpactVFX = HitFX.Object; }
}

void AAshboundCreatureBoss::ConfigureForKind()
{
	const auto LoadSeq = [](const TCHAR* Path) -> UAnimSequence*
	{
		return LoadObject<UAnimSequence>(nullptr, Path);
	};

	USkeletalMesh* LoadedMesh = nullptr;
	float CapR = 65.0f, CapH = 100.0f;
	float MaxHP = 100.0f, MaxPost = 80.0f;

	switch (CreatureKind)
	{
	case EAshboundCreatureKind::AshwingDrake:
		LoadedMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Ashbound/Creatures/AshwingDrake/SK_AshwingDrake.SK_AshwingDrake"));
		AnimIdle    = LoadSeq(TEXT("/Game/Ashbound/Creatures/AshwingDrake/AS_Drake_Idle.AS_Drake_Idle"));
		AnimWalk    = LoadSeq(TEXT("/Game/Ashbound/Creatures/AshwingDrake/AS_Drake_Walk.AS_Drake_Walk"));
		AnimRun     = AnimWalk;
		AnimRoar    = LoadSeq(TEXT("/Game/Ashbound/Creatures/AshwingDrake/AS_Drake_Roar.AS_Drake_Roar"));
		AnimBite    = LoadSeq(TEXT("/Game/Ashbound/Creatures/AshwingDrake/AS_Drake_Bite.AS_Drake_Bite"));
		AnimTakeoff = LoadSeq(TEXT("/Game/Ashbound/Creatures/AshwingDrake/AS_Drake_Takeoff.AS_Drake_Takeoff"));
		AnimFly     = LoadSeq(TEXT("/Game/Ashbound/Creatures/AshwingDrake/AS_Drake_Fly.AS_Drake_Fly"));
		AnimDeath   = LoadSeq(TEXT("/Game/Ashbound/Creatures/AshwingDrake/AS_Drake_Death.AS_Drake_Death"));
		BaseMeshScale = 1.18f;
		CapR = 165.0f; CapH = 175.0f;
		MaxHP = 420.0f; MaxPost = 220.0f;
		BiteRange = 640.0f; BiteDamage = 28.0f; MoveSpeed = 480.0f;
		bIsBoss = true;
		break;

	case EAshboundCreatureKind::GiantSpiderQueen:
		LoadedMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Ashbound/Creatures/GiantSpider/SK_GiantSpider.SK_GiantSpider"));
		AnimIdle  = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Idle.AS_Spider_Idle"));
		AnimWalk  = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Walk.AS_Spider_Walk"));
		AnimRun   = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Run.AS_Spider_Run"));
		AnimBite  = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Bite.AS_Spider_Bite"));
		AnimDeath = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Death.AS_Spider_Death"));
		BaseMeshScale = 3.2f;
		CapR = 145.0f; CapH = 115.0f;
		MaxHP = 310.0f; MaxPost = 170.0f;
		BiteRange = 460.0f; BiteDamage = 24.0f; MoveSpeed = 540.0f;
		bIsBoss = true;
		break;

	case EAshboundCreatureKind::GiantSpiderMinion:
		LoadedMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Ashbound/Creatures/GiantSpider/SK_GiantSpider.SK_GiantSpider"));
		AnimIdle  = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Idle.AS_Spider_Idle"));
		AnimWalk  = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Walk.AS_Spider_Walk"));
		AnimRun   = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Run.AS_Spider_Run"));
		AnimBite  = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Bite.AS_Spider_Bite"));
		AnimDeath = LoadSeq(TEXT("/Game/Ashbound/Creatures/GiantSpider/AS_Spider_Death.AS_Spider_Death"));
		BaseMeshScale = 1.05f;
		CapR = 56.0f; CapH = 44.0f;
		MaxHP = 78.0f; MaxPost = 55.0f;
		BiteRange = 240.0f; BiteDamage = 13.0f; MoveSpeed = 520.0f;
		bIsBoss = false;
		break;

	case EAshboundCreatureKind::DireWolfAlpha:
		LoadedMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Ashbound/Creatures/DireWolf/SK_DireWolf.SK_DireWolf"));
		AnimIdle  = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Idle.AS_Wolf_Idle"));
		AnimWalk  = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Walk.AS_Wolf_Walk"));
		AnimRun   = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Run.AS_Wolf_Run"));
		AnimBite  = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Bite.AS_Wolf_Bite"));
		AnimDeath = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Death.AS_Wolf_Death"));
		BaseMeshScale = 1.72f;
		CapR = 72.0f; CapH = 105.0f;
		MaxHP = 230.0f; MaxPost = 130.0f;
		BiteRange = 360.0f; BiteDamage = 20.0f; MoveSpeed = 660.0f;
		bIsBoss = true;
		break;

	case EAshboundCreatureKind::DireWolf:
		LoadedMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Ashbound/Creatures/DireWolf/SK_DireWolf.SK_DireWolf"));
		AnimIdle  = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Idle.AS_Wolf_Idle"));
		AnimWalk  = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Walk.AS_Wolf_Walk"));
		AnimRun   = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Run.AS_Wolf_Run"));
		AnimBite  = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Bite.AS_Wolf_Bite"));
		AnimDeath = LoadSeq(TEXT("/Game/Ashbound/Creatures/DireWolf/AS_Wolf_Death.AS_Wolf_Death"));
		BaseMeshScale = 1.12f;
		CapR = 46.0f; CapH = 68.0f;
		MaxHP = 95.0f; MaxPost = 60.0f;
		BiteRange = 250.0f; BiteDamage = 14.0f; MoveSpeed = 620.0f;
		bIsBoss = false;
		break;
	}

	GetCapsuleComponent()->SetCapsuleSize(CapR, CapH);
	if (USkeletalMeshComponent* MC = GetMesh())
	{
		if (LoadedMesh) { MC->SetSkeletalMesh(LoadedMesh, true); }
		MC->SetRelativeScale3D(FVector(BaseMeshScale));
		MC->SetRelativeLocation(FVector(0.0f, 0.0f, -CapH));
		AutoAlignMeshForward();
	}
	if (PostureComp)
	{
		PostureComp->MaxHealth = MaxHP;
		PostureComp->MaxPosture = MaxPost;
		PostureComp->MaxDeathblowNodes = 1;
		PostureComp->RestoreAll();
	}
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;

	if (BreathVFXComp && GetMesh())
	{
		const FName Sock = (CreatureKind == EAshboundCreatureKind::AshwingDrake) ? FName(TEXT("breath_socket")) : NAME_None;
		if (!Sock.IsNone() && GetMesh()->DoesSocketExist(Sock))
		{
			BreathVFXComp->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Sock);
			BreathVFXComp->SetRelativeScale3D(FVector(2.8f, 2.8f, 4.6f));
		}
		BreathVFXComp->SetVisibility(false);
		BreathVFXComp->Deactivate();
	}
	if (CreatureLight)
	{
		if (CreatureKind == EAshboundCreatureKind::AshwingDrake)
		{
			CreatureLight->SetLightColor(FLinearColor(1.0f, 0.42f, 0.12f));
			CreatureLight->SetIntensity(1600.0f);
		}
		else if (CreatureKind == EAshboundCreatureKind::GiantSpiderQueen)
		{
			CreatureLight->SetLightColor(FLinearColor(0.32f, 0.95f, 0.48f));
			CreatureLight->SetIntensity(1050.0f);
		}
		else if (CreatureKind == EAshboundCreatureKind::DireWolfAlpha)
		{
			CreatureLight->SetLightColor(FLinearColor(0.65f, 0.80f, 1.0f));
			CreatureLight->SetIntensity(750.0f);
		}
	}
}

void AAshboundCreatureBoss::AutoAlignMeshForward()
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
	TOptional<FVector> Rear = GetCompLoc(TEXT("tail_01"));
	if (!Rear) { Rear = GetCompLoc(TEXT("abdomen_01")); }
	if (!Rear) { Rear = GetCompLoc(TEXT("pelvis")); }
	if (Head && Rear)
	{
		const FVector FwdLocal = (*Head - *Rear).GetSafeNormal2D();
		if (!FwdLocal.IsNearlyZero())
		{
			const float YawOff = -FwdLocal.Rotation().Yaw;
			MC->SetRelativeRotation(FRotator(0.0f, YawOff, 0.0f));
		}
	}
}

void AAshboundCreatureBoss::BeginPlay()
{
	Super::BeginPlay();
	ConfigureForKind();
	HomeTransform = GetActorTransform();
	bHomeCaptured = true;
	GroundZ = SampleTerrainZ(GetActorLocation());
	if (PostureComp)
	{
		PostureComp->OnActorDied.AddUniqueDynamic(this, &AAshboundCreatureBoss::HandleCreatureDied);
	}
	// Restore defeated state for named creature bosses
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimerForNextTick([this]()
		{
			if (!GuardianId.IsNone())
			{
				if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr))
				{
					if (PC->HasDefeatedWorldGuardian(GuardianId))
					{
						bDefeatedRecorded = true;
						if (PostureComp) { PostureComp->ApplyHealthDamage(99999.0f); }
						SetActorHiddenInGame(true);
						SetActorEnableCollision(false);
						SetActorTickEnabled(false);
						return;
					}
				}
			}
			EnterState(EAIState::Dormant);
		});
	}
	PlayClip(AnimIdle, true, 1.0f);
}

void AAshboundCreatureBoss::ResetCombatActor_Implementation()
{
	if (bDefeatedRecorded && bIsBoss) { return; }
	const bool bWasBossActive = bIsBoss && bEncounterActive;
	if (bHomeCaptured) { SetActorTransform(HomeTransform, false, nullptr, ETeleportType::TeleportPhysics); }
	if (PostureComp) { PostureComp->RestoreAll(); }
	SetBreathActive(false);
	bEncounterActive = false;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	SetActorTickEnabled(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	EnterState(EAIState::Dormant);
	if (bWasBossActive && GetWorld())
	{
		if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			AshPC->StopBossMusic();
		}
	}
}

bool AAshboundCreatureBoss::IsCreatureAlive() const
{
	return PostureComp && PostureComp->IsAlive() && State != EAIState::Dead;
}

void AAshboundCreatureBoss::PlayClip(UAnimSequence* Seq, bool bLoop, float PlayRate)
{
	if (!Seq || !GetMesh()) { return; }
	if (CurrentAnim == Seq && bLoop) { return; }
	CurrentAnim = Seq;
	GetMesh()->PlayAnimation(Seq, bLoop);
	GetMesh()->SetPlayRate(PlayRate);
}

void AAshboundCreatureBoss::SetBreathActive(bool bActive)
{
	if (!BreathVFXComp) { return; }
	BreathVFXComp->SetVisibility(bActive);
	BreathVFXComp->SetHiddenInGame(!bActive);
	if (bActive) { BreathVFXComp->Activate(true); } else { BreathVFXComp->Deactivate(); }
}

void AAshboundCreatureBoss::EnterState(EAIState NewState)
{
	State = NewState;
	StateTimer = 0.0f;
	bHitAppliedThisBite = false;
	SetBreathActive(NewState == EAIState::AerialSwoop);

	switch (NewState)
	{
	case EAIState::Dormant:
		PlayClip(AnimIdle, true, 1.0f);
		break;
	case EAIState::IntroRoar:
		PlayClip(AnimRoar ? AnimRoar : AnimIdle, false, 1.0f);
		if (GetWorld())
		{
			if (AAshboundCharacter* PC = Cast<AAshboundCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0)))
			{
				if (PC->GetCombatStateComponent() && PC->GetCombatStateComponent()->FeedbackData)
				{
					if (USoundBase* SFX = PC->GetCombatStateComponent()->FeedbackData->BossRoarSFX)
					{
						UGameplayStatics::PlaySoundAtLocation(GetWorld(), SFX, GetActorLocation(), 1.35f, 0.85f);
					}
					if (PC->GetCombatStateComponent()->FeedbackData->HeavyHitCameraShake)
					{
						if (APlayerController* Ctrl = Cast<APlayerController>(PC->GetController()))
						{
							Ctrl->ClientStartCameraShake(PC->GetCombatStateComponent()->FeedbackData->HeavyHitCameraShake, 0.75f);
						}
					}
				}
			}
		}
		break;
	case EAIState::Pursuit:
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		PlayClip(AnimRun ? AnimRun : AnimWalk, true, 1.0f);
		break;
	case EAIState::BiteWindup:
		PlayClip(AnimBite ? AnimBite : AnimIdle, false, 1.0f);
		break;
	case EAIState::BiteRecover:
		PlayClip(AnimIdle, true, 1.0f);
		break;
	case EAIState::Takeoff:
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		PlayClip(AnimTakeoff ? AnimTakeoff : AnimFly, false, 1.0f);
		break;
	case EAIState::AerialSwoop:
		FireDamageTickTimer = 0.45f;
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		PlayClip(AnimFly ? AnimFly : AnimIdle, true, 1.15f);
		OrbitAngle = (GetActorLocation() - HomeTransform.GetLocation()).Rotation().Yaw * PI / 180.0f;
		break;
	case EAIState::Landing:
		PlayClip(AnimFly ? AnimFly : AnimWalk, true, 0.9f);
		break;
	case EAIState::Dead:
		GetCharacterMovement()->StopMovementImmediately();
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetBreathActive(false);
		PlayClip(AnimDeath ? AnimDeath : AnimIdle, false, 1.0f);
		if (CreatureLight) { CreatureLight->SetIntensity(0.0f); }
		break;
	}
}

float AAshboundCreatureBoss::SampleTerrainZ(const FVector& XY) const
{
	if (!GetWorld()) { return XY.Z; }
	FHitResult Hit;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(CreatureGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(XY.X, XY.Y, XY.Z + 1200.0f), FVector(XY.X, XY.Y, XY.Z - 2600.0f), ECC_WorldStatic, QP)
		&& Hit.ImpactNormal.Z > 0.6f)
	{
		return Hit.ImpactPoint.Z;
	}
	return GroundZ;
}

void AAshboundCreatureBoss::ReceiveCreatureDamage(AActor* Attacker, float Damage, float PostureDamage, const FVector& HitLocation)
{
	if (!IsCreatureAlive() || !PostureComp) { return; }
	if (!bEncounterActive && bIsBoss && GetWorld())
	{
		if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			AshPC->StartBossMusic();
		}
	}
	bEncounterActive = true;
	PostureComp->ApplyHealthDamage(Damage);
	if (PostureDamage > 0.0f) { PostureComp->ApplyPostureDamage(PostureDamage); }
	if (ImpactVFX && GetWorld())
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ImpactVFX, HitLocation, FRotator::ZeroRotator, FVector(bIsBoss ? 1.4f : 0.9f));
	}
	if (AAshboundCharacter* PC = Cast<AAshboundCharacter>(Attacker))
	{
		if (PC->GetCombatStateComponent() && PC->GetCombatStateComponent()->FeedbackData)
		{
			if (USoundBase* SFX = PC->GetCombatStateComponent()->FeedbackData->FleshSlashSFX)
			{
				UGameplayStatics::PlaySoundAtLocation(GetWorld(), SFX, HitLocation, 1.0f, FMath::FRandRange(0.88f, 1.08f));
			}
		}
	}
}

void AAshboundCreatureBoss::TryDamagePlayer(AActor* PlayerActor, float Dmg, float PostDmg, float RangeCheck, bool bAllowDodgeIFrames)
{
	AAshboundCharacter* PC = Cast<AAshboundCharacter>(PlayerActor);
	if (!PC || !PC->GetPostureComponent() || !PC->GetPostureComponent()->IsAlive()) { return; }
	if (FVector::Dist(GetActorLocation(), PC->GetActorLocation()) > RangeCheck) { return; }
	if (bAllowDodgeIFrames && PC->GetCombatStateComponent() && PC->GetCombatStateComponent()->HasTag(AshboundTags::Status_IFrames))
	{
		return;
	}
	PC->GetPostureComponent()->ApplyHealthDamage(Dmg);
	if (PostDmg > 0.0f) { PC->GetPostureComponent()->ApplyPostureDamage(PostDmg); }
	if (PC->GetCombatStateComponent()) { PC->GetCombatStateComponent()->ApplyBriefHitStun(0.28f); }
}

void AAshboundCreatureBoss::HandleCreatureDied(AActor* DeadActor)
{
	if (State == EAIState::Dead) { return; }
	EnterState(EAIState::Dead);
	bEncounterActive = false;

	if (AAshboundCharacter* PC = Cast<AAshboundCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0)))
	{
		PC->AddAshRunes(AshReward);
		if (bIsBoss)
		{
			bDefeatedRecorded = true;
			if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(PC->GetController()))
			{
				AshPC->StopBossMusic();
				if (!GuardianId.IsNone()) { AshPC->MarkWorldGuardianDefeated(GuardianId); }
				AshPC->ShowWorldNotice(
					FText::FromString(FString::Printf(TEXT("%s SLAIN"), *DisplayName.ToString().ToUpper())),
					FText::FromString(FString::Printf(TEXT("Great ash scatters on the wind. +%d Ash."), AshReward)));
			}
		}
	}
}

void AAshboundCreatureBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == EAIState::Dead) { return; }

	StateTimer += DeltaSeconds;
	AttackCooldown = FMath::Max(0.0f, AttackCooldown - DeltaSeconds);
	AerialCooldown = FMath::Max(0.0f, AerialCooldown - DeltaSeconds);

	AActor* PlayerActor = GetWorld() ? UGameplayStatics::GetPlayerCharacter(GetWorld(), 0) : nullptr;
	if (!PlayerActor) { return; }
	const float Dist = FVector::Dist2D(GetActorLocation(), PlayerActor->GetActorLocation());
	const float HomeDist = FVector::Dist2D(GetActorLocation(), HomeTransform.GetLocation());

	if (State == EAIState::Dormant)
	{
		if (Dist <= AggroRange)
		{
			bEncounterActive = true;
			if (bIsBoss && GetWorld())
			{
				if (AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
				{
					AshPC->StartBossMusic();
				}
			}
			EnterState((CreatureKind == EAshboundCreatureKind::AshwingDrake) ? EAIState::IntroRoar : EAIState::Pursuit);
		}
		return;
	}

	// Cleanly disengage boss bar, music, and aggro if the player rides out of the arena (even mid-swoop)!
	const bool bPlayerEscaped = Dist > FMath::Max(AggroRange * 1.45f, 4400.0f);
	const bool bOutsideLeash = HomeDist > LeashRadius && State != EAIState::Landing && State != EAIState::AerialSwoop;
	if (bOutsideLeash || bPlayerEscaped)
	{
		ResetCombatActor_Implementation();
		return;
	}

	const FVector ToPlayer = (PlayerActor->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!ToPlayer.IsNearlyZero() && State != EAIState::AerialSwoop)
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.0f, ToPlayer.Rotation().Yaw, 0.0f), DeltaSeconds, 4.5f));
	}

	switch (State)
	{
	case EAIState::IntroRoar:
		if (StateTimer >= 1.55f) { EnterState(EAIState::Pursuit); }
		break;

	case EAIState::Pursuit:
		if (CreatureKind == EAshboundCreatureKind::AshwingDrake && AerialCooldown <= 0.0f)
		{
			AerialCooldown = 14.5f;
			EnterState(EAIState::Takeoff);
			return;
		}
		if (Dist <= BiteRange * 0.88f && AttackCooldown <= 0.0f)
		{
			EnterState(EAIState::BiteWindup);
			return;
		}
		AddMovementInput(ToPlayer, 1.0f);
		break;

	case EAIState::BiteWindup:
		if (!bHitAppliedThisBite && StateTimer >= 0.42f)
		{
			bHitAppliedThisBite = true;
			TryDamagePlayer(PlayerActor, BiteDamage, BiteDamage * 0.8f, BiteRange);
		}
		if (StateTimer >= 0.90f)
		{
			AttackCooldown = (CreatureKind == EAshboundCreatureKind::AshwingDrake) ? 1.5f : 1.15f;
			EnterState(EAIState::BiteRecover);
		}
		break;

	case EAIState::BiteRecover:
		if (StateTimer >= 0.55f) { EnterState(EAIState::Pursuit); }
		break;

	case EAIState::Takeoff:
	{
		const float TargetZ = GroundZ + 820.0f;
		FVector Pos = GetActorLocation();
		Pos.Z = FMath::FInterpTo(Pos.Z, TargetZ, DeltaSeconds, 2.4f);
		SetActorLocation(Pos);
		if (StateTimer >= 1.75f) { EnterState(EAIState::AerialSwoop); }
		break;
	}

	case EAIState::AerialSwoop:
	{
		OrbitAngle += DeltaSeconds * 0.72f;
		const FVector Center = HomeTransform.GetLocation();
		const float HoverZ = GroundZ + 760.0f + 70.0f * FMath::Sin(StateTimer * 2.2f);
		const FVector Desired(Center.X + FMath::Cos(OrbitAngle) * 1350.0f, Center.Y + FMath::Sin(OrbitAngle) * 1350.0f, HoverZ);
		SetActorLocation(FMath::VInterpTo(GetActorLocation(), Desired, DeltaSeconds, 2.2f));
		const FRotator AimAtPlayer = (PlayerActor->GetActorLocation() - GetActorLocation()).Rotation();
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.0f, AimAtPlayer.Yaw, 0.0f), DeltaSeconds, 3.8f));

		if (BreathVFXComp)
		{
			BreathVFXComp->SetWorldRotation((PlayerActor->GetActorLocation() - BreathVFXComp->GetComponentLocation()).Rotation());
		}

		// Scorching dragonfire cone damage every 0.45s strictly inside the aimed breath cone!
		FireDamageTickTimer -= DeltaSeconds;
		if (FireDamageTickTimer <= 0.0f && BreathVFXComp)
		{
			FireDamageTickTimer = 0.45f;
			const FVector ToPlayer3D = PlayerActor->GetActorLocation() - BreathVFXComp->GetComponentLocation();
			const float BreathDist = ToPlayer3D.Size();
			if (BreathDist > KINDA_SMALL_NUMBER && BreathDist <= 2100.0f &&
				FVector::DotProduct(BreathVFXComp->GetForwardVector(), ToPlayer3D / BreathDist) >= 0.72f)
			{
				TryDamagePlayer(PlayerActor, 11.0f, 8.0f, 2200.0f, /*bAllowDodgeIFrames=*/true);
			}
		}
		if (StateTimer >= 5.2f) { EnterState(EAIState::Landing); }
		break;
	}

	case EAIState::Landing:
	{
		const float LandZ = SampleTerrainZ(GetActorLocation()) + GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FVector Pos = GetActorLocation();
		Pos.Z = FMath::FInterpTo(Pos.Z, LandZ, DeltaSeconds, 2.8f);
		SetActorLocation(Pos);
		if (FMath::Abs(Pos.Z - LandZ) < 18.0f || StateTimer >= 2.2f)
		{
			Pos.Z = LandZ;
			SetActorLocation(Pos);
			EnterState(EAIState::Pursuit);
		}
		break;
	}
	default:
		break;
	}
}
