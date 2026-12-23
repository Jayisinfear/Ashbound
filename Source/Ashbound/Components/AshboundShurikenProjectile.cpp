#include "Components/AshboundShurikenProjectile.h"
#include "AI/AshboundCreatureBoss.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Combat/PostureComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AAshboundShurikenProjectile::AAshboundShurikenProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	InitialLifeSpan = 1.6f;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(14.0f);
	CollisionSphere->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollisionSphere->SetGenerateOverlapEvents(true);
	RootComponent = CollisionSphere;

	BladeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BladeMesh"));
	BladeMesh->SetupAttachment(RootComponent);
	BladeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BladeMesh->SetRelativeScale3D(FVector(0.28f, 0.28f, 0.04f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DiscFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (DiscFinder.Succeeded())
	{
		BladeMesh->SetStaticMesh(DiscFinder.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BladeMatFinder(TEXT("/Game/Ashbound/Materials/M_KatanaBlade.M_KatanaBlade"));
	if (BladeMatFinder.Succeeded())
	{
		BladeMesh->SetMaterial(0, BladeMatFinder.Object);
	}

	ProjectileMove = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMove"));
	ProjectileMove->InitialSpeed = 2200.0f;
	ProjectileMove->MaxSpeed = 2400.0f;
	ProjectileMove->ProjectileGravityScale = 0.0f;
	ProjectileMove->bRotationFollowsVelocity = true;
	ProjectileMove->bIsHomingProjectile = false;
	ProjectileMove->HomingAccelerationMagnitude = 6500.0f;
}

void AAshboundShurikenProjectile::BindCollisionDelegates()
{
	if (CollisionSphere)
	{
		CollisionSphere->OnComponentHit.AddUniqueDynamic(this, &AAshboundShurikenProjectile::OnSphereHit);
		CollisionSphere->OnComponentBeginOverlap.AddUniqueDynamic(this, &AAshboundShurikenProjectile::OnSphereOverlap);
	}
}

void AAshboundShurikenProjectile::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	BindCollisionDelegates();
}

void AAshboundShurikenProjectile::InitProjectile(AActor* InOwnerActor, AActor* InHomingTarget, float InDamage, float InPostureDamage)
{
	BindCollisionDelegates();
	InstigatorActor = InOwnerActor;
	if (InOwnerActor)
	{
		SetOwner(InOwnerActor);
		if (APawn* OwnerPawn = Cast<APawn>(InOwnerActor))
		{
			SetInstigator(OwnerPawn);
		}
	}
	HealthDamage = InDamage;
	PostureDamage = InPostureDamage;
	bInitialized = true;

	if (InOwnerActor && CollisionSphere)
	{
		CollisionSphere->IgnoreActorWhenMoving(InOwnerActor, true);
	}
	if (ProjectileMove)
	{
		ProjectileMove->bIsHomingProjectile = false;
		ProjectileMove->HomingTargetComponent = nullptr;
		bool bTargetInOwnerChain = false;
		for (const AActor* Cur = InOwnerActor; Cur != nullptr; Cur = Cur->GetOwner())
		{
			if (Cur == InHomingTarget)
			{
				bTargetInOwnerChain = true;
				break;
			}
		}
		if (InHomingTarget && InHomingTarget != this && !bTargetInOwnerChain && InHomingTarget->GetRootComponent())
		{
			ProjectileMove->bIsHomingProjectile = true;
			ProjectileMove->HomingTargetComponent = InHomingTarget->GetRootComponent();
		}
	}
}

bool AAshboundShurikenProjectile::ShouldIgnoreActor(const AActor* OtherActor) const
{
	if (!bInitialized || !OtherActor || OtherActor == this)
	{
		return true;
	}
	if (OtherActor == GetOwner() || OtherActor == GetInstigator())
	{
		return true;
	}
	if (const AActor* SourceActor = InstigatorActor.Get())
	{
		for (const AActor* Cur = OtherActor; Cur != nullptr; Cur = Cur->GetOwner())
		{
			if (Cur == SourceActor)
			{
				return true;
			}
		}
		// Faction check for pawns (still collide with static world walls/columns!).
		if (OtherActor->FindComponentByClass<UPostureComponent>() && !UCombatStateComponent::AreActorsHostile(SourceActor, OtherActor))
		{
			return true;
		}
	}
	return false;
}

void AAshboundShurikenProjectile::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (BladeMesh)
	{
		BladeMesh->AddLocalRotation(FRotator(0.0f, 1800.0f * DeltaTime, 0.0f));
	}
}

void AAshboundShurikenProjectile::OnSphereHit(
	UPrimitiveComponent* HitComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (ShouldIgnoreActor(OtherActor))
	{
		return;
	}
	HandleImpact(OtherActor, Hit.ImpactPoint.IsZero() ? GetActorLocation() : FVector(Hit.ImpactPoint));
}

void AAshboundShurikenProjectile::OnSphereOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (ShouldIgnoreActor(OtherActor))
	{
		return;
	}
	if (OtherActor->FindComponentByClass<UPostureComponent>() || Cast<AAshboundCreatureBoss>(OtherActor))
	{
		const FVector Loc = bFromSweep ? FVector(SweepResult.ImpactPoint) : GetActorLocation();
		HandleImpact(OtherActor, Loc);
	}
}

void AAshboundShurikenProjectile::HandleImpact(AActor* HitActor, const FVector& ImpactPoint)
{
	if (bHasImpacted)
	{
		return;
	}
	bHasImpacted = true;

	bool bSpawnWorldClank = (HitActor == nullptr);
	if (HitActor)
	{
		if (AAshboundCreatureBoss* Creature = Cast<AAshboundCreatureBoss>(HitActor))
		{
			Creature->ReceiveCreatureDamage(InstigatorActor.Get(), HealthDamage, PostureDamage, ImpactPoint);
		}
		else if (UCombatStateComponent* TargetCombat = HitActor->FindComponentByClass<UCombatStateComponent>())
		{
			// Route strictly through ReceiveBladeHit so i-frames, invulnerability, Deathblow armor & blocks are respected!
			FAttackFrameDataRow ShurikenRow;
			ShurikenRow.AttackId = TEXT("Prosthetic_Shuriken");
			ShurikenRow.HealthDamage = HealthDamage;
			ShurikenRow.PostureDamage = PostureDamage;
			ShurikenRow.BlockedHealthChip = 0.0f;
			ShurikenRow.BlockedPostureDamage = PostureDamage * 0.45f;
			ShurikenRow.DeflectedAttackerPostureDamage = 0.0f;
			ShurikenRow.BlockedPushbackImpulse = 90.0f;
			ShurikenRow.HitPushbackImpulse = 110.0f;
			ShurikenRow.HitstopDuration = 0.025f;
			ShurikenRow.PerilousType = EPerilousType::None;
			ShurikenRow.bBlockable = true;
			ShurikenRow.bDeflectable = true;
			ShurikenRow.bCausesInterrupt = false;
			ShurikenRow.bAttackerHasSuperArmor = true;
			if (AActor* Attacker = InstigatorActor.Get())
			{
				TargetCombat->ReceiveBladeHit(Attacker, ShurikenRow, ImpactPoint);
			}
		}
		else if (!HitActor->FindComponentByClass<UPostureComponent>())
		{
			bSpawnWorldClank = true;
		}
	}

	if (bSpawnWorldClank)
	{
		if (AActor* OwnerActor = InstigatorActor.Get())
		{
			if (const UCombatStateComponent* OwnerCombat = OwnerActor->FindComponentByClass<UCombatStateComponent>())
			{
				if (const UCombatFeedbackDataAsset* Feedback = OwnerCombat->FeedbackData)
				{
					UNiagaraSystem* ClankFX = Feedback->WallClankSparkVFX ? Feedback->WallClankSparkVFX.Get() : Feedback->BlockSparkVFX.Get();
					if (ClankFX && GetWorld())
					{
						UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ClankFX, ImpactPoint);
					}
					USoundBase* ClankSFX = Feedback->WallClankSFX ? Feedback->WallClankSFX.Get() : Feedback->DeflectClangSFX.Get();
					if (ClankSFX && GetWorld())
					{
						UGameplayStatics::PlaySoundAtLocation(GetWorld(), ClankSFX, ImpactPoint, 0.72f * OwnerCombat->SFXVolumeScale, FMath::FRandRange(1.06f, 1.22f));
					}
				}
			}
		}
	}

	Destroy();
}
