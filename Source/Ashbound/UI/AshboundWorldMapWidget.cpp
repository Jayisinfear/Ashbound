#include "UI/AshboundWorldMapWidget.h"
#include "AshboundPlayerController.h"
#include "World/AshboundExploration.h"
#include "World/SculptorsIdol.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"

namespace AshboundMapStyle
{
	static const FLinearColor DimOverlay(0.01f, 0.012f, 0.016f, 0.86f);
	static const FLinearColor PanelBg(0.044f, 0.040f, 0.036f, 0.98f);
	static const FLinearColor CardBg(0.072f, 0.066f, 0.058f, 0.98f);
	static const FLinearColor Gold(0.88f, 0.70f, 0.34f, 1.0f);
	static const FLinearColor DimGold(0.36f, 0.29f, 0.19f, 0.95f);
	static const FLinearColor Bronze(0.24f, 0.19f, 0.12f, 0.98f);
	static const FLinearColor Ivory(0.93f, 0.89f, 0.78f, 1.0f);
	static const FLinearColor Muted(0.66f, 0.62f, 0.54f, 1.0f);
	static const FLinearColor GraceEmerald(0.28f, 0.90f, 0.62f, 1.0f);
	static const FLinearColor ShrineAmber(0.96f, 0.74f, 0.30f, 1.0f);
	static const FLinearColor UndiscoveredGrey(0.50f, 0.50f, 0.52f, 0.88f);
	static const FLinearColor BossCrimson(0.94f, 0.26f, 0.18f, 1.0f);
	static const FLinearColor BossDefeated(0.56f, 0.54f, 0.48f, 0.90f);
	static const FLinearColor PlayerCyan(0.22f, 0.88f, 1.0f, 1.0f);
	static const FLinearColor WaypointViolet(0.72f, 0.36f, 1.0f, 1.0f);
	static const FLinearColor BtnPrimary(0.18f, 0.34f, 0.24f, 1.0f);
	static const FLinearColor BtnSecondary(0.24f, 0.19f, 0.12f, 1.0f);
	static const FLinearColor BtnDanger(0.26f, 0.14f, 0.14f, 1.0f);

	static FSlateFontInfo Font(int32 Size, bool bBold = false)
	{
		static TWeakObjectPtr<UFont> CachedReg;
		static TWeakObjectPtr<UFont> CachedBold;
		TWeakObjectPtr<UFont>& Slot = bBold ? CachedBold : CachedReg;
		if (!Slot.IsValid())
		{
			const TCHAR* Path = bBold
				? TEXT("/Game/Ashbound/UI/Fonts/F_AshboundSerifBold.F_AshboundSerifBold")
				: TEXT("/Game/Ashbound/UI/Fonts/F_AshboundSerif.F_AshboundSerif");
			Slot = LoadObject<UFont>(nullptr, Path);
		}
		if (Slot.IsValid())
		{
			FSlateFontInfo Info(Slot.Get(), Size);
			Info.LetterSpacing = bBold ? 38 : 16;
			return Info;
		}
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	static bool IsGraceType(FName Type)
	{
		return Type == TEXT("grace");
	}

	static bool IsHubFastTravelType(FName Type)
	{
		return Type == TEXT("refuge") || Type == TEXT("crossroads") || Type == TEXT("shrine");
	}

	static FLinearColor ColorForPoint(const FAshboundMapPoint& P)
	{
		if (P.Type == TEXT("boss"))
		{
			return P.bDefeated ? BossDefeated : BossCrimson;
		}
		if (IsGraceType(P.Type) || IsHubFastTravelType(P.Type))
		{
			return P.bDiscovered ? GraceEmerald : UndiscoveredGrey;
		}
		return Ivory;
	}

	static FString TypeLabel(const FAshboundMapPoint& P)
	{
		if (P.Type == TEXT("boss"))
		{
			return P.bDefeated ? TEXT("GUARDIAN DEFEATED  •  FAST TRAVEL READY") : TEXT("ACTIVE GUARDIAN");
		}
		if (IsGraceType(P.Type) || IsHubFastTravelType(P.Type))
		{
			return P.bDiscovered
				? TEXT("GRACE DISCOVERED  •  FAST TRAVEL READY")
				: TEXT("UNDISCOVERED GRACE  •  LOCKED");
		}
		FString S = P.Type.ToString().ToUpper();
		return S.IsEmpty() ? TEXT("LANDMARK") : S;
	}
}

namespace
{
class SAshboundAtlas : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SAshboundAtlas) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UAshboundWorldMapWidget>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Owner = Args._Owner;
		if (Owner.IsValid())
		{
			AtlasBrush.SetResourceObject(Owner->Atlas);
			if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(Owner->GetOwningPlayer()))
			{
				if (AAshboundMapPin* Existing = PC->GetWorldMapPin())
				{
					Pin = FVector2D(Existing->GetActorLocation());
					bHasPin = true;
				}
			}
		}
		AtlasBrush.DrawAs = ESlateBrushDrawType::Image;
		if (Owner.IsValid())
		{
			if (!Owner->MapVignetteTex)
			{
				Owner->MapVignetteTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/UI/T_MapVignette.T_MapVignette"));
			}
			if (Owner->MapVignetteTex)
			{
				VignetteBrush.SetResourceObject(Owner->MapVignetteTex);
				VignetteBrush.DrawAs = ESlateBrushDrawType::Image;
				bHasVignette = true;
			}
		}
	}

	FSlateBrush VignetteBrush;
	bool bHasVignette = false;

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(640, 640); }

	double GetExtent() const
	{
		return (Owner.IsValid() && Owner->WorldMapExtent > 1000.0) ? Owner->WorldMapExtent : 44000.0;
	}

	FVector2D Project(FVector2D World, FVector2D Size) const
	{
		const double E = GetExtent();
		return (FVector2D((World.X + E) / (2.0 * E), (E - World.Y) / (2.0 * E)) - Center) * Size * Zoom + Size * 0.5;
	}

	FVector2D Unproject(FVector2D Local, FVector2D Size) const
	{
		const double E = GetExtent();
		const FVector2D UV = (Local - Size * 0.5) / (Size * Zoom) + Center;
		return FVector2D((UV.X * 2.0 - 1.0) * E, (1.0 - UV.Y * 2.0) * E);
	}

	void ClampCenter()
	{
		const double Margin = 0.5 / Zoom;
		Center.X = FMath::Clamp(Center.X, Margin, 1.0 - Margin);
		Center.Y = FMath::Clamp(Center.Y, Margin, 1.0 - Margin);
	}

	void Focus(int32 Index)
	{
		if (!Owner.IsValid() || !Owner->Points.IsValidIndex(Index)) { return; }
		const double E = GetExtent();
		const FVector2D P = Owner->Points[Index].Position;
		Owner->SelectedPoint = Index;
		Center = FVector2D((P.X + E) / (2.0 * E), (E - P.Y) / (2.0 * E));
		Zoom = FMath::Max(Zoom, 2.2);
		ClampCenter();
	}

	void ShowPin(int32 Index)
	{
		if (Owner.IsValid() && Owner->Points.IsValidIndex(Index))
		{
			Pin = Owner->Points[Index].Position;
			bHasPin = true;
		}
	}

	void ClearPin()
	{
		bHasPin = false;
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Culling,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
	{
		const FVector2D Size = G.GetLocalSize();
		const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		auto Box = [&](FVector2D Pos, FVector2D Dim, const FSlateBrush* Brush, FLinearColor Color, int32 L)
		{
			FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(FVector2f(Dim), FSlateLayoutTransform(FVector2f(Pos))), Brush, ESlateDrawEffect::None, Color);
		};
		auto Diamond = [&](FVector2D CenterPos, float R, FLinearColor OutlineCol, FLinearColor FillCol, int32 L)
		{
			const FVector2f FirstPt(CenterPos.X, CenterPos.Y - (R + 2.0f));
			TArray<FVector2f> OuterPts;
			OuterPts.Reserve(5);
			OuterPts.Add(FirstPt);
			OuterPts.Add(FVector2f(CenterPos.X + (R + 2.0f), CenterPos.Y));
			OuterPts.Add(FVector2f(CenterPos.X, CenterPos.Y + (R + 2.0f)));
			OuterPts.Add(FVector2f(CenterPos.X - (R + 2.0f), CenterPos.Y));
			OuterPts.Add(FirstPt);
			Box(CenterPos - FVector2D(R, R), FVector2D(2 * R, 2 * R), White, FillCol, L + 1);
			FSlateDrawElement::MakeLines(Out, L + 2, G.ToPaintGeometry(), OuterPts, ESlateDrawEffect::None, OutlineCol, true, 2.0f);
		};

		Out.PushClip(FSlateClippingZone(G));
		Box(FVector2D::ZeroVector, Size, White, FLinearColor(0.045f, 0.038f, 0.032f, 1.0f), Layer);
		// Position the atlas texture strictly by its rebuilt +/-34000 cm valley coverage so landmarks stay pixel-aligned.
		constexpr double AtlasWorldCoverage = 34000.0;
		const FVector2D AtlasMin = Project(FVector2D(-AtlasWorldCoverage, AtlasWorldCoverage), Size);
		const FVector2D AtlasMax = Project(FVector2D(AtlasWorldCoverage, -AtlasWorldCoverage), Size);
		Box(AtlasMin, AtlasMax - AtlasMin, &AtlasBrush, FLinearColor::White, Layer + 1);
		if (bHasVignette)
		{
			Box(FVector2D::ZeroVector, Size, &VignetteBrush, FLinearColor::White, Layer + 1);
		}

		// Subtle aged vignette border frame around atlas canvas
		const float Edge = 2.0f;
		Box(FVector2D(0, 0), FVector2D(Size.X, Edge), White, AshboundMapStyle::DimGold, Layer + 1);
		Box(FVector2D(0, Size.Y - Edge), FVector2D(Size.X, Edge), White, AshboundMapStyle::DimGold, Layer + 1);
		Box(FVector2D(0, 0), FVector2D(Edge, Size.Y), White, AshboundMapStyle::DimGold, Layer + 1);
		Box(FVector2D(Size.X - Edge, 0), FVector2D(Edge, Size.Y), White, AshboundMapStyle::DimGold, Layer + 1);

		if (UAshboundWorldMapWidget* W = Owner.Get())
		{
			const FSlateFontInfo Font = AshboundMapStyle::Font(11, true);
			struct FPlacedLabelRect { FVector2D Pos; FVector2D Size; };
			TArray<FPlacedLabelRect> PlacedLabels;
			auto OverlapsLabel = [](const FVector2D& A, const FVector2D& ASize, const FVector2D& B, const FVector2D& BSize)
			{
				return A.X < B.X + BSize.X + 4.0 && A.X + ASize.X + 4.0 > B.X
					&& A.Y < B.Y + BSize.Y + 4.0 && A.Y + ASize.Y + 4.0 > B.Y;
			};
			for (int32 Index = 0; Index < W->Points.Num(); ++Index)
			{
				const FAshboundMapPoint& Point = W->Points[Index];
				const FVector2D P = Project(Point.Position, Size);
				if (P.X < -20 || P.Y < -20 || P.X > Size.X + 20 || P.Y > Size.Y + 20) { continue; }
				const bool bBoss = Point.Type == TEXT("boss");
				const bool bGrace = AshboundMapStyle::IsGraceType(Point.Type);
				const bool bHub = AshboundMapStyle::IsHubFastTravelType(Point.Type);
				const bool bSelected = W->SelectedPoint == Index;
				const FLinearColor Col = AshboundMapStyle::ColorForPoint(Point);
				const FLinearColor DarkOutline(0.05f, 0.04f, 0.03f, 0.96f);

				if (bSelected)
				{
					Box(P - FVector2D(11, 11), FVector2D(22, 22), White, AshboundMapStyle::Gold, Layer + 2);
					Box(P - FVector2D(9, 9), FVector2D(18, 18), White, DarkOutline, Layer + 2);
				}

				if (bBoss)
				{
					const float R = 7.0f;
					Box(P - FVector2D(R + 2, R + 2), FVector2D(2 * R + 4, 2 * R + 4), White, DarkOutline, Layer + 2);
					Box(P - FVector2D(R, R), FVector2D(2 * R, 2 * R), White, Col, Layer + 3);
					if (Point.bDefeated)
					{
						// Clean X cross across defeated guardian icon
						TArray<FVector2f> Slash1 = { FVector2f(P.X - 5, P.Y - 5), FVector2f(P.X + 5, P.Y + 5) };
						TArray<FVector2f> Slash2 = { FVector2f(P.X + 5, P.Y - 5), FVector2f(P.X - 5, P.Y + 5) };
						FSlateDrawElement::MakeLines(Out, Layer + 4, G.ToPaintGeometry(), Slash1, ESlateDrawEffect::None, DarkOutline, true, 2.0f);
						FSlateDrawElement::MakeLines(Out, Layer + 4, G.ToPaintGeometry(), Slash2, ESlateDrawEffect::None, DarkOutline, true, 2.0f);
					}
					else
					{
						Box(P - FVector2D(2.5f, 2.5f), FVector2D(5, 5), White, AshboundMapStyle::Gold, Layer + 4);
					}
				}
				else if (bGrace || bHub)
				{
					const FLinearColor FillCol = Point.bDiscovered ? Col : FLinearColor(0.14f, 0.14f, 0.16f, 0.90f);
					const FLinearColor OutlineCol = Point.bDiscovered ? DarkOutline : AshboundMapStyle::UndiscoveredGrey;
					Diamond(P, bGrace ? 5.5f : 5.0f, OutlineCol, FillCol, Layer + 2);
				}
				else
				{
					const float R = bSelected ? 4.5f : 3.2f;
					Box(P - FVector2D(R + 1.5f, R + 1.5f), FVector2D(2 * R + 3, 2 * R + 3), White, DarkOutline, Layer + 2);
					Box(P - FVector2D(R, R), FVector2D(2 * R, 2 * R), White, Col, Layer + 3);
				}

				const bool bHover = FVector2D::Distance(P, MouseLocal) < 16.0;
				if (bBoss || bGrace || bHub || bSelected || bHover)
				{
					FString LabelStr = Point.Name.ToString();
					if (bBoss && Point.bDefeated) { LabelStr += TEXT(" (Defeated)"); }
					if (bGrace || bHub)
					{
						// Shorten Grace/Shrine labels on the map canvas (grey hollow diamond already indicates locked!)
						LabelStr.ReplaceInline(TEXT(" Sanctuary"), TEXT(""));
						LabelStr.ReplaceInline(TEXT(" Steps"), TEXT(""));
					}
					const FSlateFontInfo SmallFont = AshboundMapStyle::Font(9, true);
					float MeasuredWidth = LabelStr.Len() * 6.2f;
					if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
					{
						const TSharedRef<FSlateFontMeasure> MeasureSvc = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
						MeasuredWidth = static_cast<float>(MeasureSvc->Measure(LabelStr, SmallFont).X);
					}
					const float BoxW = FMath::Clamp(FMath::CeilToFloat(MeasuredWidth) + 18.0f, 68.0f, 248.0f);
					const FVector2D LabelSize(BoxW, 18.0f);
					const double RightX = FMath::Clamp(P.X + 10.0, 4.0, FMath::Max(4.0, Size.X - BoxW - 4.0));
					const double LeftX = FMath::Clamp(P.X - BoxW - 10.0, 4.0, FMath::Max(4.0, Size.X - BoxW - 4.0));
					const double PrefX = (P.X + BoxW + 10.0 < Size.X) ? RightX : LeftX;
					const double AltX = (PrefX == RightX) ? LeftX : RightX;
					const double YBias = bBoss ? -24.0 : ((bGrace || bHub) ? 6.0 : -9.0);
					const double PrefY = FMath::Clamp(P.Y + YBias, 4.0, Size.Y - 22.0);
					const FVector2D Candidates[] = {
						FVector2D(PrefX, PrefY),
						FVector2D(PrefX, FMath::Clamp(P.Y + (bBoss ? -42.0 : 26.0), 4.0, Size.Y - 22.0)),
						FVector2D(AltX, PrefY),
						FVector2D(AltX, FMath::Clamp(P.Y + (bBoss ? -42.0 : 26.0), 4.0, Size.Y - 22.0)),
						FVector2D(PrefX, FMath::Clamp(P.Y + (bBoss ? 22.0 : -24.0), 4.0, Size.Y - 22.0)),
						FVector2D(AltX, FMath::Clamp(P.Y + (bBoss ? 22.0 : -24.0), 4.0, Size.Y - 22.0)),
						FVector2D(PrefX, FMath::Clamp(P.Y + 46.0, 4.0, Size.Y - 22.0)),
						FVector2D(AltX, FMath::Clamp(P.Y + 46.0, 4.0, Size.Y - 22.0)),
						FVector2D(PrefX, FMath::Clamp(P.Y - 58.0, 4.0, Size.Y - 22.0)),
						FVector2D(AltX, FMath::Clamp(P.Y - 58.0, 4.0, Size.Y - 22.0)),
					};
					FVector2D LabelPos = Candidates[0];
					int32 BestOverlapCount = MAX_int32;
					for (const FVector2D& Cand : Candidates)
					{
						int32 OverlapCount = 0;
						for (const FPlacedLabelRect& Existing : PlacedLabels)
						{
							if (OverlapsLabel(Cand, LabelSize, Existing.Pos, Existing.Size))
							{
								++OverlapCount;
							}
						}
						if (OverlapCount == 0)
						{
							LabelPos = Cand;
							break;
						}
						if (OverlapCount < BestOverlapCount)
						{
							BestOverlapCount = OverlapCount;
							LabelPos = Cand;
						}
					}
					PlacedLabels.Add({ LabelPos, LabelSize });
					Box(LabelPos - FVector2D(1, 1), FVector2D(BoxW + 2, 18), White, AshboundMapStyle::DimGold, Layer + 4);
					Box(LabelPos, FVector2D(BoxW, 16), White, FLinearColor(0.032f, 0.029f, 0.024f, 0.88f), Layer + 4);
					FSlateDrawElement::MakeText(
						Out, Layer + 5,
						G.ToPaintGeometry(FVector2f(BoxW - 4.0f, 16.0f), FSlateLayoutTransform(FVector2f(LabelPos + FVector2D(4, 2)))),
						FText::FromString(LabelStr), SmallFont, ESlateDrawEffect::None,
						bBoss ? Col : ((bGrace || bHub) ? (Point.bDiscovered ? AshboundMapStyle::GraceEmerald : AshboundMapStyle::UndiscoveredGrey) : AshboundMapStyle::Ivory));
				}
			}

			// Waypoint beacon marker
			if (bHasPin)
			{
				const FVector2D P = Project(Pin, Size);
				Diamond(P, 6.0f, FLinearColor(0.06f, 0.02f, 0.08f, 0.96f), AshboundMapStyle::WaypointViolet, Layer + 5);
				TArray<FVector2f> CrossH = { FVector2f(P.X - 11, P.Y), FVector2f(P.X + 11, P.Y) };
				TArray<FVector2f> CrossV = { FVector2f(P.X, P.Y - 11), FVector2f(P.X, P.Y + 11) };
				FSlateDrawElement::MakeLines(Out, Layer + 6, G.ToPaintGeometry(), CrossH, ESlateDrawEffect::None, AshboundMapStyle::WaypointViolet, true, 1.5f);
				FSlateDrawElement::MakeLines(Out, Layer + 6, G.ToPaintGeometry(), CrossV, ESlateDrawEffect::None, AshboundMapStyle::WaypointViolet, true, 1.5f);
			}

			// Player directional facing arrow (cyan chevron rotated to controller/pawn yaw)
			if (APlayerController* PC = W->GetOwningPlayer())
			{
				if (APawn* Pawn = PC->GetPawn())
				{
					const FVector V = Pawn->GetActorLocation();
					const FVector2D P = Project(FVector2D(V.X, V.Y), Size);
					const float YawRad = FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
					// Map space: +X world -> +X screen, +Y world -> -Y screen.
					const FVector2f Fwd(FMath::Cos(YawRad), -FMath::Sin(YawRad));
					const FVector2f Right(-Fwd.Y, Fwd.X);
					const FVector2f Tip = FVector2f(P) + Fwd * 13.0f;
					const FVector2f WingL = FVector2f(P) - Fwd * 8.0f - Right * 8.0f;
					const FVector2f WingR = FVector2f(P) - Fwd * 8.0f + Right * 8.0f;
					const FVector2f Notch = FVector2f(P) - Fwd * 3.5f;

					TArray<FVector2f> Outline = { Tip, WingR, Notch, WingL, Tip };
					FSlateDrawElement::MakeLines(Out, Layer + 7, G.ToPaintGeometry(), Outline, ESlateDrawEffect::None, FLinearColor(0.02f, 0.06f, 0.08f, 0.98f), true, 4.5f);
					FSlateDrawElement::MakeLines(Out, Layer + 8, G.ToPaintGeometry(), Outline, ESlateDrawEffect::None, AshboundMapStyle::PlayerCyan, true, 2.5f);
					TArray<FVector2f> Spine = { Tip - Fwd * 2.0f, Notch };
					FSlateDrawElement::MakeLines(Out, Layer + 9, G.ToPaintGeometry(), Spine, ESlateDrawEffect::None, FLinearColor::White, true, 2.0f);
				}
			}
		}
		Out.PopClip();
		return Layer + 9;
	}

	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override
	{
		const FVector2D Size = G.GetLocalSize();
		MouseLocal = G.AbsoluteToLocal(E.GetScreenSpacePosition());
		if (MouseLocal.X < 0.0 || MouseLocal.Y < 0.0 || MouseLocal.X >= Size.X || MouseLocal.Y >= Size.Y)
		{
			return FReply::Unhandled();
		}
		if (E.GetEffectingButton() == EKeys::RightMouseButton)
		{
			return FReply::Handled().CaptureMouse(SharedThis(this));
		}
		if (E.GetEffectingButton() == EKeys::LeftMouseButton && Owner.IsValid())
		{
			FVector2D ClickWorld = Unproject(MouseLocal, Size);
			FText Name = FText::FromString(TEXT("Custom waypoint"));
			Owner->SelectedPoint = INDEX_NONE;
			bool bClickedExistingLandmark = false;
			for (int32 Index = 0; Index < Owner->Points.Num(); ++Index)
			{
				const FAshboundMapPoint& P = Owner->Points[Index];
				if (FVector2D::Distance(Project(P.Position, Size), MouseLocal) < 16.0)
				{
					ClickWorld = P.Position;
					Name = P.Name;
					Focus(Index);
					bClickedExistingLandmark = true;
					break;
				}
			}
			// Selecting any landmark/Grace/boss focuses it in the sidebar without dropping a stray waypoint on top of it.
			if (bClickedExistingLandmark)
			{
				return FReply::Handled();
			}
			Owner->SetWaypoint(ClickWorld, Name);
			if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(Owner->GetOwningPlayer()))
			{
				if (AAshboundMapPin* ActivePin = PC->GetWorldMapPin())
				{
					Pin = FVector2D(ActivePin->GetActorLocation());
					bHasPin = true;
				}
				else
				{
					bHasPin = false;
				}
			}
			else
			{
				bHasPin = false;
			}
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

	virtual FReply OnMouseButtonDoubleClick(const FGeometry& G, const FPointerEvent& E) override
	{
		if (E.GetEffectingButton() == EKeys::LeftMouseButton && Owner.IsValid())
		{
			MouseLocal = G.AbsoluteToLocal(E.GetScreenSpacePosition());
			for (int32 Index = 0; Index < Owner->Points.Num(); ++Index)
			{
				const FAshboundMapPoint& P = Owner->Points[Index];
				if (P.bFastTravelAllowed && FVector2D::Distance(Project(P.Position, G.GetLocalSize()), MouseLocal) < 18.0)
				{
					Owner->SelectedPoint = Index;
					Owner->TryFastTravelSelected();
					return FReply::Handled();
				}
			}
		}
		return FReply::Unhandled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent& E) override
	{
		return E.GetEffectingButton() == EKeys::RightMouseButton ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
	}

	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override
	{
		MouseLocal = G.AbsoluteToLocal(E.GetScreenSpacePosition());
		if (HasMouseCapture())
		{
			Center -= E.GetCursorDelta() / (G.GetLocalSize() * Zoom);
			ClampCenter();
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseWheel(const FGeometry& G, const FPointerEvent& E) override
	{
		const double Ext = GetExtent();
		const FVector2D Local = G.AbsoluteToLocal(E.GetScreenSpacePosition());
		const FVector2D Before = Unproject(Local, G.GetLocalSize());
		Zoom = FMath::Clamp(Zoom * FMath::Pow(1.25, E.GetWheelDelta()), 1.0, 4.0);
		const FVector2D After = Unproject(Local, G.GetLocalSize());
		Center += FVector2D((Before.X - After.X) / (2.0 * Ext), -(Before.Y - After.Y) / (2.0 * Ext));
		ClampCenter();
		return FReply::Handled();
	}

private:
	TWeakObjectPtr<UAshboundWorldMapWidget> Owner;
	FSlateBrush AtlasBrush;
	FVector2D Center = FVector2D(0.5, 0.5);
	FVector2D MouseLocal = FVector2D(-100, -100);
	FVector2D Pin = FVector2D::ZeroVector;
	double Zoom = 1.0;
	bool bHasPin = false;
};
}

TSharedRef<SWidget> UAshboundWorldMapWidget::RebuildWidget()
{
	Atlas = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Exploration/T_ExplorationAtlas"));
	Points.Reset();
	SelectedPoint = INDEX_NONE;
	WorldMapExtent = FMath::Max(WorldMapExtent, 34000.0);

	AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(GetOwningPlayer());
	double MaxObservedCoord = 0.0;

	if (GetWorld())
	{
		TArray<ASculptorsIdol*> AllIdols;
		for (TActorIterator<ASculptorsIdol> It(GetWorld()); It; ++It)
		{
			AllIdols.Add(*It);
		}

		auto FindMatchingIdol = [&AllIdols](FName InGraceId, FVector2D Pos) -> ASculptorsIdol*
		{
			if (!InGraceId.IsNone())
			{
				for (ASculptorsIdol* Idol : AllIdols)
				{
					if (Idol && Idol->GraceId == InGraceId)
					{
						return Idol;
					}
				}
				return nullptr;
			}
			ASculptorsIdol* Nearest = nullptr;
			double BestDist = 2500.0;
			for (ASculptorsIdol* Idol : AllIdols)
			{
				if (!Idol) { continue; }
				const double D = FVector2D::Distance(FVector2D(Idol->GetActorLocation()), Pos);
				if (D < BestDist)
				{
					BestDist = D;
					Nearest = Idol;
				}
			}
			return Nearest;
		};

		for (TActorIterator<AAshboundMapLandmark> It(GetWorld()); It; ++It)
		{
			FAshboundMapPoint P;
			P.Name = It->DisplayName;
			P.Type = It->SiteType;
			P.GuardianId = It->GuardianId;
			P.GraceId = It->GraceId;
			P.Position = FVector2D(It->GetActorLocation());
			if (P.Type == TEXT("boss"))
			{
				if (AshPC && !P.GuardianId.IsNone())
				{
					P.bDefeated = AshPC->HasDefeatedWorldGuardian(P.GuardianId);
				}
				P.bDiscovered = P.bDefeated;
				P.bFastTravelAllowed = P.bDefeated;
			}
			else if (AshboundMapStyle::IsGraceType(P.Type) || AshboundMapStyle::IsHubFastTravelType(P.Type))
			{
				ASculptorsIdol* MatchedIdol = FindMatchingIdol(P.GraceId, P.Position);
				if (MatchedIdol && P.GraceId.IsNone())
				{
					P.GraceId = MatchedIdol->GraceId;
				}
				const bool bSavedDiscovered = AshPC && !P.GraceId.IsNone() && AshPC->HasDiscoveredGrace(P.GraceId);
				const bool bIdolDiscovered = MatchedIdol && MatchedIdol->IsDiscovered();
				P.bDiscovered = bIdolDiscovered || bSavedDiscovered;
				P.bFastTravelAllowed = P.bDiscovered;
			}
			MaxObservedCoord = FMath::Max3(MaxObservedCoord, FMath::Abs(P.Position.X), FMath::Abs(P.Position.Y));
			Points.Add(P);
		}

		// Also include any Sculptor's Idols not already covered by a nearby Grace/Hub landmark.
		int32 IdolCounter = 1;
		for (ASculptorsIdol* Idol : AllIdols)
		{
			if (!Idol) { continue; }
			const FVector2D Pos(Idol->GetActorLocation());
			bool bNearExisting = false;
			for (const FAshboundMapPoint& Existing : Points)
			{
				const bool bGraceOrHub = AshboundMapStyle::IsGraceType(Existing.Type) || AshboundMapStyle::IsHubFastTravelType(Existing.Type);
				const bool bSameGrace = bGraceOrHub && !Idol->GraceId.IsNone() && Existing.GraceId == Idol->GraceId;
				const bool bNearbyFallback = bGraceOrHub && (Idol->GraceId.IsNone() || Existing.GraceId.IsNone()) && FVector2D::Distance(Existing.Position, Pos) < 2500.0;
				if (bSameGrace || bNearbyFallback)
				{
					bNearExisting = true;
					break;
				}
			}
			if (!bNearExisting)
			{
				FAshboundMapPoint Grace;
				FString GraceLabel = Idol->GraceDisplayName.ToString();
				if (GraceLabel.IsEmpty())
				{
					double BestDist = 6500.0;
					for (const FAshboundMapPoint& Ref : Points)
					{
						const double D = FVector2D::Distance(Ref.Position, Pos);
						if (D < BestDist)
						{
							BestDist = D;
							GraceLabel = Ref.Name.ToString() + TEXT(" Grace");
						}
					}
				}
				Grace.Name = FText::FromString(GraceLabel.IsEmpty() ? FString::Printf(TEXT("Sanctuary Grace %d"), IdolCounter++) : GraceLabel);
				Grace.Type = TEXT("grace");
				Grace.GraceId = Idol->GraceId;
				Grace.Position = Pos;
				const bool bSavedDiscovered = AshPC && !Grace.GraceId.IsNone() && AshPC->HasDiscoveredGrace(Grace.GraceId);
				Grace.bDiscovered = Idol->IsDiscovered() || bSavedDiscovered;
				Grace.bFastTravelAllowed = Grace.bDiscovered;
				MaxObservedCoord = FMath::Max3(MaxObservedCoord, FMath::Abs(Pos.X), FMath::Abs(Pos.Y));
				Points.Add(Grace);
			}
		}
	}

	// Keep exact 34000 cm alignment with T_ExplorationAtlas, expanding smoothly only if landmarks exceed it.
	if (MaxObservedCoord > WorldMapExtent * 0.96)
	{
		WorldMapExtent = MaxObservedCoord * 1.08;
	}

	Points.Sort([](const FAshboundMapPoint& A, const FAshboundMapPoint& B)
	{
		auto Rank = [](const FAshboundMapPoint& P) -> int32
		{
			if (AshboundMapStyle::IsGraceType(P.Type) || AshboundMapStyle::IsHubFastTravelType(P.Type)) { return 0; }
			if (P.Type == TEXT("boss")) { return 1; }
			return 2;
		};
		const int32 RA = Rank(A);
		const int32 RB = Rank(B);
		if (RA != RB) { return RA < RB; }
		return A.Name.ToString() < B.Name.ToString();
	});

	TSharedPtr<SAshboundAtlas> AtlasView;
	SAssignNew(AtlasView, SAshboundAtlas).Owner(TWeakObjectPtr<UAshboundWorldMapWidget>(this));
	TSharedRef<SScrollBox> Locations = SNew(SScrollBox);
	const TWeakObjectPtr<UAshboundWorldMapWidget> WeakThis(this);
	const TWeakPtr<SAshboundAtlas> WeakAtlas(AtlasView);
	const TWeakObjectPtr<AAshboundPlayerController> WeakPC(AshPC);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const FAshboundMapPoint& P = Points[Index];
		const bool bBoss = P.Type == TEXT("boss");
		const bool bGrace = AshboundMapStyle::IsGraceType(P.Type);
		const bool bHub = AshboundMapStyle::IsHubFastTravelType(P.Type);
		const bool bDiscovered = P.bDiscovered;
		const FLinearColor AccentCol = AshboundMapStyle::ColorForPoint(P);
		FString RowLabel = P.Name.ToString();
		if (bBoss && P.bDefeated) { RowLabel += TEXT("  (Defeated)"); }
		else if (bGrace || bHub)
		{
			RowLabel = bDiscovered
				? (TEXT("\u2022 ") + RowLabel)
				: (TEXT("\u00B7 ") + RowLabel + TEXT("  (Locked)"));
		}
		else if (bBoss) { RowLabel = TEXT("\u2020 ") + RowLabel; }

		Locations->AddSlot().Padding(0, 2)
		[
			SNew(SBorder)
			.BorderImage(White)
			.Padding(FMargin(1.0f))
			.BorderBackgroundColor_Lambda([WeakThis, Index, AccentCol]()
			{
				const bool bSel = WeakThis.IsValid() && WeakThis->SelectedPoint == Index;
				return FSlateColor(bSel ? AshboundMapStyle::Gold : AshboundMapStyle::Bronze);
			})
			[
				SNew(SButton)
				.ButtonColorAndOpacity_Lambda([WeakThis, Index, bBoss, bGrace, bHub, bDiscovered]()
				{
					const bool bSel = WeakThis.IsValid() && WeakThis->SelectedPoint == Index;
					if (bSel) { return FSlateColor(FLinearColor(0.24f, 0.20f, 0.12f, 1.0f)); }
					if (bBoss) { return FSlateColor(FLinearColor(0.20f, 0.11f, 0.09f, 1.0f)); }
					if (bGrace || bHub)
					{
						return FSlateColor(bDiscovered
							? FLinearColor(0.09f, 0.14f, 0.11f, 1.0f)
							: FLinearColor(0.08f, 0.08f, 0.09f, 1.0f));
					}
					return FSlateColor(FLinearColor(0.08f, 0.08f, 0.07f, 1.0f));
				})
				.ContentPadding(FMargin(10, 6))
				.OnClicked_Lambda([WeakThis, WeakAtlas, Index]()
				{
					if (WeakThis.IsValid())
					{
						if (TSharedPtr<SAshboundAtlas> View = WeakAtlas.Pin()) { View->Focus(Index); }
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Text(FText::FromString(RowLabel))
					.Font(AshboundMapStyle::Font(10, bBoss || bGrace || bHub))
					.ColorAndOpacity(FSlateColor(AccentCol))
				]
			]
		];
	}

	return SNew(SOverlay)
	+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
	[
		SNew(SBackgroundBlur)
		.BlurStrength(14.0f)
		[
			SNew(SBorder)
			.BorderImage(White)
			.BorderBackgroundColor(AshboundMapStyle::DimOverlay)
		]
	]
	+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
		[
			SNew(SBox).WidthOverride(1080.0f).HeightOverride(780.0f)
			[
				SNew(SBorder)
				.BorderImage(White)
				.Padding(FMargin(2.0f))
				.BorderBackgroundColor(AshboundMapStyle::Gold)
				[
					SNew(SBorder)
					.BorderImage(White)
					.Padding(FMargin(22.0f, 16.0f))
					.BorderBackgroundColor(AshboundMapStyle::PanelBg)
					[
						SNew(SVerticalBox)
						// Header
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("ASHBOUND   /   FIELD ATLAS")))
								.Font(AshboundMapStyle::Font(20, true))
								.ColorAndOpacity(FSlateColor(AshboundMapStyle::Gold))
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(SBox).MinDesiredWidth(92.0f).HeightOverride(30.0f)
								[
									SNew(SButton)
									.HAlign(HAlign_Center).VAlign(VAlign_Center)
									.ButtonColorAndOpacity(AshboundMapStyle::BtnSecondary)
									.OnClicked_Lambda([WeakPC]()
									{
										if (WeakPC.IsValid()) { WeakPC->CloseWorldMap(); }
										return FReply::Handled();
									})
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("CLOSE")))
										.Font(AshboundMapStyle::Font(9, true))
										.ColorAndOpacity(AshboundMapStyle::Ivory)
									]
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
						[
							SNew(SSeparator).ColorAndOpacity(AshboundMapStyle::DimGold)
						]
						// Main Atlas + Sidebar
						+ SVerticalBox::Slot().FillHeight(1.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(SBorder)
								.BorderImage(White)
								.Padding(FMargin(2.0f))
								.BorderBackgroundColor(AshboundMapStyle::Bronze)
								[
									SNew(SBox).WidthOverride(640.0f).HeightOverride(640.0f)
									[
										AtlasView.ToSharedRef()
									]
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(18, 0, 0, 0)
							[
								SNew(SBorder)
								.BorderImage(White)
								.Padding(FMargin(1.5f))
								.BorderBackgroundColor(AshboundMapStyle::DimGold)
								[
									SNew(SBorder)
									.BorderImage(White)
									.BorderBackgroundColor(AshboundMapStyle::CardBg)
									.Padding(12)
									[
										SNew(SVerticalBox)
										+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
										[
											SNew(STextBlock)
											.Text(FText::FromString(TEXT("GRACES & LANDMARKS")))
											.Font(AshboundMapStyle::Font(13, true))
											.ColorAndOpacity(FSlateColor(AshboundMapStyle::Gold))
										]
										+ SVerticalBox::Slot().FillHeight(1.0f)
										[
											Locations
										]
										+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 8)
										[
											SNew(SSeparator).ColorAndOpacity(AshboundMapStyle::DimGold)
										]
										// Selected landmark detail card
										+ SVerticalBox::Slot().AutoHeight()
										[
											SNew(STextBlock)
											.Text_Lambda([WeakThis]()
											{
												if (WeakThis.IsValid() && WeakThis->Points.IsValidIndex(WeakThis->SelectedPoint))
												{
													return WeakThis->Points[WeakThis->SelectedPoint].Name;
												}
												return FText::FromString(TEXT("Select a landmark"));
											})
											.Font(AshboundMapStyle::Font(13, true))
											.ColorAndOpacity(FSlateColor(AshboundMapStyle::Ivory))
										]
										+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 8)
										[
											SNew(STextBlock)
											.Text_Lambda([WeakThis, WeakPC]()
											{
												if (!WeakThis.IsValid() || !WeakThis->Points.IsValidIndex(WeakThis->SelectedPoint))
												{
													return FText::FromString(TEXT("Click any landmark or Grace to inspect."));
												}
												const FAshboundMapPoint& P = WeakThis->Points[WeakThis->SelectedPoint];
												FString Status = AshboundMapStyle::TypeLabel(P);
												if (WeakPC.IsValid() && WeakPC->GetPawn())
												{
													const int32 DistM = FMath::RoundToInt(FVector2D::Distance(FVector2D(WeakPC->GetPawn()->GetActorLocation()), P.Position) / 100.0);
													Status += FString::Printf(TEXT("\nDistance: %d m"), DistM);
												}
												return FText::FromString(Status);
											})
											.Font(AshboundMapStyle::Font(9, false))
											.ColorAndOpacity(FSlateColor(AshboundMapStyle::Muted))
											.AutoWrapText(true)
										]
										// Fast Travel Button
										+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
										[
											SNew(SBox).HeightOverride(34.0f)
											[
												SNew(SButton)
												.HAlign(HAlign_Center).VAlign(VAlign_Center)
												.ButtonColorAndOpacity(AshboundMapStyle::BtnPrimary)
												.IsEnabled_Lambda([WeakThis]()
												{
													return WeakThis.IsValid()
														&& WeakThis->Points.IsValidIndex(WeakThis->SelectedPoint)
														&& WeakThis->Points[WeakThis->SelectedPoint].bFastTravelAllowed;
												})
												.OnClicked_Lambda([WeakThis]()
												{
													if (WeakThis.IsValid()) { WeakThis->TryFastTravelSelected(); }
													return FReply::Handled();
												})
												[
													SNew(STextBlock)
													.Text(FText::FromString(TEXT("FAST TRAVEL")))
													.Font(AshboundMapStyle::Font(10, true))
													.ColorAndOpacity(FSlateColor(AshboundMapStyle::Ivory))
												]
											]
										]
										// Set & Clear Waypoint Row
										+ SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 0)
										[
											SNew(SHorizontalBox)
											+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
											[
												SNew(SBox).HeightOverride(30.0f)
												[
													SNew(SButton)
													.HAlign(HAlign_Center).VAlign(VAlign_Center)
													.ButtonColorAndOpacity(AshboundMapStyle::BtnSecondary)
													.IsEnabled_Lambda([WeakThis]() { return WeakThis.IsValid() && WeakThis->Points.IsValidIndex(WeakThis->SelectedPoint); })
													.OnClicked_Lambda([WeakThis, WeakAtlas, WeakPC]()
													{
														if (WeakThis.IsValid() && WeakThis->Points.IsValidIndex(WeakThis->SelectedPoint))
														{
															const FAshboundMapPoint& P = WeakThis->Points[WeakThis->SelectedPoint];
															WeakThis->SetWaypoint(P.Position, P.Name);
															if (TSharedPtr<SAshboundAtlas> View = WeakAtlas.Pin())
															{
																if (WeakPC.IsValid() && WeakPC->GetWorldMapPin())
																{
																	View->ShowPin(WeakThis->SelectedPoint);
																}
																else
																{
																	View->ClearPin();
																}
															}
														}
														return FReply::Handled();
													})
													[
														SNew(STextBlock)
														.Text(FText::FromString(TEXT("SET WAYPOINT")))
														.Font(AshboundMapStyle::Font(9, true))
														.ColorAndOpacity(FSlateColor(AshboundMapStyle::Ivory))
													]
												]
											]
											+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(4, 0, 0, 0)
											[
												SNew(SBox).HeightOverride(30.0f)
												[
													SNew(SButton)
													.HAlign(HAlign_Center).VAlign(VAlign_Center)
													.ButtonColorAndOpacity(AshboundMapStyle::BtnDanger)
													.IsEnabled_Lambda([WeakPC]() { return WeakPC.IsValid() && WeakPC->GetWorldMapPin() != nullptr; })
													.OnClicked_Lambda([WeakThis, WeakAtlas]()
													{
														if (WeakThis.IsValid()) { WeakThis->ClearWaypoint(); }
														if (TSharedPtr<SAshboundAtlas> View = WeakAtlas.Pin()) { View->ClearPin(); }
														return FReply::Handled();
													})
													[
														SNew(STextBlock)
														.Text(FText::FromString(TEXT("CLEAR WAYPOINT")))
														.Font(AshboundMapStyle::Font(9, true))
														.ColorAndOpacity(FSlateColor(AshboundMapStyle::Ivory))
													]
												]
											]
										]
									]
								]
							]
						]
						// Legend footer
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Cyan Arrow: You   •   Emerald Diamond: Discovered Grace (Fast Travel)   •   Grey Diamond: Undiscovered (Locked)   •   Crimson: Active Guardian   •   Grey X: Defeated   •   Violet: Waypoint\nClick a landmark to focus  •  Double-click a discovered Grace to fast travel  •  Click map to pin  •  Right-drag to pan  •  Wheel to zoom  •  M / Esc to close")))
							.Font(AshboundMapStyle::Font(9, false))
							.ColorAndOpacity(FSlateColor(AshboundMapStyle::Muted))
						]
					]
				]
			]
		]
	];
}

void UAshboundWorldMapWidget::SetWaypoint(FVector2D Position, const FText& Name)
{
	if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetOwningPlayer()))
	{
		PC->SetWorldMapWaypoint(Position, Name);
	}
}

void UAshboundWorldMapWidget::ClearWaypoint()
{
	if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetOwningPlayer()))
	{
		PC->ClearWorldMapWaypoint();
	}
}

bool UAshboundWorldMapWidget::TryFastTravelSelected()
{
	if (!Points.IsValidIndex(SelectedPoint))
	{
		return false;
	}
	const FAshboundMapPoint& P = Points[SelectedPoint];
	if (!P.bFastTravelAllowed)
	{
		return false;
	}
	if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetOwningPlayer()))
	{
		return PC->FastTravelToWorldLocation(P.Position, P.Name);
	}
	return false;
}
