#include "AshboundPilgrimCommandlet.h"
#include "AshboundMapFloorHelpers.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/AshboundEnemy.h"
#include "AI/CombatAIComponent.h"
#include "Engine/DirectionalLight.h"
#include "Model.h"
#include "Engine/Blueprint.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factories/WorldFactory.h"
#include "GameFramework/PlayerStart.h"
#include "Builders/CubeBuilder.h"
#include "Components/BrushComponent.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "World/AshboundExplorationReward.h"
#include "World/AshboundFloorSupport.h"
#include "World/BossArenaGate.h"
#include "World/GrapplePoint.h"
#include "World/SculptorsIdol.h"

namespace
{
	UStaticMesh* LoadMesh(const TCHAR* Path)
	{
		return LoadObject<UStaticMesh>(nullptr, Path);
	}

	UMaterialInterface* LoadMat(const TCHAR* Path)
	{
		return LoadObject<UMaterialInterface>(nullptr, Path);
	}

	bool SaveMapPackage(UWorld* World)
	{
		if (!World || !World->GetOutermost()) { return false; }
		UPackage* Package = World->GetOutermost();
		Package->MarkPackageDirty();
		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetMapPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.Error = GError;
		Args.bWarnOfLongFilename = false;
		return UPackage::SavePackage(Package, World, *Filename, Args);
	}

	bool SaveAssetPackage(UObject* Asset)
	{
		if (!Asset || !Asset->GetOutermost()) { return false; }
		UPackage* Package = Asset->GetOutermost();
		Package->MarkPackageDirty();
		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.Error = GError;
		Args.bWarnOfLongFilename = false;
		return UPackage::SavePackage(Package, Asset, *Filename, Args);
	}

	void EnableNaniteMaterial(const TCHAR* AssetPath)
	{
		if (UMaterial* Material = LoadObject<UMaterial>(nullptr, AssetPath); Material && !Material->GetUsageByFlag(MATUSAGE_Nanite))
		{
			Material->SetUsageByFlag(MATUSAGE_Nanite, true);
			Material->PostEditChange();
			if (!SaveAssetPackage(Material))
			{
				UE_LOG(LogTemp, Warning, TEXT("[PilgrimTrial] Could not save Nanite usage on %s"), *Material->GetPathName());
			}
		}
	}

	void ConfigureRuntimeNavMesh(ARecastNavMesh* NavData)
	{
		if (!NavData) { return; }
		if (FEnumProperty* RuntimeGeneration = FindFProperty<FEnumProperty>(ARecastNavMesh::StaticClass(), TEXT("RuntimeGeneration")))
		{
			RuntimeGeneration->GetUnderlyingProperty()->SetIntPropertyValue(
				RuntimeGeneration->ContainerPtrToValuePtr<void>(NavData), static_cast<int64>(ERuntimeGenerationType::Dynamic));
		}
		if (FBoolProperty* ForceRebuild = FindFProperty<FBoolProperty>(ARecastNavMesh::StaticClass(), TEXT("bForceRebuildOnLoad")))
		{
			ForceRebuild->SetPropertyValue_InContainer(NavData, true);
		}
		NavData->MarkPackageDirty();
	}
}

UAshboundPilgrimCommandlet::UAshboundPilgrimCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UAshboundPilgrimCommandlet::Main(const FString& Params)
{
	if (Params.Contains(TEXT("RepairTrialLighting"), ESearchCase::IgnoreCase))
	{
		UPackage* Package = LoadPackage(nullptr, TEXT("/Game/Ashbound/Maps/L_AshenPilgrimTrial"), LOAD_None);
		UWorld* World = Package ? UWorld::FindWorldInPackage(Package) : nullptr;
		if (!World) { return 1; }
		TArray<AStaticMeshActor*> OldFloors;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("PilgrimFloorVisual"))) { OldFloors.Add(*It); continue; }
			UStaticMeshComponent* Component = It->GetStaticMeshComponent();
			UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
			if (!Mesh || !Mesh->GetPathName().StartsWith(TEXT("/Game/LevelPrototyping/Meshes/"))) { continue; }
			if (!It->GetRootComponent()) { continue; }
			USceneComponent* Root = It->GetRootComponent();
			const FVector Scale = Root->GetRelativeScale3D();
			if (Scale.X <= 20 || Scale.Y <= 20) { continue; }
			OldFloors.Add(*It);
		}
		UStaticMesh* FloorCube = LoadMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!FloorCube) { return 1; }
		for (AStaticMeshActor* Floor : OldFloors) { World->DestroyActor(Floor); }
		AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0, 0, -25), FRotator::ZeroRotator);
		if (!Floor) { return 1; }
		UStaticMeshComponent* FloorMesh = Floor->GetStaticMeshComponent();
		FloorMesh->SetMobility(EComponentMobility::Movable);
		FloorMesh->SetStaticMesh(FloorCube);
		FloorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (UMaterialInterface* Mat = LoadMat(TEXT("/Game/Ashbound/Materials/M_StoneFloor.M_StoneFloor"))) { FloorMesh->SetMaterial(0, Mat); }
		Floor->SetActorScale3D(FVector(34, 24, 0.5f));
		FloorMesh->SetMobility(EComponentMobility::Static);
		Floor->Tags.Add(TEXT("PilgrimFloorVisual"));
		UE_LOG(LogTemp, Display, TEXT("[TrialPresentation] Replaced %d floor meshes"), OldFloors.Num());
		ConfigureAshboundTrialLighting(World);
		return SaveMapPackage(World) ? 0 : 1;
	}
	if (Params.Contains(TEXT("RepairFloors"), ESearchCase::IgnoreCase))
	{
		struct FFloorArea { FVector Center; FVector Extent; };
		struct FFloorMap { FString Path; TArray<FFloorArea> Areas; };
		TArray<FFloorMap> Maps;
		FFloorMap& Arena = Maps.AddDefaulted_GetRef();
		Arena.Path = TEXT("/Game/Ashbound/Maps/L_AshboundArena");
		Arena.Areas.Add({ FVector(-950, 0, -25), FVector(2250, 2200, 25) });
		Arena.Areas.Add({ FVector(1525, 0, -25), FVector(1025, 2200, 25) });
		FFloorMap& Trial = Maps.AddDefaulted_GetRef();
		Trial.Path = TEXT("/Game/Ashbound/Maps/L_AshenPilgrimTrial");
		Trial.Areas.Add({ FVector(0, 0, -25), FVector(1700, 1200, 25) });
		for (const auto& Map : Maps)
		{
			UPackage* Package = LoadPackage(nullptr, *Map.Path, LOAD_None);
			UWorld* World = Package ? UWorld::FindWorldInPackage(Package) : nullptr;
			if (!World) { UE_LOG(LogTemp, Error, TEXT("[FloorRepair] Cannot load %s"), *Map.Path); return 1; }
			TArray<AAshboundFloorSupport*> OldSupports;
			for (TActorIterator<AAshboundFloorSupport> It(World); It; ++It) { OldSupports.Add(*It); }
			for (AAshboundFloorSupport* Support : OldSupports) { World->DestroyActor(Support); }
			TArray<AStaticMeshActor*> OldVisuals;
			for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
			{
				if (It->ActorHasTag(TEXT("FloorRepairVisual"))) { OldVisuals.Add(*It); }
			}
			for (AStaticMeshActor* Visual : OldVisuals) { World->DestroyActor(Visual); }
			int32 Index = 0;
			for (const FFloorArea& Area : Map.Areas)
			{
				const FTransform Transform(FRotator::ZeroRotator, Area.Center);
				AAshboundFloorSupport* Support = World->SpawnActorDeferred<AAshboundFloorSupport>(AAshboundFloorSupport::StaticClass(), Transform);
				if (!Support) { return 1; }
				Support->SetFloorExtent(Area.Extent);
				Support->FinishSpawning(Transform);
				UE_LOG(LogTemp, Display, TEXT("[FloorRepair] %s support %d added"), *Map.Path, Index++);
			}
			if (!SaveMapPackage(World)) { return 1; }
		}
		return 0;
	}
	EnableNaniteMaterial(TEXT("/Game/Ashbound/Materials/M_StoneFloor.M_StoneFloor"));
	EnableNaniteMaterial(TEXT("/Game/Ashbound/Materials/M_StonePath.M_StonePath"));
	EnableNaniteMaterial(TEXT("/Game/Ashbound/Materials/M_TempleWall.M_TempleWall"));
	EnableNaniteMaterial(TEXT("/Game/Ashbound/Materials/M_DarkTimber.M_DarkTimber"));
	EnableNaniteMaterial(TEXT("/Game/Ashbound/Materials/M_RoofSlate.M_RoofSlate"));
	EnableNaniteMaterial(TEXT("/Game/Ashbound/Materials/M_IdolStone.M_IdolStone"));
	if (Params.Contains(TEXT("PatchArena"), ESearchCase::IgnoreCase))
	{
		UPackage* ArenaPackage = LoadPackage(nullptr, TEXT("/Game/Ashbound/Maps/L_AshboundArena"), LOAD_None);
		UWorld* ArenaWorld = ArenaPackage ? UWorld::FindWorldInPackage(ArenaPackage) : nullptr;
		if (!ArenaWorld)
		{
			UE_LOG(LogTemp, Error, TEXT("[PilgrimTrial] Could not load the existing Ashbound arena."));
			return 1;
		}
		TArray<AAshboundEnemy*> CourtyardEnemies;
		for (TActorIterator<AAshboundEnemy> It(ArenaWorld); It; ++It)
		{
			if (AAshboundEnemy* Enemy = *It; Enemy && !Cast<AAshboundBossCharacter>(Enemy))
			{
				CourtyardEnemies.Add(Enemy);
			}
		}
		CourtyardEnemies.Sort([](const AAshboundEnemy& A, const AAshboundEnemy& B) { return A.GetName() < B.GetName(); });
		static const ECombatAIStyle Styles[] = { ECombatAIStyle::Duelist, ECombatAIStyle::Aggressor, ECombatAIStyle::Sentinel, ECombatAIStyle::Duelist };
		int32 Patched = 0;
		for (int32 Index = 0; Index < CourtyardEnemies.Num(); ++Index)
		{
			AAshboundEnemy* Enemy = CourtyardEnemies[Index];
			UCombatAIComponent* AI = Enemy ? Enemy->GetCombatAIComponent() : nullptr;
			if (!AI || Index >= UE_ARRAY_COUNT(Styles)) { continue; }
			AI->bIsFeelGauntletDummy = false;
			AI->bAwaitEncounterActivation = false;
			AI->CombatStyle = Styles[Index];
			AI->RandomSeed = 1401 + Index;
			++Patched;
		}
		if (UNavigationSystemV1* NavSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(ArenaWorld))
		{
			for (TActorIterator<ANavMeshBoundsVolume> NavVolumeIt(ArenaWorld); NavVolumeIt; ++NavVolumeIt)
			{
				NavSystem->OnNavigationBoundsUpdated(*NavVolumeIt);
			}
			NavSystem->Tick(0.0f);
			FNavigationSystem::Build(*ArenaWorld);
		}
		for (TActorIterator<ARecastNavMesh> NavDataIt(ArenaWorld); NavDataIt; ++NavDataIt)
		{
			ConfigureRuntimeNavMesh(*NavDataIt);
		}
		const bool bSaved = Patched == UE_ARRAY_COUNT(Styles) && SaveMapPackage(ArenaWorld);
		if (bSaved)
		{
			UE_LOG(LogTemp, Display, TEXT("[PilgrimTrial] Live arena archetypes: %d/%d; save=ok"), Patched, static_cast<int32>(UE_ARRAY_COUNT(Styles)));
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("[PilgrimTrial] Live arena archetypes: %d/%d; save failed"), Patched, static_cast<int32>(UE_ARRAY_COUNT(Styles)));
		}
		return bSaved ? 0 : 1;
	}

	const FString MapPath = TEXT("/Game/Ashbound/Maps/L_AshenPilgrimTrial");
	const FString MapFile = FPackageName::LongPackageNameToFilename(MapPath, FPackageName::GetMapPackageExtension());
	if (FPaths::FileExists(MapFile) && !Params.Contains(TEXT("Force"), ESearchCase::IgnoreCase))
	{
		UE_LOG(LogTemp, Display, TEXT("[PilgrimTrial] Map already exists; use -Force to rebuild only this map."));
		return 0;
	}
	if (FPaths::FileExists(MapFile))
	{
		IFileManager::Get().Delete(*MapFile, false, true);
	}

	UStaticMesh* Cube = LoadMesh(TEXT("/Game/LevelPrototyping/Meshes/SM_Cube.SM_Cube"));
	UStaticMesh* ChamferCube = LoadMesh(TEXT("/Game/LevelPrototyping/Meshes/SM_ChamferCube.SM_ChamferCube"));
	UStaticMesh* Cylinder = LoadMesh(TEXT("/Game/LevelPrototyping/Meshes/SM_Cylinder.SM_Cylinder"));
	UStaticMesh* Torii = LoadMesh(TEXT("/Game/Ashbound/Meshes/Blender/SM_AshboundTorii.SM_AshboundTorii"));
	UStaticMesh* Toro = LoadMesh(TEXT("/Game/Ashbound/Meshes/Blender/SM_ToroLantern.SM_ToroLantern"));
	UMaterialInterface* FloorMat = LoadMat(TEXT("/Game/Ashbound/Materials/M_StoneFloor.M_StoneFloor"));
	UMaterialInterface* PathMat = LoadMat(TEXT("/Game/Ashbound/Materials/M_StonePath.M_StonePath"));
	UMaterialInterface* WallMat = LoadMat(TEXT("/Game/Ashbound/Materials/M_TempleWall.M_TempleWall"));
	UMaterialInterface* TimberMat = LoadMat(TEXT("/Game/Ashbound/Materials/M_DarkTimber.M_DarkTimber"));
	UMaterialInterface* RoofMat = LoadMat(TEXT("/Game/Ashbound/Materials/M_RoofSlate.M_RoofSlate"));
	UMaterialInterface* ToriiMat = LoadMat(TEXT("/Game/Ashbound/Materials/M_ToriiCrimson.M_ToriiCrimson"));
	UMaterialInterface* IdolMat = LoadMat(TEXT("/Game/Ashbound/Materials/M_IdolStone.M_IdolStone"));
	UMaterialInterface* EmberMat = LoadMat(TEXT("/Game/Ashbound/Materials/M_IdolEmber.M_IdolEmber"));
	UBlueprint* PlayerBP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundPlayer.BP_AshboundPlayer"));
	UBlueprint* EnemyBP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundDummy.BP_AshboundDummy"));
	UBlueprint* BossBP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundBoss.BP_AshboundBoss"));
	UBlueprint* GameModeBP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundGameMode.BP_AshboundGameMode"));
	if (!Cube || !ChamferCube || !Cylinder || !FloorMat || !PlayerBP || !EnemyBP || !BossBP || !GameModeBP ||
		!PlayerBP->GeneratedClass || !EnemyBP->GeneratedClass || !BossBP->GeneratedClass || !GameModeBP->GeneratedClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[PilgrimTrial] Required mesh, material, or Ashbound Blueprint is missing. No map was created."));
		return 1;
	}

	UPackage* Package = CreatePackage(*MapPath);
	if (!Package) { return 1; }
	UWorldFactory* Factory = NewObject<UWorldFactory>();
	Factory->bInformEngineOfWorld = false;
	Factory->bCreateWorldPartition = false;
	Factory->WorldType = EWorldType::Editor;
	UWorld* World = Cast<UWorld>(Factory->FactoryCreateNew(UWorld::StaticClass(), Package,
		TEXT("L_AshenPilgrimTrial"), RF_Public | RF_Standalone, nullptr, GWarn));
	if (!World)
	{
		UE_LOG(LogTemp, Error, TEXT("[PilgrimTrial] WorldFactory could not create the level."));
		return 1;
	}

	auto Block = [World](const FVector& Location, const FVector& Scale, UStaticMesh* Mesh,
		UMaterialInterface* Material, const FRotator& Rotation = FRotator::ZeroRotator, bool bCollision = true)
	{
		if (!Mesh) { return; }
		if (AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation))
		{
			UStaticMeshComponent* Component = Actor->GetStaticMeshComponent();
			Component->SetMobility(EComponentMobility::Movable);
			Component->SetStaticMesh(Mesh);
			if (Material) { Component->SetMaterial(0, Material); }
			if (!bCollision) { Component->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
			Actor->SetActorScale3D(Scale);
			Component->SetMobility(EComponentMobility::Static);
		}
	};

	// A long stone lane with framed encounter bays and an open side branch for grappling.
	AddAshboundFloorSupport(World, FVector(0, 0, -25), FVector(1700, 1200, 25));
	Block(FVector(0.0f, 0.0f, -25.0f), FVector(34.0f, 24.0f, 0.5f), LoadMesh(TEXT("/Engine/BasicShapes/Cube.Cube")), FloorMat, FRotator::ZeroRotator, false);
	Block(FVector(0.0f, 1220.0f, 110.0f), FVector(34.0f, 0.42f, 2.2f), ChamferCube, WallMat);
	Block(FVector(0.0f, -1220.0f, 110.0f), FVector(34.0f, 0.42f, 2.2f), ChamferCube, WallMat);
	for (int32 Index = 0; Index < 18; ++Index)
	{
		const float X = -1440.0f + Index * 170.0f;
		Block(FVector(X, 0.0f, 2.0f), FVector(0.72f, 3.7f, 0.025f), ChamferCube, PathMat, FRotator::ZeroRotator, false);
	}
	Block(FVector(520.0f, 660.0f, 140.0f), FVector(4.8f, 4.8f, 0.34f), ChamferCube, IdolMat);
	Block(FVector(250.0f, -360.0f, 65.0f), FVector(2.0f, 3.3f, 0.35f), Cube, PathMat, FRotator(0.0f, 0.0f, -14.0f));
	Block(FVector(390.0f, -510.0f, 102.0f), FVector(2.0f, 3.3f, 0.35f), Cube, PathMat, FRotator(0.0f, 0.0f, -14.0f));
	for (float X : { -800.0f, -260.0f, 360.0f, 880.0f })
	{
		for (float Side : { -820.0f, 820.0f })
		{
			Block(FVector(X, Side, 210.0f), FVector(0.38f, 0.38f, 4.0f), Cylinder, TimberMat);
			Block(FVector(X, Side, 430.0f), FVector(1.1f, 1.1f, 0.2f), ChamferCube, RoofMat, FRotator::ZeroRotator, false);
			if (APointLight* Lamp = World->SpawnActor<APointLight>(FVector(X, Side, 235.0f), FRotator::ZeroRotator))
			{
				if (UPointLightComponent* PointLight = Cast<UPointLightComponent>(Lamp->GetLightComponent()))
				{
					PointLight->SetIntensity(420.0f);
					PointLight->SetAttenuationRadius(780.0f);
					PointLight->SetLightColor(FColor(255, 150, 76));
					PointLight->SetCastShadows(false);
				}
			}
		}
	}
	if (Torii)
	{
		Block(FVector(-980.0f, 0.0f, 0.0f), FVector(0.68f), Torii, ToriiMat);
		Block(FVector(900.0f, 0.0f, 0.0f), FVector(0.78f), Torii, ToriiMat);
	}
	if (Toro)
	{
		for (float X : { -720.0f, -130.0f, 470.0f, 1110.0f })
		{
			for (float Side : { -710.0f, 710.0f })
			{
				Block(FVector(X, Side, 0.0f), FVector(0.38f), Toro, IdolMat, FRotator::ZeroRotator, false);
			}
		}
	}
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0.0f, 0.0f, 1250.0f), FRotator(-22.0f, -38.0f, 0.0f)))
	{
		Sun->GetLightComponent()->SetIntensity(1.55f);
		Sun->GetLightComponent()->SetLightColor(FColor(190, 194, 220));
	}
	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector::ZeroVector, FRotator::ZeroRotator))
	{
		Fog->GetComponent()->FogDensity = 0.012f;
		Fog->GetComponent()->FogHeightFalloff = 0.22f;
		Fog->GetComponent()->StartDistance = 250.0f;
	}
	ConfigureAshboundTrialLighting(World);
	World->SpawnActor<APlayerStart>(FVector(-1440.0f, 0.0f, 104.0f), FRotator::ZeroRotator);
	if (ASculptorsIdol* Idol = World->SpawnActor<ASculptorsIdol>(FVector(-1230.0f, -470.0f, 0.0f), FRotator::ZeroRotator))
	{
		if (Idol->GetIdolBaseMesh()) { Idol->GetIdolBaseMesh()->SetMaterial(0, IdolMat); }
		if (Idol->GetIdolPillarMesh()) { Idol->GetIdolPillarMesh()->SetMaterial(0, IdolMat); }
		if (Idol->GetIdolFlameMesh() && EmberMat) { Idol->GetIdolFlameMesh()->SetMaterial(0, EmberMat); }
	}

	const auto SpawnFoe = [World, EnemyBP](const FVector& Location, ECombatAIStyle Style, int32 Seed)
	{
		AAshboundEnemy* Enemy = World->SpawnActor<AAshboundEnemy>(EnemyBP->GeneratedClass, Location, FRotator(0.0f, 180.0f, 0.0f));
		if (Enemy && Enemy->GetCombatAIComponent())
		{
			UCombatAIComponent* AI = Enemy->GetCombatAIComponent();
			AI->bIsFeelGauntletDummy = false;
			AI->bAwaitEncounterActivation = false;
			AI->CombatStyle = Style;
			AI->RandomSeed = Seed;
		}
		return Enemy;
	};
	SpawnFoe(FVector(-430.0f, 0.0f, 98.0f), ECombatAIStyle::Duelist, 2501);
	SpawnFoe(FVector(120.0f, 0.0f, 98.0f), ECombatAIStyle::Aggressor, 2502);
	SpawnFoe(FVector(450.0f, 600.0f, 98.0f), ECombatAIStyle::Sentinel, 2503);
	World->SpawnActor<AAshboundExplorationReward>(FVector(340.0f, -660.0f, 70.0f), FRotator::ZeroRotator);
	World->SpawnActor<AGrapplePoint>(FVector(520.0f, 660.0f, 510.0f), FRotator::ZeroRotator);
	AAshboundBossCharacter* Boss = World->SpawnActor<AAshboundBossCharacter>(BossBP->GeneratedClass,
		FVector(1330.0f, 0.0f, 106.0f), FRotator(0.0f, 180.0f, 0.0f));
	if (Boss && Boss->GetCombatAIComponent()) { Boss->GetCombatAIComponent()->bAwaitEncounterActivation = true; }
	if (ABossArenaGate* Gate = World->SpawnActor<ABossArenaGate>(FVector(880.0f, 0.0f, 180.0f), FRotator::ZeroRotator))
	{
		Gate->SetLinkedBoss(Boss);
	}
	if (ANavMeshBoundsVolume* NavVolume = World->SpawnActor<ANavMeshBoundsVolume>(FVector(0.0f, 0.0f, 180.0f), FRotator::ZeroRotator))
	{
		NavVolume->Brush = NewObject<UModel>(NavVolume, NAME_None, RF_Transactional);
		NavVolume->Brush->Initialize(NavVolume, true);
		UCubeBuilder* CubeBuilder = NewObject<UCubeBuilder>();
		CubeBuilder->X = 4200.0f;
		CubeBuilder->Y = 3000.0f;
		CubeBuilder->Z = 1000.0f;
		CubeBuilder->Build(World, NavVolume);
		NavVolume->GetBrushComponent()->Brush = NavVolume->Brush;
		NavVolume->GetBrushComponent()->BuildSimpleBrushCollision();
		NavVolume->GetBrushComponent()->UpdateBounds();
		NavVolume->PostEditChange();
		const FBox NavBounds = NavVolume->GetComponentsBoundingBox(true);
		UE_LOG(LogTemp, Display, TEXT("[PilgrimTrial] Nav bounds valid=%d min=%s max=%s"), NavBounds.IsValid,
			*NavBounds.Min.ToString(), *NavBounds.Max.ToString());
		if (UNavigationSystemV1* NavSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			NavSystem->OnNavigationBoundsUpdated(NavVolume);
			NavSystem->Tick(0.0f);
		}
		FNavigationSystem::Build(*World);
		for (TActorIterator<ARecastNavMesh> NavDataIt(World); NavDataIt; ++NavDataIt)
		{
			ConfigureRuntimeNavMesh(*NavDataIt);
			const FBox BuiltBounds = NavDataIt->GetNavMeshBounds();
			UE_LOG(LogTemp, Display, TEXT("[PilgrimTrial] NavData %s mode=%d bounds valid=%d min=%s max=%s tiles=%d active=%d rebuildOnLoad=%d"),
				*NavDataIt->GetName(), static_cast<int32>(NavDataIt->GetRuntimeGenerationMode()), BuiltBounds.IsValid,
				*BuiltBounds.Min.ToString(), *BuiltBounds.Max.ToString(), NavDataIt->GetNavMeshTilesCount(),
				NavDataIt->GetActiveTileSet().Num(), NavDataIt->NeedsRebuildOnLoad());
		}
	}
	World->GetWorldSettings()->DefaultGameMode = GameModeBP->GeneratedClass;

	FAssetRegistryModule::AssetCreated(World);
	const bool bSaved = SaveMapPackage(World);
	World->DestroyWorld(false);
	if (bSaved)
	{
		UE_LOG(LogTemp, Display, TEXT("[PilgrimTrial] Created %s"), *MapPath);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[PilgrimTrial] Failed to save %s"), *MapPath);
	}
	return bSaved ? 0 : 1;
}
