#include "AI/AshboundEnemy.h"
#include "AI/AshboundAIController.h"
#include "AI/CombatAIComponent.h"
#include "World/AshboundWorldSubsystem.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/WeaponTraceComponent.h"
#include "MotionWarpingComponent.h"
#include "Animation/AnimInstance.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

AAshboundEnemy::AAshboundEnemy()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
	GetCapsuleComponent()->CanCharacterStepUpOn = ECB_No;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCharacterMovement()->MaxWalkSpeed = 380.0f;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	if (FNavMovementProperties* NavProps = GetCharacterMovement()->GetNavMovementProperties())
	{
		NavProps->bUseAccelerationForPaths = true;
	}

	AIControllerClass = AAshboundAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	CombatStateComp = CreateDefaultSubobject<UCombatStateComponent>(TEXT("CombatStateComp"));
	PostureComp = CreateDefaultSubobject<UPostureComponent>(TEXT("PostureComp"));
	WeaponTraceComp = CreateDefaultSubobject<UWeaponTraceComponent>(TEXT("WeaponTraceComp"));
	CombatAIComp = CreateDefaultSubobject<UCombatAIComponent>(TEXT("CombatAIComp"));
	MotionWarpingComp = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComp"));

	KatanaMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KatanaMeshComp"));
	KatanaMeshComp->SetupAttachment(GetMesh(), TEXT("weapon_base"));
	KatanaMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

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

void AAshboundEnemy::BeginPlay()
{
	Super::BeginPlay();
	if (bWorldEnemy)
	{
		if (UWorld* World = GetWorld())
		{
			const FVector Loc = GetActorLocation();
			const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.0f;
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AshboundEnemyGround), false, this);
			if (World->LineTraceSingleByChannel(Hit, Loc + FVector(0.0f, 0.0f, 40.0f), Loc - FVector(0.0f, 0.0f, 360.0f), ECC_WorldStatic, Params))
			{
				const float TargetZ = Hit.ImpactPoint.Z + HalfHeight + 2.0f;
				SetActorLocation(FVector(Loc.X, Loc.Y, TargetZ), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
		if (CombatAIComp)
		{
			CombatAIComp->bIsFeelGauntletDummy = false;
			CombatAIComp->bAwaitEncounterActivation = false;
		}
	}
	InitialSpawnTransform = GetActorTransform();
	bHasCapturedSpawnTransform = true;
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->RegisterEnemy(this);
	}
}

void AAshboundEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->UnregisterEnemy(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AAshboundEnemy::NotifyDanger_Implementation(const FVector& DangerLocation, AActor* DangerSource, EPerilousType PerilousType)
{
	if (CombatAIComp)
	{
		CombatAIComp->OnIncomingDanger(DangerSource, PerilousType);
	}
}

void AAshboundEnemy::ResetCombatActor_Implementation()
{
	if (bHasCapturedSpawnTransform)
	{
		SetActorTransform(InitialSpawnTransform, false, nullptr, ETeleportType::TeleportPhysics);
	}
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	if (UCapsuleComponent* Cap = GetCapsuleComponent())
	{
		Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->SetMovementMode(MOVE_Walking);
	}
	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
		{
			AnimInst->StopAllMontages(0.0f);
		}
	}

	if (CombatStateComp)
	{
		CombatStateComp->ResetToIdle();
	}
	if (bWorldEnemy && PostureComp)
	{
		PostureComp->RestoreAll();
	}
	if (CombatAIComp)
	{
		CombatAIComp->ResetAI();
	}
}
