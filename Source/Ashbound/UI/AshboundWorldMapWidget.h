#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AshboundWorldMapWidget.generated.h"

class UTexture2D;

USTRUCT()
struct FAshboundMapPoint
{
	GENERATED_BODY()
	FText Name;
	FName Type;
	FName GuardianId;
	FName GraceId;
	FVector2D Position = FVector2D::ZeroVector;
	bool bFastTravelAllowed = false;
	bool bDiscovered = false;
	bool bDefeated = false;
};

UCLASS()
class ASHBOUND_API UAshboundWorldMapWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	TArray<FAshboundMapPoint> Points;
	int32 SelectedPoint = INDEX_NONE;

	/** Half-width/height of the painted world atlas in cm; expands dynamically if landmarks lie outside. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Map")
	double WorldMapExtent = 44000.0;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Atlas;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MapVignetteTex;

	void SetWaypoint(FVector2D Position, const FText& Name);
	void ClearWaypoint();
	bool TryFastTravelSelected();
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
