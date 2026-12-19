#include "Components/AshboundShurikenProjectile.h"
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
	if (OtherActor->FindComponentByClass<UPostureComponent>())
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

	if (HitActor)
	{
		if (UPostureComponent* TargetPosture = HitActor->FindComponentByClass<UPostureComponent>())
		{
			if (TargetPosture->IsAlive())
			{
				TargetPosture->ApplyHealthDamage(HealthDamage);
				TargetPosture->ApplyPostureDamage(PostureDamage, true);
			}
		}
	}

	if (AActor* OwnerActor = InstigatorActor.Get())
	{
		if (const UCombatStateComponent* OwnerCombat = OwnerActor->FindComponentByClass<UCombatStateComponent>())
		{
			if (const UCombatFeedbackDataAsset* Feedback = OwnerCombat->FeedbackData)
			{
				if (Feedback->BlockSparkVFX && GetWorld())
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Feedback->BlockSparkVFX, ImpactPoint);
				}
				if (Feedback->DeflectClangSFX && GetWorld())
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), Feedback->DeflectClangSFX, ImpactPoint);
				}
			}
		}
	}

	Destroy();
}
