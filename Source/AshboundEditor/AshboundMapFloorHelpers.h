#pragma once

#include "Engine/World.h"
#include "World/AshboundFloorSupport.h"
#include "Engine/SkyLight.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/TextureCube.h"
#include "Components/SkyLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "EngineUtils.h"

inline void AddAshboundFloorSupport(UWorld* World, const FVector& Center, const FVector& Extent)
{
	if (!World) { return; }
	const FTransform Transform(FRotator::ZeroRotator, Center);
	if (AAshboundFloorSupport* Support = World->SpawnActorDeferred<AAshboundFloorSupport>(AAshboundFloorSupport::StaticClass(), Transform))
	{
		Support->SetFloorExtent(Extent);
		Support->FinishSpawning(Transform);
	}
}

inline void ConfigureAshboundTrialLighting(UWorld* World)
{
	if (!World) { return; }
	ASkyLight* Sky = nullptr;
	for (TActorIterator<ASkyLight> It(World); It; ++It) { Sky = *It; break; }
	if (!Sky) { Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 1200), FRotator::ZeroRotator); }
	if (Sky)
	{
		USkyLightComponent* Light = Sky->GetLightComponent();
		if (UTextureCube* Night = LoadObject<UTextureCube>(nullptr, TEXT("/Game/Ashbound/Imported/Polyhaven/HDRI/TC_Kloppenheim_2k.TC_Kloppenheim_2k")))
		{
			Light->SourceType = ESkyLightSourceType::SLS_SpecifiedCubemap;
			Light->SetCubemap(Night);
		}
		Light->SetIntensity(1.65f);
		Light->SetLightColor(FColor(122, 152, 232));
		Light->RecaptureSky();
	}
	bool bAtmosphere = false;
	for (TActorIterator<ASkyAtmosphere> It(World); It; ++It) { bAtmosphere = true; break; }
	if (!bAtmosphere) { World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator); }
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		It->GetLightComponent()->SetIntensity(1.95f);
		It->GetLightComponent()->SetLightColor(FColor(225, 178, 162));
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		It->GetComponent()->FogInscatteringLuminance = FLinearColor(0.085f, 0.105f, 0.195f);
	}
	bool bPostProcess = false;
	for (TActorIterator<APostProcessVolume> It(World); It; ++It) { bPostProcess = true; break; }
	if (!bPostProcess)
	{
		if (APostProcessVolume* Volume = World->SpawnActor<APostProcessVolume>())
		{
			Volume->bUnbound = true;
			FPostProcessSettings& Settings = Volume->Settings;
			Settings.bOverride_AutoExposureBias = true; Settings.AutoExposureBias = -0.10f;
			Settings.bOverride_BloomIntensity = true; Settings.BloomIntensity = 0.58f;
			Settings.bOverride_VignetteIntensity = true; Settings.VignetteIntensity = 0.44f;
		}
	}
}
