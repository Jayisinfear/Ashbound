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
