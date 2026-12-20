#include "Combat/AshboundCameraShake.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"

UAshboundDeflectCameraShake::UAshboundDeflectCameraShake(const FObjectInitializer& ObjInit)
	: Super(ObjInit)
{
	if (UPerlinNoiseCameraShakePattern* Pattern = Cast<UPerlinNoiseCameraShakePattern>(GetRootShakePattern()))
	{
		Pattern->Duration = 0.14f;
		Pattern->BlendInTime = 0.01f;
		Pattern->BlendOutTime = 0.08f;
		Pattern->LocationAmplitudeMultiplier = 1.4f;
		Pattern->LocationFrequencyMultiplier = 16.0f;
		Pattern->RotationAmplitudeMultiplier = 0.9f;
		Pattern->RotationFrequencyMultiplier = 14.0f;
	}
}

UAshboundHeavyHitCameraShake::UAshboundHeavyHitCameraShake(const FObjectInitializer& ObjInit)
	: Super(ObjInit)
{
	if (UPerlinNoiseCameraShakePattern* Pattern = Cast<UPerlinNoiseCameraShakePattern>(GetRootShakePattern()))
	{
		Pattern->Duration = 0.24f;
		Pattern->BlendInTime = 0.01f;
		Pattern->BlendOutTime = 0.14f;
		Pattern->LocationAmplitudeMultiplier = 3.0f;
		Pattern->LocationFrequencyMultiplier = 14.0f;
		Pattern->RotationAmplitudeMultiplier = 1.8f;
		Pattern->RotationFrequencyMultiplier = 12.0f;
	}
}

UAshboundAxeHitCameraShake::UAshboundAxeHitCameraShake(const FObjectInitializer& ObjInit)
	: Super(ObjInit)
{
	if (UPerlinNoiseCameraShakePattern* Pattern = Cast<UPerlinNoiseCameraShakePattern>(GetRootShakePattern()))
	{
		Pattern->Duration = 0.20f;
		Pattern->BlendInTime = 0.01f;
		Pattern->BlendOutTime = 0.11f;
		Pattern->LocationAmplitudeMultiplier = 2.4f;
		Pattern->LocationFrequencyMultiplier = 15.0f;
		Pattern->RotationAmplitudeMultiplier = 1.4f;
		Pattern->RotationFrequencyMultiplier = 13.0f;
		Pattern->Z.Amplitude = 0.8f;
		Pattern->Y.Amplitude = 1.6f;
		Pattern->Yaw.Amplitude = 1.2f;
	}
}

UAshboundHammerSlamCameraShake::UAshboundHammerSlamCameraShake(const FObjectInitializer& ObjInit)
	: Super(ObjInit)
{
	if (UPerlinNoiseCameraShakePattern* Pattern = Cast<UPerlinNoiseCameraShakePattern>(GetRootShakePattern()))
	{
		Pattern->Duration = 0.30f;
		Pattern->BlendInTime = 0.01f;
		Pattern->BlendOutTime = 0.18f;
		Pattern->LocationAmplitudeMultiplier = 4.4f;
		Pattern->LocationFrequencyMultiplier = 12.0f;
		Pattern->RotationAmplitudeMultiplier = 2.4f;
		Pattern->RotationFrequencyMultiplier = 10.0f;
		Pattern->Z.Amplitude = 2.2f;
		Pattern->Pitch.Amplitude = 1.8f;
	}
}

UAshboundWallClankCameraShake::UAshboundWallClankCameraShake(const FObjectInitializer& ObjInit)
	: Super(ObjInit)
{
	if (UPerlinNoiseCameraShakePattern* Pattern = Cast<UPerlinNoiseCameraShakePattern>(GetRootShakePattern()))
	{
		Pattern->Duration = 0.10f;
		Pattern->BlendInTime = 0.005f;
		Pattern->BlendOutTime = 0.06f;
		Pattern->LocationAmplitudeMultiplier = 1.6f;
		Pattern->LocationFrequencyMultiplier = 28.0f;
		Pattern->RotationAmplitudeMultiplier = 0.8f;
		Pattern->RotationFrequencyMultiplier = 26.0f;
	}
}
