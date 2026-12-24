#include "AshboundMegascansWorldCommandlet.h"
#include "AshboundMapFloorHelpers.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/AshboundEnemy.h"
#include "AI/CombatAIComponent.h"
#include "Combat/PostureComponent.h"
#include "World/AshboundExploration.h"
#include "World/AshboundExplorationReward.h"
#include "World/AshboundInteractables.h"
#include "World/AshboundWorldEncounter.h"
#include "World/AshboundWorldScenery.h"
#include "World/SculptorsIdol.h"
#include "AI/AshboundCreatureBoss.h"
#include "Animation/AnimBlueprint.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Builders/CubeBuilder.h"
#include "Components/BrushComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/Polys.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/VolumetricCloudComponent.h"
#include "Factories/TextureFactory.h"
#include "Factories/WorldFactory.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionDivide.h"
#include "Materials/MaterialExpressionNormalize.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Model.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "NiagaraActor.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

namespace AshboundMSWorld
{
	static constexpr double HalfSize = 44000.0;
	static constexpr int32 GridRes = 230; // ~3.8 m vertex spacing across 880 m x 880 m valley!
	static const FString MapPackage = TEXT("/Game/Ashbound/Maps/L_AshboundWorld");
	static const FString TerrainPackage = TEXT("/Game/Ashbound/World/SM_AshboundTerrain");
	static const FString GroundMatPackage = TEXT("/Game/Ashbound/World/M_AshboundWorldPBR");
	static const FString AtlasPackage = TEXT("/Game/Ashbound/Exploration/T_ExplorationAtlas");

	struct FSiteDef
	{
		const TCHAR* Key;
		const TCHAR* DisplayName;
		FVector2D Pos;
		float Z;
		float FlatRadius;
		FName SiteType;
		FName GuardianId;
	};

	static const FSiteDef Sites[] = {
		{ TEXT("Refuge"),     TEXT("Ash Refuge"),         FVector2D(-12000.0, -11000.0),   0.0f, 2600.0f, TEXT("refuge"),     NAME_None },
		{ TEXT("Crossroads"), TEXT("Ruined Gate"),        FVector2D(     0.0,      0.0), 240.0f, 2400.0f, TEXT("crossroads"), NAME_None },
		{ TEXT("Grove"),      TEXT("Hollow Grove"),       FVector2D(-13500.0,  12500.0), 520.0f, 2700.0f, TEXT("boss"),       TEXT("GroveGuardian") },
		{ TEXT("Foundry"),    TEXT("Cinder Foundry"),     FVector2D( 13500.0, -11500.0), -80.0f, 2800.0f, TEXT("boss"),       TEXT("FoundryGuardian") },
		{ TEXT("Citadel"),    TEXT("Hollow Citadel"),     FVector2D( 12500.0,  13500.0), 980.0f, 2900.0f, TEXT("boss"),       TEXT("CitadelGuardian") },
		{ TEXT("AshenRidge"), TEXT("Ashen Ridge"),        FVector2D(-27500.0,  -1500.0), 680.0f, 3300.0f, TEXT("boss"),       TEXT("AshwingDrake") },
		{ TEXT("Silkwood"),   TEXT("Silkwood Hollow"),    FVector2D(-19500.0,  23500.0), 420.0f, 2900.0f, TEXT("boss"),       TEXT("VexisBroodweaver") },
		{ TEXT("Ironhold"),   TEXT("Ironhold Watch"),     FVector2D( 24000.0, -22000.0), 440.0f, 2800.0f, TEXT("shrine"),     NAME_None },
		{ TEXT("Wolfhold"),   TEXT("Wolfhold Outpost"),   FVector2D( 23500.0,  12500.0), 540.0f, 3100.0f, TEXT("boss"),       TEXT("FenrirAlpha") },
		{ TEXT("Causeway"),   TEXT("Shattered Causeway"), FVector2D(  1000.0,  25500.0), 610.0f, 2500.0f, TEXT("shrine"),     NAME_None },
	};

	static const TArray<TArray<FVector2D>>& GetRoads()
	{
		static const TArray<TArray<FVector2D>> Roads = {
			{ FVector2D(-12000, -11000), FVector2D(-9200, -7800), FVector2D(-6400, -5600), FVector2D(-3600, -2400), FVector2D(0, 0) },
			{ FVector2D(0, 0), FVector2D(-3400, 3200), FVector2D(-6800, 5200), FVector2D(-9600, 8800), FVector2D(-13500, 12500) },
			{ FVector2D(0, 0), FVector2D(3500, -2600), FVector2D(6200, -6400), FVector2D(9800, -8800), FVector2D(13500, -11500) },
			{ FVector2D(0, 0), FVector2D(2600, 3800), FVector2D(6200, 6200), FVector2D(8800, 9800), FVector2D(12500, 13500) },
			{ FVector2D(-12000, -11000), FVector2D(-16500, -4500), FVector2D(-17800, 2500), FVector2D(-16000, 8000), FVector2D(-13500, 12500) },
			{ FVector2D(-17800, 2500), FVector2D(-22500, 400), FVector2D(-27500, -1500) },
			{ FVector2D(-13500, 12500), FVector2D(-16500, 18000), FVector2D(-19500, 23500) },
			{ FVector2D(13500, -11500), FVector2D(18800, -16800), FVector2D(24000, -22000) },
			{ FVector2D(12500, 13500), FVector2D(18000, 13200), FVector2D(23500, 12500) },
			{ FVector2D(0, 0), FVector2D(500, 12500), FVector2D(1000, 25500) },
		};
		return Roads;
	}

	static double SmoothStep(double E0, double E1, double X)
	{
		const double T = FMath::Clamp((X - E0) / (E1 - E0), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	static double Hash2(double IX, double IY)
	{
		const double N = FMath::Sin(IX * 127.1 + IY * 311.7) * 43758.5453123;
		return N - FMath::FloorToDouble(N);
	}

	static double VNoise(double X, double Y)
	{
		const double IX = FMath::FloorToDouble(X);
		const double IY = FMath::FloorToDouble(Y);
		const double FX = X - IX;
		const double FY = Y - IY;
		const double UX = FX * FX * (3.0 - 2.0 * FX);
		const double UY = FY * FY * (3.0 - 2.0 * FY);
		const double A = Hash2(IX, IY);
		const double B = Hash2(IX + 1.0, IY);
		const double C = Hash2(IX, IY + 1.0);
		const double D = Hash2(IX + 1.0, IY + 1.0);
		return (A * (1.0 - UX) + B * UX) * (1.0 - UY) + (C * (1.0 - UX) + D * UX) * UY;
	}

	static double Fbm(double X, double Y)
	{
		double Val = 0.0;
		double Amp = 0.5;
		double Freq = 1.0;
		for (int32 I = 0; I < 4; ++I)
		{
			Val += Amp * (VNoise(X * Freq, Y * Freq) * 2.0 - 1.0);
			Freq *= 2.03;
			Amp *= 0.5;
		}
		return Val;
	}

	static double DistToSegment(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D V = B - A;
		const double LenSq = V.SizeSquared();
		const double T = LenSq > 1e-6 ? FMath::Clamp(FVector2D::DotProduct(P - A, V) / LenSq, 0.0, 1.0) : 0.0;
		return FVector2D::Distance(P, A + V * T);
	}

	static double MinRoadDistance(const FVector2D& P)
	{
		double Best = 1e9;
		for (const TArray<FVector2D>& Poly : GetRoads())
		{
			for (int32 I = 0; I + 1 < Poly.Num(); ++I)
			{
				Best = FMath::Min(Best, DistToSegment(P, Poly[I], Poly[I + 1]));
			}
		}
		return Best;
	}

	static double SampleHeight(double X, double Y)
	{
		double H = 260.0 + 520.0 * Fbm(X / 12000.0, Y / 12000.0) + 180.0 * Fbm(X / 4200.0 + 7.1, Y / 4200.0 - 3.4);
		const double Rad = FMath::Sqrt(X * X + Y * Y) / HalfSize;
		const double RimWarp = 0.08 * Fbm(X / 9000.0 + 3.1, Y / 9000.0 - 2.4);
		const double EdgeSq = FMath::Max(FMath::Abs(X), FMath::Abs(Y)) / HalfSize;
		const double Basin = FMath::Max(Rad * 0.86, EdgeSq * 0.94) + RimWarp;
		const double RimT = SmoothStep(0.66, 0.99, Basin);
		const double RimRidge = 0.70 + 0.42 * FMath::Abs(Fbm(X / 4800.0 + 13.7, Y / 4800.0 + 4.9));
		H += RimT * RimT * 6400.0 * RimRidge;

		const double CitDist = FMath::Sqrt(FMath::Square(X - 12500.0) + FMath::Square(Y - 13500.0));
		H += 620.0 * (1.0 - SmoothStep(2600.0, 11500.0, CitDist));

		const double FndDist = FMath::Sqrt(FMath::Square(X - 13500.0) + FMath::Square(Y + 11500.0));
		H -= 320.0 * (1.0 - SmoothStep(2400.0, 8200.0, FndDist));

		const FVector2D P(X, Y);
		for (const FSiteDef& Site : Sites)
		{
			const double D = FVector2D::Distance(P, Site.Pos);
			const double W = 1.0 - SmoothStep(Site.FlatRadius * 0.78, Site.FlatRadius * 1.95, D);
			H = H * (1.0 - W) + Site.Z * W;
		}
		return H;
	}

	static FVector SampleNormal(double X, double Y)
	{
		constexpr double Eps = 180.0;
		const double HX0 = SampleHeight(X - Eps, Y);
		const double HX1 = SampleHeight(X + Eps, Y);
		const double HY0 = SampleHeight(X, Y - Eps);
		const double HY1 = SampleHeight(X, Y + Eps);
		FVector N(HX0 - HX1, HY0 - HY1, 2.0 * Eps);
		return N.GetSafeNormal();
	}

	static float MinDistToSite(const FVector2D& P)
	{
		double Best = 1e9;
		for (const FSiteDef& S : Sites)
		{
			Best = FMath::Min(Best, FVector2D::Distance(P, S.Pos) - S.FlatRadius);
		}
		return static_cast<float>(Best);
	}

	static bool SaveAssetPackage(UObject* Asset, bool bIsMap = false)
	{
		if (!Asset) { return false; }
		UPackage* Pkg = Asset->GetOutermost();
		Pkg->MarkPackageDirty();
		const FString File = FPackageName::LongPackageNameToFilename(
			Pkg->GetName(), bIsMap ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension());
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Pkg, Asset, *File, Args);
	}

	static UTexture2D* ImportAtlasTexture()
	{
		const FString ProjectAtlasPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/T_ExplorationAtlas_New.png"));
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *ProjectAtlasPath))
		{
			UE_LOG(LogTemp, Warning, TEXT("[MSWorld] Atlas PNG missing at %s"), *ProjectAtlasPath);
			return LoadObject<UTexture2D>(nullptr, *AtlasPackage);
		}
		UE_LOG(LogTemp, Display, TEXT("[MSWorld] Loading atlas PNG from %s"), *ProjectAtlasPath);
		UPackage* Pkg = CreatePackage(*AtlasPackage);
		if (FPackageName::DoesPackageExist(AtlasPackage)) { Pkg->FullyLoad(); }
		UTextureFactory* Factory = NewObject<UTextureFactory>();
		Factory->SuppressImportOverwriteDialog();
		bool bCanceled = false;
		const uint8* Ptr = Bytes.GetData();
		UTexture2D* Tex = Cast<UTexture2D>(Factory->FactoryCreateBinary(
			UTexture2D::StaticClass(), Pkg, TEXT("T_ExplorationAtlas"),
			RF_Public | RF_Standalone, nullptr, TEXT("png"), Ptr, Ptr + Bytes.Num(), GWarn));
		(void)bCanceled;
		if (Tex)
		{
			Tex->SRGB = true;
			Tex->LODGroup = TEXTUREGROUP_UI;
			Tex->CompressionSettings = TC_Default;
			Tex->NeverStream = true;
			Tex->UpdateResource();
			FAssetRegistryModule::AssetCreated(Tex);
			const bool bSaved = SaveAssetPackage(Tex);
			UE_LOG(LogTemp, Display, TEXT("[MSWorld] Imported crisp 1024x1024 T_ExplorationAtlas (saved=%d)"), bSaved ? 1 : 0);
			return bSaved ? Tex : nullptr;
		}
		return Tex;
	}

	static UMaterial* BuildPBRGroundMaterial()
	{
		UPackage* Pkg = CreatePackage(*GroundMatPackage);
		UMaterial* Mat = nullptr;
		if (FPackageName::DoesPackageExist(GroundMatPackage))
		{
			Pkg->FullyLoad();
			Mat = LoadObject<UMaterial>(nullptr, *GroundMatPackage);
		}
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(Pkg, TEXT("M_AshboundWorldPBR"), RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Mat);
		}
		Mat->GetExpressionCollection().Empty();

		auto LoadTex = [](const TCHAR* Path) -> UTexture*
		{
			return LoadObject<UTexture2D>(nullptr, Path);
		};

		UTexture* SoilD = LoadTex(TEXT("/Game/Megascans/Surfaces/ForestGround/T_ForestGround_D"));
		UTexture* SoilN = LoadTex(TEXT("/Game/Megascans/Surfaces/ForestGround/T_ForestGround_N"));
		// Organic worn gravel + damp sandy earth paths (ZERO repeating square cobblestone slabs across hills/arenas!)
		UTexture* RoadD = LoadTex(TEXT("/Game/MS/Surfaces/Gravel_Ground_vi0maebg/T_Gravel_Ground_vi0maebg_D"));
		UTexture* RoadN = LoadTex(TEXT("/Game/MS/Surfaces/Gravel_Ground_vi0maebg/T_Gravel_Ground_vi0maebg_N"));
		UTexture* MudD  = LoadTex(TEXT("/Game/MS/Surfaces/Dry_Sandy_Mud_wdunfjf/T_Dry_Sandy_Mud_wdunfjf_D"));
		UTexture* GrassD = LoadTex(TEXT("/Game/MS/Surfaces/Burnt_Grass_smlmnnn/T_Burnt_Grass_smlmnnn_D"));
		UTexture* GrassN = LoadTex(TEXT("/Game/MS/Surfaces/Burnt_Grass_smlmnnn/T_Burnt_Grass_smlmnnn_N"));
		UTexture* CliffD = LoadTex(TEXT("/Game/MS/Surfaces/Layered_Rock_Cliff_ubulehofw/T_Layered_Rock_Cliff_ubulehofw_D"));
		UTexture* CliffN = LoadTex(TEXT("/Game/MS/Surfaces/Layered_Rock_Cliff_ubulehofw/T_Layered_Rock_Cliff_ubulehofw_N"));
		if (!RoadD) { RoadD = LoadTex(TEXT("/Game/MS/Surfaces/Soil_Ground_xdhhdhl/T_Soil_Ground_xdhhdhl_D")); }
		if (!RoadN) { RoadN = LoadTex(TEXT("/Game/MS/Surfaces/Soil_Ground_xdhhdhl/T_Soil_Ground_xdhhdhl_N")); }

		if (!SoilD) { SoilD = LoadTex(TEXT("/Game/MS/Surfaces/Rocky_Soil_Ground_vb2qdgwew/T_Rocky_Soil_Ground_vb2qdgwew_D")); }
		if (!SoilN) { SoilN = LoadTex(TEXT("/Game/MS/Surfaces/Rocky_Soil_Ground_vb2qdgwew/T_Rocky_Soil_Ground_vb2qdgwew_N")); }
		if (!SoilD || !SoilN)
		{
			UE_LOG(LogTemp, Error, TEXT("[MSWorld] Required ground soil diffuse/normal textures are missing"));
			return nullptr;
		}
		const bool bHasGrass = GrassD && GrassN;
		const bool bHasRoad = RoadD && RoadN;
		const bool bHasCliff = CliffD && CliffN;

		// World-aligned UV coordinate (~420 cm tile for crisp ground grain, plus macro tint!)
		UMaterialExpressionWorldPosition* WPos = NewObject<UMaterialExpressionWorldPosition>(Mat);
		UMaterialExpressionComponentMask* WXY = NewObject<UMaterialExpressionComponentMask>(Mat);
		WXY->R = 1; WXY->G = 1; WXY->B = 0; WXY->A = 0;
		WXY->Input.Connect(0, WPos);

		// World-aligned anti-tiling UVs + low-frequency macro breakup + wet puddle mask (eliminates square repetition!)
		UMaterialExpressionConstant* TileDivC = NewObject<UMaterialExpressionConstant>(Mat);
		TileDivC->R = 520.0f;
		UMaterialExpressionDivide* UVMain = NewObject<UMaterialExpressionDivide>(Mat);
		UVMain->A.Connect(0, WXY);
		UVMain->B.Connect(0, TileDivC);

		UMaterialExpressionConstant* TileRoadC = NewObject<UMaterialExpressionConstant>(Mat);
		TileRoadC->R = 460.0f;
		UMaterialExpressionDivide* UVRoad = NewObject<UMaterialExpressionDivide>(Mat);
		UVRoad->A.Connect(0, WXY);
		UVRoad->B.Connect(0, TileRoadC);

		UMaterialExpressionConstant* TileMacroC = NewObject<UMaterialExpressionConstant>(Mat);
		TileMacroC->R = 2350.0f;
		UMaterialExpressionDivide* UVMacro = NewObject<UMaterialExpressionDivide>(Mat);
		UVMacro->A.Connect(0, WXY);
		UVMacro->B.Connect(0, TileMacroC);

		UMaterialExpressionConstant* TileCliffC = NewObject<UMaterialExpressionConstant>(Mat);
		TileCliffC->R = 880.0f;
		UMaterialExpressionDivide* UVCliff = NewObject<UMaterialExpressionDivide>(Mat);
		UVCliff->A.Connect(0, WXY);
		UVCliff->B.Connect(0, TileCliffC);

		UMaterialExpressionVertexColor* VC = NewObject<UMaterialExpressionVertexColor>(Mat);

		// Smooth trigonometric multi-octave macro breakup (0..1) + organic puddle basins (0..1)
		auto* MacroNoise = NewObject<UMaterialExpressionCustom>(Mat);
		MacroNoise->OutputType = CMOT_Float1;
		MacroNoise->Code = TEXT("float2 p = WP * 0.00055; float n = sin(p.x*1.7 + sin(p.y*1.3)) * cos(p.y*1.9 + cos(p.x*1.1)); float n2 = sin(p.x*4.3 + p.y*2.7) * 0.5; return saturate(0.5 + 0.35 * n + 0.15 * n2);");
		MacroNoise->Inputs.Empty();
		FCustomInput MacroIn; MacroIn.InputName = TEXT("WP"); MacroNoise->Inputs.Add(MacroIn);
		MacroNoise->Inputs[0].Input.Connect(0, WXY);

		auto* PuddleMask = NewObject<UMaterialExpressionCustom>(Mat);
		PuddleMask->OutputType = CMOT_Float1;
		PuddleMask->Code = TEXT("float2 p = WP * 0.00085; float2 w = float2(sin(p.y*2.3 + p.x*1.1), cos(p.x*2.1 - p.y*1.4)) * 0.65; float2 q = p + w; float h = sin(q.x*1.7 + sin(q.y*1.5)) * cos(q.y*1.9 - sin(q.x*1.3)) + 0.38*sin(q.x*4.7 - q.y*3.9) + 0.18*cos(q.x*9.1 + q.y*7.3); float m = smoothstep(0.68, 0.96, h); return saturate(m * 0.85 * (1.0 - SlopeA));");
		PuddleMask->Inputs.Empty();
		FCustomInput PWP; PWP.InputName = TEXT("WP"); PuddleMask->Inputs.Add(PWP);
		FCustomInput PSl; PSl.InputName = TEXT("SlopeA"); PuddleMask->Inputs.Add(PSl);
		PuddleMask->Inputs[0].Input.Connect(0, WXY);
		PuddleMask->Inputs[1].Input.Connect(4, VC);

		Mat->GetExpressionCollection().AddExpression(WPos);
		Mat->GetExpressionCollection().AddExpression(WXY);
		Mat->GetExpressionCollection().AddExpression(TileDivC);
		Mat->GetExpressionCollection().AddExpression(UVMain);
		Mat->GetExpressionCollection().AddExpression(TileRoadC);
		Mat->GetExpressionCollection().AddExpression(UVRoad);
		Mat->GetExpressionCollection().AddExpression(TileMacroC);
		Mat->GetExpressionCollection().AddExpression(UVMacro);
		Mat->GetExpressionCollection().AddExpression(TileCliffC);
		Mat->GetExpressionCollection().AddExpression(UVCliff);
		Mat->GetExpressionCollection().AddExpression(VC);
		Mat->GetExpressionCollection().AddExpression(MacroNoise);
		Mat->GetExpressionCollection().AddExpression(PuddleMask);

		auto MakeTex = [&](UTexture* T, UMaterialExpression* UV, bool bNormal) -> UMaterialExpressionTextureSample*
		{
			UMaterialExpressionTextureSample* S = NewObject<UMaterialExpressionTextureSample>(Mat);
			S->Texture = T;
			if (T && T->VirtualTextureStreaming)
			{
				S->SamplerType = bNormal ? SAMPLERTYPE_VirtualNormal : SAMPLERTYPE_VirtualColor;
			}
			else if (bNormal)
			{
				S->SamplerType = SAMPLERTYPE_Normal;
			}
			S->Coordinates.Connect(0, UV);
			Mat->GetExpressionCollection().AddExpression(S);
			return S;
		};

		auto Lerp3 = [&](UMaterialExpression* A, int32 AOut, UMaterialExpression* B, int32 BOut, UMaterialExpression* Alpha, int32 AlphaOut) -> UMaterialExpressionLinearInterpolate*
		{
			UMaterialExpressionLinearInterpolate* L = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
			L->A.Connect(AOut, A);
			L->B.Connect(BOut, B);
			L->Alpha.Connect(AlphaOut, Alpha);
			Mat->GetExpressionCollection().AddExpression(L);
			return L;
		};

		// Sample diffuse layers + dual-scale anti-tiling breakup!
		UMaterialExpressionTextureSample* DSoilBase = MakeTex(SoilD, UVMain, false);
		UMaterialExpressionTextureSample* DSoilMacro = MakeTex(MudD ? MudD : SoilD, UVMacro, false);
		UMaterialExpressionLinearInterpolate* SoilMix = Lerp3(DSoilBase, 0, DSoilMacro, 0, MacroNoise, 0);
		// Cool weathered slate-umber base soil (removes uniform warm desert tan!)
		UMaterialExpressionConstant3Vector* SoilCoolTint = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		SoilCoolTint->Constant = FLinearColor(0.72f, 0.70f, 0.66f);
		UMaterialExpressionMultiply* SoilBlended = NewObject<UMaterialExpressionMultiply>(Mat);
		SoilBlended->A.Connect(0, SoilMix);
		SoilBlended->B.Connect(0, SoilCoolTint);
		Mat->GetExpressionCollection().AddExpression(SoilCoolTint);
		Mat->GetExpressionCollection().AddExpression(SoilBlended);
		UMaterialExpressionTextureSample* DRoad = bHasRoad ? MakeTex(RoadD, UVRoad, false) : nullptr;
		UMaterialExpressionTextureSample* DGrass = bHasGrass ? MakeTex(GrassD, UVMain, false) : nullptr;
		UMaterialExpressionTextureSample* DCliff = bHasCliff ? MakeTex(CliffD, UVCliff, false) : nullptr;

		// Deep wet volcanic charcoal-slate ash for Ashen Ridge & Cinder Foundry!
		UMaterialExpressionConstant3Vector* AshTint = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		AshTint->Constant = FLinearColor(0.18f, 0.17f, 0.19f);
		UMaterialExpressionMultiply* AshD = NewObject<UMaterialExpressionMultiply>(Mat);
		AshD->A.Connect(0, SoilBlended);
		AshD->B.Connect(0, AshTint);
		Mat->GetExpressionCollection().AddExpression(AshTint);
		Mat->GetExpressionCollection().AddExpression(AshD);

		// Organic worn gravel & earth trail blend modulated by macro noise (zero boxy brick stripes!)
		auto* RoadMix = NewObject<UMaterialExpressionCustom>(Mat);
		RoadMix->OutputType = CMOT_Float1;
		RoadMix->Code = TEXT("return saturate(R * (0.45 + 0.55 * N));");
		RoadMix->Inputs.Empty();
		FCustomInput RM1; RM1.InputName = TEXT("R"); RoadMix->Inputs.Add(RM1);
		FCustomInput RM2; RM2.InputName = TEXT("N"); RoadMix->Inputs.Add(RM2);
		RoadMix->Inputs[0].Input.Connect(1, VC);
		RoadMix->Inputs[1].Input.Connect(0, MacroNoise);
		Mat->GetExpressionCollection().AddExpression(RoadMix);

		UMaterialExpression* Col = SoilBlended;
		if (bHasGrass)
		{
			UMaterialExpressionConstant3Vector* MossTint = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			MossTint->Constant = FLinearColor(0.40f, 0.58f, 0.30f);
			UMaterialExpressionMultiply* MossD = NewObject<UMaterialExpressionMultiply>(Mat);
			MossD->A.Connect(0, DGrass);
			MossD->B.Connect(0, MossTint);
			Mat->GetExpressionCollection().AddExpression(MossTint);
			Mat->GetExpressionCollection().AddExpression(MossD);
			Col = Lerp3(Col, 0, MossD, 0, VC, 2);
		}
		Col = Lerp3(Col, 0, AshD, 0, VC, 3);
		if (bHasRoad)  { Col = Lerp3(Col, 0, DRoad, 0, RoadMix, 0); }
		if (bHasCliff) { Col = Lerp3(Col, 0, DCliff, 0, VC, 4); }

		// Damp rain-soaked darkening: multiplies textured ground so gravel/mud grain stays crisp (zero flat ovals!)
		UMaterialExpressionConstant3Vector* WetTint = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		WetTint->Constant = FLinearColor(0.46f, 0.43f, 0.40f);
		UMaterialExpressionConstant3Vector* MoodTint = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		MoodTint->Constant = FLinearColor(0.50f, 0.52f, 0.56f);
		UMaterialExpressionMultiply* DryCol = NewObject<UMaterialExpressionMultiply>(Mat);
		DryCol->A.Connect(0, Col);
		DryCol->B.Connect(0, MoodTint);
		UMaterialExpressionMultiply* WetCol = NewObject<UMaterialExpressionMultiply>(Mat);
		WetCol->A.Connect(0, DryCol);
		WetCol->B.Connect(0, WetTint);
		UMaterialExpressionLinearInterpolate* FinalCol = Lerp3(DryCol, 0, WetCol, 0, PuddleMask, 0);
		Mat->GetExpressionCollection().AddExpression(WetTint);
		Mat->GetExpressionCollection().AddExpression(MoodTint);
		Mat->GetExpressionCollection().AddExpression(DryCol);
		Mat->GetExpressionCollection().AddExpression(WetCol);

		Mat->GetEditorOnlyData()->BaseColor.Connect(0, FinalCol);

		// Blend normal maps across the same paired vertex channels and normalize
		UMaterialExpressionTextureSample* NSoil = MakeTex(SoilN, UVMain, true);
		UMaterialExpression* Norm = NSoil;
		if (bHasGrass) { Norm = Lerp3(Norm, 0, MakeTex(GrassN, UVMain, true), 0, VC, 2); }
		if (bHasRoad)  { Norm = Lerp3(Norm, 0, MakeTex(RoadN, UVRoad, true), 0, RoadMix, 0); }
		if (bHasCliff) { Norm = Lerp3(Norm, 0, MakeTex(CliffN, UVCliff, true), 0, VC, 4); }
		UMaterialExpressionNormalize* NormOut = NewObject<UMaterialExpressionNormalize>(Mat);
		NormOut->VectorInput.Connect(0, Norm);
		Mat->GetExpressionCollection().AddExpression(NormOut);
		Mat->GetEditorOnlyData()->Normal.Connect(0, NormOut);

		// Rich natural roughness: varied matte earth (0.82-0.96) + glossy wet mud puddles (0.16)
		auto* DryRough = NewObject<UMaterialExpressionCustom>(Mat);
		DryRough->OutputType = CMOT_Float1;
		DryRough->Code = TEXT("return lerp(0.84, 0.96, N);");
		DryRough->Inputs.Empty();
		FCustomInput DRIn; DRIn.InputName = TEXT("N"); DryRough->Inputs.Add(DRIn);
		DryRough->Inputs[0].Input.Connect(0, MacroNoise);
		UMaterialExpressionConstant* WetRough = NewObject<UMaterialExpressionConstant>(Mat);
		WetRough->R = 0.42f;
		UMaterialExpressionConstant* SpecC = NewObject<UMaterialExpressionConstant>(Mat);
		SpecC->R = 0.22f;
		Mat->GetExpressionCollection().AddExpression(DryRough);
		Mat->GetExpressionCollection().AddExpression(WetRough);
		Mat->GetExpressionCollection().AddExpression(SpecC);
		UMaterialExpressionLinearInterpolate* FinalRough = Lerp3(DryRough, 0, WetRough, 0, PuddleMask, 0);
		Mat->GetEditorOnlyData()->Roughness.Connect(0, FinalRough);
		Mat->GetEditorOnlyData()->Specular.Connect(0, SpecC);

		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		if (!SaveAssetPackage(Mat))
		{
			UE_LOG(LogTemp, Error, TEXT("[MSWorld] Failed to save M_AshboundWorldPBR"));
			return nullptr;
		}
		UE_LOG(LogTemp, Display, TEXT("[MSWorld] Built M_AshboundWorldPBR (4-layer Megascans PBR slope/biome ground)"));
		return Mat;
	}

	static UStaticMesh* BuildTerrainMesh(UMaterialInterface* GroundMat)
	{
		UPackage* Pkg = CreatePackage(*TerrainPackage);
		if (FPackageName::DoesPackageExist(TerrainPackage)) { Pkg->FullyLoad(); }
		UStaticMesh* Mesh = FPackageName::DoesPackageExist(TerrainPackage) ? LoadObject<UStaticMesh>(nullptr, *TerrainPackage) : nullptr;
		if (!Mesh)
		{
			Mesh = NewObject<UStaticMesh>(Pkg, TEXT("SM_AshboundTerrain"), RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Mesh);
		}
		if (Mesh->GetNumSourceModels() == 0) { Mesh->AddSourceModel(); }
		FMeshDescription Desc;
		FStaticMeshAttributes Attrs(Desc);
		Attrs.Register();
		TPolygonGroupAttributesRef<FName> GroupNames = Attrs.GetPolygonGroupMaterialSlotNames();
		const FPolygonGroupID PG = Desc.CreatePolygonGroup();
		GroupNames[PG] = TEXT("Ground");

		TVertexAttributesRef<FVector3f> Pos = Attrs.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector2f> UV = Attrs.GetVertexInstanceUVs();
		TVertexInstanceAttributesRef<FVector3f> Norm = Attrs.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector4f> Col = Attrs.GetVertexInstanceColors();
		UV.SetNumChannels(1);

		const int32 N = GridRes + 1;
		const double Step = (HalfSize * 2.0) / GridRes;
		TArray<FVertexID> VIds;
		VIds.SetNum(N * N);
		TArray<FVector3f> VNorms;
		VNorms.SetNum(N * N);
		TArray<FVector4f> VCols;
		VCols.SetNum(N * N);

		for (int32 Y = 0; Y < N; ++Y)
		{
			for (int32 X = 0; X < N; ++X)
			{
				const double WX = -HalfSize + X * Step;
				const double WY = -HalfSize + Y * Step;
				const double WZ = SampleHeight(WX, WY);
				const FVector Nrm = SampleNormal(WX, WY);
				const FVector2D P(WX, WY);

				const double RoadD = MinRoadDistance(P);
				double RoadW = (1.0 - SmoothStep(220.0, 560.0, RoadD)) * 0.85;
				// Subtle stone-worn center inside hubs (keep outer areas mossy forest earth!)
				for (const FSiteDef& Site : Sites)
				{
					const double SD = FVector2D::Distance(P, Site.Pos);
					RoadW = FMath::Max(RoadW, (1.0 - SmoothStep(Site.FlatRadius * 0.16, Site.FlatRadius * 0.34, SD)) * 0.68);
				}

				const double GroveD = FMath::Min(
					FVector2D::Distance(P, FVector2D(-13500.0, 12500.0)),
					FVector2D::Distance(P, FVector2D(-19500.0, 23500.0)));
				const double MossW = FMath::Clamp(
					(1.0 - SmoothStep(5000.0, 22000.0, GroveD)) * 0.94
					+ 0.32 * (Fbm(WX / 6500.0 - 5.1, WY / 6500.0 + 2.2) * 0.5 + 0.5),
					0.0, 1.0);

				const double FoundryD = FMath::Min(
					FVector2D::Distance(P, FVector2D(13500.0, -11500.0)),
					FVector2D::Distance(P, FVector2D(-27500.0, -1500.0)) * 1.15);
				const double AshW = FMath::Clamp(
					(1.0 - SmoothStep(4500.0, 19500.0, FoundryD)) * 0.98
					+ 0.22 * FMath::Max(0.0, Fbm(WX / 4500.0 + 9.0, WY / 4500.0 - 6.0)),
					0.0, 1.0);

				const double CliffW = SmoothStep(0.14, 0.42, 1.0 - Nrm.Z);

				const int32 Idx = Y * N + X;
				const FVertexID VId = Desc.CreateVertex();
				Pos[VId] = FVector3f(static_cast<float>(WX), static_cast<float>(WY), static_cast<float>(WZ));
				VIds[Idx] = VId;
				VNorms[Idx] = FVector3f(Nrm);
				VCols[Idx] = FVector4f(static_cast<float>(RoadW), static_cast<float>(MossW), static_cast<float>(AshW), static_cast<float>(CliffW));
			}
		}

		for (int32 Y = 0; Y < GridRes; ++Y)
		{
			for (int32 X = 0; X < GridRes; ++X)
			{
				const int32 A = Y * N + X;
				const int32 B = A + 1;
				const int32 C = A + N;
				const int32 D = C + 1;
				auto AddTri = [&](int32 I0, int32 I1, int32 I2)
				{
					TArray<FVertexInstanceID> Tri;
					for (int32 K : { I0, I1, I2 })
					{
						const FVertexInstanceID Inst = Desc.CreateVertexInstance(VIds[K]);
						const FVector3f& P = Pos[VIds[K]];
						UV.Set(Inst, 0, FVector2f(P.X / 450.0f, P.Y / 450.0f));
						Norm[Inst] = VNorms[K];
						Col[Inst] = VCols[K];
						Tri.Add(Inst);
					}
					Desc.CreatePolygon(PG, Tri);
				};
				// UE left-handed CW winding facing +Z
				AddTri(A, D, B);
				AddTri(A, C, D);
			}
		}

		if (Mesh->GetStaticMaterials().Num() == 0)
		{
			Mesh->GetStaticMaterials().Add(FStaticMaterial(GroundMat, TEXT("Ground")));
		}
		else
		{
			Mesh->GetStaticMaterials()[0] = FStaticMaterial(GroundMat, TEXT("Ground"));
		}

		UStaticMesh::FBuildMeshDescriptionsParams BuildParams;
		BuildParams.bBuildSimpleCollision = false;
		BuildParams.bFastBuild = false;
		Mesh->BuildFromMeshDescriptions({ &Desc }, BuildParams);
		Mesh->CreateBodySetup();
		if (UBodySetup* BS = Mesh->GetBodySetup())
		{
			BS->CollisionTraceFlag = CTF_UseComplexAsSimple;
			BS->InvalidatePhysicsData();
			BS->CreatePhysicsMeshes();
		}
		if (!SaveAssetPackage(Mesh))
		{
			UE_LOG(LogTemp, Error, TEXT("[MSWorld] Failed to save SM_AshboundTerrain"));
			return nullptr;
		}
		UE_LOG(LogTemp, Display, TEXT("[MSWorld] Built SM_AshboundTerrain (%dx%d, %.1fm spacing, vertex-color PBR splats)"), GridRes, GridRes, Step / 100.0);
		return Mesh;
	}

	static void SetValleyNavBrush(ANavMeshBoundsVolume* Nav)
	{
		if (!Nav) { return; }
		if (!Nav->Brush)
		{
			Nav->Brush = NewObject<UModel>(Nav, NAME_None, RF_Transactional);
			Nav->Brush->Initialize(nullptr, true);
		}
		UCubeBuilder* Cube = NewObject<UCubeBuilder>(Nav);
		if (Cube)
		{
			Cube->X = 88000.0f;
			Cube->Y = 88000.0f;
			Cube->Z = 12000.0f;
			Nav->BrushBuilder = Cube;
			Cube->Build(Nav->GetWorld(), Nav);
		}
		if (UBrushComponent* Brush = Nav->GetBrushComponent())
		{
			Brush->Brush = Nav->Brush;
			Brush->SetCollisionProfileName(TEXT("NoCollision"));
			Brush->UpdateBounds();
			Brush->ReregisterComponent();
		}
		UE_LOG(LogTemp, Display, TEXT("[MSWorld] NavBounds volume box: %s"), *Nav->GetBounds().GetBox().ToString());
	}

	static ANiagaraActor* SpawnVFX(UWorld* World, const TCHAR* AssetPath, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const TCHAR* Label = nullptr)
	{
		if (!World || !AssetPath || !*AssetPath) { return nullptr; }
		UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, AssetPath);
		if (!Sys)
		{
			UE_LOG(LogTemp, Warning, TEXT("[MSWorld] Missing Niagara VFX asset: %s"), AssetPath);
			return nullptr;
		}
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANiagaraActor* VFXActor = World->SpawnActor<ANiagaraActor>(Loc, Rot, SP);
		if (!VFXActor) { return nullptr; }
		VFXActor->SetDestroyOnSystemFinish(false);
		VFXActor->SetActorScale3D(Scale);
		if (UNiagaraComponent* Comp = VFXActor->GetNiagaraComponent())
		{
			Comp->SetAsset(Sys);
			Comp->SetAutoActivate(true);
			Comp->Activate(true);
		}
		if (Label && *Label)
		{
			VFXActor->SetActorLabel(Label);
		}
		return VFXActor;
	}

	static bool IsWalkThroughArchMesh(const FString& MeshPath)
	{
		return MeshPath.Contains(TEXT("SM_Modular_Church_Ruin_Stone_Arch_02"))
			|| MeshPath.Contains(TEXT("SM_Modular_Church_Ruin_Stone_Door"))
			|| MeshPath.Contains(TEXT("SM_ArchWay_01"));
	}

	static void EnsureWalkableArchCollision(UStaticMesh* Mesh, const FString& MeshPath)
	{
		if (!Mesh || !IsWalkThroughArchMesh(MeshPath)) { return; }
		Mesh->CreateBodySetup();
		if (UBodySetup* BS = Mesh->GetBodySetup())
		{
			if (BS->CollisionTraceFlag != CTF_UseComplexAsSimple)
			{
				BS->CollisionTraceFlag = CTF_UseComplexAsSimple;
				BS->InvalidatePhysicsData();
				BS->CreatePhysicsMeshes();
				Mesh->MarkPackageDirty();
				const bool bSaved = SaveAssetPackage(Mesh);
				UE_LOG(LogTemp, Display, TEXT("[MSWorld] Set CTF_UseComplexAsSimple on walkthrough arch %s (saved=%d)"), *Mesh->GetName(), bSaved ? 1 : 0);
			}
		}
	}

	struct FClusterBucket
	{
		UStaticMesh* Mesh = nullptr;
		UMaterialInterface* MatOverride = nullptr;
		bool bCollision = false;
		bool bCastShadow = true;
		int32 StartCull = 0;
		int32 EndCull = 0;
		TArray<FTransform> Transforms;
	};

	class FSceneryBuilder
	{
	public:
		UWorld* World = nullptr;
		TMap<FString, FClusterBucket> Buckets;
		TMap<FString, UStaticMesh*> MeshCache;

		UStaticMesh* LoadMesh(const TCHAR* Path)
		{
			if (!Path || !*Path) { return nullptr; }
			if (UStaticMesh** Found = MeshCache.Find(Path)) { return *Found; }
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Path);
			EnsureWalkableArchCollision(M, Path);
			MeshCache.Add(Path, M);
			return M;
		}

		FVector GroundOffset(UStaticMesh* M, const FQuat& Rot, const FVector& Scale)
		{
			if (!M) { return FVector::ZeroVector; }
			const FBox B = M->GetBoundingBox().TransformBy(FTransform(Rot, FVector::ZeroVector, Scale));
			return FVector(0.0, 0.0, -B.Min.Z);
		}

		void Add(const TCHAR* MeshPath, const FTransform& T, bool bCollision, bool bCastShadow = true,
			int32 StartCull = 0, int32 EndCull = 0, double SinkCm = 0.0, UMaterialInterface* MatOverride = nullptr)
		{
			UStaticMesh* M = LoadMesh(MeshPath);
			if (!M) { return; }
			const FString Key = FString::Printf(TEXT("%s|%d|%d|%d|%d|%p"), MeshPath, bCollision ? 1 : 0, bCastShadow ? 1 : 0, StartCull, EndCull, MatOverride);
			FClusterBucket& B = Buckets.FindOrAdd(Key);
			B.Mesh = M;
			B.MatOverride = MatOverride;
			B.bCollision = bCollision;
			B.bCastShadow = bCastShadow;
			B.StartCull = StartCull;
			B.EndCull = EndCull;
			FTransform Grounded = T;
			Grounded.AddToTranslation(FVector(0.0, 0.0, GroundOffset(M, T.GetRotation(), T.GetScale3D()).Z - SinkCm));
			B.Transforms.Add(Grounded);
		}

		void AddOnTerrain(const TCHAR* MeshPath, double X, double Y, float Yaw, FVector Scale,
			bool bCollision, bool bCastShadow = true, int32 StartCull = 0, int32 EndCull = 0, double SinkCm = 8.0, bool bAlignSlope = false)
		{
			const double Z = SampleHeight(X, Y);
			FRotator Rot(0.0f, Yaw, 0.0f);
			if (bAlignSlope)
			{
				const FVector N = SampleNormal(X, Y);
				const FQuat Align = FQuat::FindBetweenNormals(FVector::UpVector, N);
				Rot = (Align * FRotator(0.0f, Yaw, 0.0f).Quaternion()).Rotator();
			}
			Add(MeshPath, FTransform(Rot, FVector(X, Y, Z), Scale), bCollision, bCastShadow, StartCull, EndCull, SinkCm);
		}

		void AddLanternLight(double X, double Y, double ZOffset, FLinearColor Color, float Intensity, float Radius)
		{
			APointLight* L = World->SpawnActor<APointLight>(FVector(X, Y, SampleHeight(X, Y) + ZOffset), FRotator::ZeroRotator);
			if (!L) { return; }
			if (UPointLightComponent* PL = L->PointLightComponent)
			{
				// Configure properties on a Movable light so UE5.9 honors color, units, candelas, radius & zero specular!
				PL->SetMobility(EComponentMobility::Movable);
				PL->LightColor = Color.ToFColor(true);
				PL->IntensityUnits = ELightUnits::Candelas;
				PL->Intensity = FMath::Clamp(Intensity * 0.0022f, 1.4f, 3.8f);
				PL->AttenuationRadius = FMath::Min(Radius, 820.0f);
				PL->CastShadows = false;
				PL->SoftSourceRadius = 42.0f;
				PL->SpecularScale = 0.0f;
				PL->MarkRenderStateDirty();
			}
		}

		void Flush()
		{
			AAshboundWorldScenery* Actor = World->SpawnActor<AAshboundWorldScenery>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!Actor) { return; }
			Actor->SetActorLabel(TEXT("AshboundMegascansScenery"));
			int32 TotalInstances = 0;
			for (const auto& Pair : Buckets)
			{
				const FClusterBucket& B = Pair.Value;
				if (!B.Mesh || B.Transforms.IsEmpty()) { continue; }
				UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(Actor);
				Comp->CreationMethod = EComponentCreationMethod::Instance;
				Actor->AddInstanceComponent(Comp);
				Comp->SetupAttachment(Actor->GetRootComponent());
				Comp->SetMobility(EComponentMobility::Static);
				Comp->SetStaticMesh(B.Mesh);
				if (B.MatOverride) { Comp->SetMaterial(0, B.MatOverride); }
				Comp->SetCollisionProfileName(B.bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
				Comp->SetCanEverAffectNavigation(B.bCollision);
				Comp->SetCastShadow(B.bCastShadow);
				if (B.EndCull > 0)
				{
					Comp->SetCullDistances(B.StartCull, B.EndCull);
				}
				Comp->RegisterComponent();
				Comp->AddInstances(B.Transforms, false, true);
				TotalInstances += B.Transforms.Num();
			}
			UE_LOG(LogTemp, Display, TEXT("[MSWorld] Flushed %d HISM clusters / %d total real Megascans instances"), Buckets.Num(), TotalInstances);
		}
	};

	static const TCHAR* ResolveDecorativeLantern(FSceneryBuilder& S)
	{
		// Use SM_Lantern_00_N1 (real 84 cm standing Gothic post lantern!) so lanterns sit grounded with zero floating poles!
		static const TCHAR* Standing = TEXT("/Game/CustomAssets/Lantern_00/SM_Lantern_00_N1");
		static const TCHAR* Fallback = TEXT("/Game/Meshes/Lantern/SM_ManMade_Lantern_02");
		return S.LoadMesh(Standing) ? Standing : Fallback;
	}

	static void AddArchWayWithTop(FSceneryBuilder& S, double X, double Y, float YawDeg, float Scale, double SinkCm = 40.0)
	{
		const TCHAR* ArchBase = TEXT("/Game/CustomAssets/Arch/SM_ArchWay_01_N1");
		const TCHAR* ArchTop = TEXT("/Game/CustomAssets/Arch/SM_ArchTop_01_N1");
		S.AddOnTerrain(ArchBase, X, Y, YawDeg, FVector(Scale), true, true, 0, 0, SinkCm);
		if (UStaticMesh* BaseMesh = S.LoadMesh(ArchBase))
		{
			const FBox B = BaseMesh->GetBoundingBox();
			const double TopZOffset = B.IsValid ? (B.Max.Z - B.Min.Z) * Scale - SinkCm : 1994.0 * Scale;
			const FRotator Rot(0.0f, YawDeg, 0.0f);
			const double BaseZ = SampleHeight(X, Y);
			if (S.LoadMesh(ArchTop))
			{
				S.Add(ArchTop, FTransform(Rot, FVector(X, Y, BaseZ + TopZOffset), FVector(Scale)), true, true, 0, 0, 18.0);
			}
		}
	}

	static void AddStructureSkirt(FSceneryBuilder& S, double CX, double CY, double Radius, int32 Count)
	{
		static const TCHAR* SkirtStones[] = {
			TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/SM_MossyStonesPack_00"),
			TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/SM_MossyStonesPack_02"),
			TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_00"),
			TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_02"),
			TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_01_N1"),
			TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_02_N1"),
			TEXT("/Game/Megascans/3D_Plants/GroundCoverA/SM_GroundCover_02"),
		};
		for (int32 I = 0; I < Count; ++I)
		{
			const double Ang = (I / static_cast<double>(FMath::Max(1, Count))) * 2.0 * PI + FMath::Sin(CX * 0.01 + I * 1.7) * 0.25;
			const double R = Radius * (0.88 + 0.28 * FMath::Abs(FMath::Cos(I * 2.3 + CY * 0.01)));
			const double PX = CX + FMath::Cos(Ang) * R;
			const double PY = CY + FMath::Sin(Ang) * R;
			const int32 Pick = (I + static_cast<int32>(FMath::Abs(CX * 0.01))) % UE_ARRAY_COUNT(SkirtStones);
			const float Sc = (Pick < 2) ? 0.95f : (Pick < 4 ? 1.35f : 1.55f);
			S.AddOnTerrain(SkirtStones[Pick], PX, PY, static_cast<float>(FMath::RadiansToDegrees(Ang) + I * 47.0), FVector(Sc), false, false, 6000, 14000, 8.0, true);
		}
	}

	static void BuildMedievalCottage(FSceneryBuilder& S, double CX, double CY, float YawDeg)
	{
		// Real complete multi-story medieval house (slate roof, timber frame, chimneys, porch & solid box collision!)
		const TCHAR* HouseSM = TEXT("/Game/Ashbound/Props/Buildings/SM_AvonmereHouse");
		S.AddOnTerrain(HouseSM, CX, CY, YawDeg, FVector(0.92f), true, true, 0, 0, 14.0, false);
		AddStructureSkirt(S, CX, CY, 440.0, 14);

		const double BaseZ = SampleHeight(CX, CY);
		const FQuat Q = FRotator(0.0f, YawDeg, 0.0f).Quaternion();
		const FVector LP = FVector(CX, CY, BaseZ) + Q.RotateVector(FVector(240, -680, 0));
		S.AddOnTerrain(ResolveDecorativeLantern(S), LP.X, LP.Y, YawDeg, FVector(1.45f), true, true, 0, 20000, 8.0);
		S.AddLanternLight(LP.X, LP.Y, 155.0, FLinearColor(1.0f, 0.56f, 0.22f), 680.0f, 640.0f);
	}

	static void BuildLanternPost(FSceneryBuilder& S, double X, double Y, FLinearColor LightCol, float Intensity, float Radius)
	{
		const float Yaw = static_cast<float>(FMath::Sin(X * 0.01) * 180.0);
		S.AddOnTerrain(ResolveDecorativeLantern(S), X, Y, Yaw, FVector(1.55f), true, true, 0, 22000, 8.0);
		S.AddLanternLight(X, Y, 118.0, LightCol, Intensity, FMath::Min(Radius, 780.0f));
		S.AddOnTerrain(TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/SM_MossyStonesPack_00"), X + 24.0, Y - 20.0, Yaw + 40.0f, FVector(0.55f), false, false, 4000, 10000, 7.0, true);
	}

	static void AddSpringDressing(FSceneryBuilder& S, double CX, double CY)
	{
		static const TCHAR* RimRocks[] = {
			TEXT("/Game/Megascans/3D_Assets/MossyRock/SM_MossyRock"),
			TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/SM_MossyStonesPack_01"),
			TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/SM_MossyStonesPack_03"),
			TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_05"),
			TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_06"),
			TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_02"),
			TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_03"),
			TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_04"),
			TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_04_N1"),
			TEXT("/Game/Megascans/3D_Plants/MattedPratia/SM_MattedPratia_04"),
		};
		for (int32 I = 0; I < 16; ++I)
		{
			const double Ang = (I / 16.0) * 2.0 * PI;
			const double R = 360.0 + (I % 3) * 58.0; // Inner R < 340 cm stays clear for launching!
			const double PX = CX + FMath::Cos(Ang) * R;
			const double PY = CY + FMath::Sin(Ang) * R;
			const int32 Pick = I % UE_ARRAY_COUNT(RimRocks);
			const float Sc = (Pick == 0) ? 0.72f : (Pick < 3 ? 1.15f : 1.55f);
			S.AddOnTerrain(RimRocks[Pick], PX, PY, static_cast<float>(FMath::RadiansToDegrees(Ang) + I * 31.0), FVector(Sc), Pick == 0, Pick == 0, 5200, 14000, Pick == 0 ? 22.0 : 8.0, true);
		}
		// Two ancient sentinel swords planted upright beside the wind-column shrine rim!
		const TCHAR* SwordSM = TEXT("/Game/Megascans/3D_Assets/Sword/SM_Sword");
		S.Add(SwordSM, FTransform(FRotator(0.0f, 35.0f, 78.0f), FVector(CX + 385.0, CY + 120.0, SampleHeight(CX + 385.0, CY + 120.0) + 8.0), FVector(1.35f)), false, true, 0, 16000, 0.0);
		S.Add(SwordSM, FTransform(FRotator(0.0f, 215.0f, -74.0f), FVector(CX - 395.0, CY - 140.0, SampleHeight(CX - 395.0, CY - 140.0) + 8.0), FVector(1.30f)), false, true, 0, 16000, 0.0);
	}
}

UAshboundMegascansWorldCommandlet::UAshboundMegascansWorldCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UAshboundMegascansWorldCommandlet::Main(const FString& Params)
{
	using namespace AshboundMSWorld;
	UE_LOG(LogTemp, Display, TEXT("[MSWorld] === Rebuilding L_AshboundWorld with REAL Megascans Dark Ruins & Medieval Village ==="));

	if (Params.Contains(TEXT("MaterialOnly")))
	{
		UMaterial* GroundMat = BuildPBRGroundMaterial();
		UE_LOG(LogTemp, Display, TEXT("[MSWorld] MaterialOnly complete: %d"), GroundMat ? 1 : 0);
		return GroundMat ? 0 : 1;
	}

	if (!ImportAtlasTexture())
	{
		UE_LOG(LogTemp, Error, TEXT("[MSWorld] Failed to import/save T_ExplorationAtlas"));
		return 1;
	}
	UMaterial* GroundMat = BuildPBRGroundMaterial();
	if (!GroundMat)
	{
		UE_LOG(LogTemp, Error, TEXT("[MSWorld] Failed to build M_AshboundWorldPBR"));
		return 1;
	}
	UStaticMesh* TerrainMesh = BuildTerrainMesh(GroundMat);
	if (!TerrainMesh)
	{
		UE_LOG(LogTemp, Error, TEXT("[MSWorld] Failed to build terrain mesh"));
		return 1;
	}

	UBlueprint* BossBP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundBoss"));
	UBlueprint* DummyBP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundDummy"));
	UBlueprint* GameMode = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundGameMode"));
	if (!BossBP || !DummyBP || !GameMode)
	{
		UE_LOG(LogTemp, Error, TEXT("[MSWorld] Missing BP_AshboundBoss, BP_AshboundDummy, or BP_AshboundGameMode"));
		return 1;
	}

	UPackage* MapPkg = CreatePackage(*MapPackage);
	if (FPackageName::DoesPackageExist(MapPackage))
	{
		MapPkg->FullyLoad();
		if (UWorld* OldWorld = UWorld::FindWorldInPackage(MapPkg))
		{
			OldWorld->CleanupWorld();
			OldWorld->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty | REN_NonTransactional);
		}
		TArray<UObject*> OldObjects;
		GetObjectsWithPackage(MapPkg, OldObjects, EGetObjectsFlags::None);
		for (UObject* Obj : OldObjects)
		{
			if (Obj && Obj != MapPkg)
			{
				Obj->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty | REN_NonTransactional);
			}
		}
	}
	UWorldFactory* WF = NewObject<UWorldFactory>();
	WF->WorldType = EWorldType::Inactive;
	WF->bInformEngineOfWorld = true;
	WF->bCreateWorldPartition = false;
	UWorld* World = Cast<UWorld>(WF->FactoryCreateNew(UWorld::StaticClass(), MapPkg, TEXT("L_AshboundWorld"), RF_Public | RF_Standalone, nullptr, GWarn));
	if (!World) { return 1; }

	// 1. Spawn sculpted PBR terrain mesh
	AStaticMeshActor* TerrainActor = World->SpawnActor<AStaticMeshActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TerrainActor)
	{
		UE_LOG(LogTemp, Error, TEXT("[MSWorld] Failed to spawn terrain actor"));
		return 1;
	}
	TerrainActor->SetActorLabel(TEXT("SM_AshboundTerrain"));
	UStaticMeshComponent* TC = TerrainActor->GetStaticMeshComponent();
	TC->SetMobility(EComponentMobility::Static);
	TC->SetStaticMesh(TerrainMesh);
	TC->SetMaterial(0, GroundMat);
	TC->SetCollisionProfileName(TEXT("BlockAll"));
	TC->SetCastShadow(true);

	FSceneryBuilder S;
	S.World = World;
	FRandomStream Rng(20261222);

	const TCHAR* ArchGothic = TEXT("/Game/MS/3D/Modular_Church_Ruin_Stone_Arch_02_xjurabvs/SM_Modular_Church_Ruin_Stone_Arch_02_xjurabvs_00_N1");
	const TCHAR* RuinDoor = TEXT("/Game/MS/3D/Modular_Church_Ruin_Stone_Door_xjvibecga/SM_Modular_Church_Ruin_Stone_Door_xjvibecga_00_N1");
	const TCHAR* RuinWindow = TEXT("/Game/MS/3D/Modular_Church_Ruin_Stone_Window_xjsiabp/SM_Modular_Church_Ruin_Stone_Window_xjsiabp_00_N1");
	const TCHAR* RuinKit0 = TEXT("/Game/MS/3D/Modular_ChurchRuin_Stone_Kit_yh3kddhiy/SM_Modular_ChurchRuin_Stone_Kit_yh3kddhiy_00_N1");
	const TCHAR* RuinWall = TEXT("/Game/MS/3D/Modular_Ruins_Wall_vdcjbgo/SM_Ruins_Wall_vdcjbgo_N1");
	const TCHAR* RomanCol = TEXT("/Game/MS/3D/Roman_Column_wj3keakqx/Smart/SM_wj3keakqx_Smart_00_N1");
	const TCHAR* StoneCoffin = TEXT("/Game/MS/3D/Roman_Stone_Coffin_wj3kdjqqx/SM_Roman_Stone_Coffin_wj3kdjqqx_00_N1");
	const TCHAR* ArchAngled = TEXT("/Game/CustomAssets/Bridge/SM_Arch_Angled_01_N1");
	const TCHAR* ArchFlat = TEXT("/Game/CustomAssets/Bridge/SM_Arch_Flat_01_N1");
	const TCHAR* BridgeCol = TEXT("/Game/CustomAssets/Bridge/SM_BridgeColumn_01_N1");
	const TCHAR* ArchWay = TEXT("/Game/CustomAssets/Arch/SM_ArchWay_01_N1");
	const TCHAR* ShrineStairs = TEXT("/Game/MS/3D/Japanese_Shrine_Stairs_ud4mbgtfa/SM_Japanese_Shrine_Stairs_ud4mbgtfa_N1");
	const TCHAR* CastleStairs = TEXT("/Game/Megascans/3D_Assets/DamagedCastleStairs/SM_DamagedCastleStairs");
	const TCHAR* ShrineFloorA = TEXT("/Game/Megascans/3D_Assets/JapaneseShrineStoneFloorA/SM_JapaneseShrineStoneFloorA");
	const TCHAR* ShrineFloorB = TEXT("/Game/Megascans/3D_Assets/JapaneseShrineStoneFloorB/SM_JapaneseShrineStoneFloorB");
	const TCHAR* ShrineFloorC = TEXT("/Game/Megascans/3D_Assets/JapaneseShrineStoneFloorC/SM_JapaneseShrineStoneFloorC_00");
	const TCHAR* CastleWall = TEXT("/Game/Megascans/3D_Assets/CastleWall/SM_CastleWall");
	const TCHAR* MossyWall = TEXT("/Game/Megascans/3D_Assets/MossyStoneWallB/SM_MossyStoneWallB");
	const TCHAR* BrickBase0 = TEXT("/Game/MS/3D/Modular_Brick_Ruins_Base_Kit_xjotbfniy/SM_Modular_Brick_Ruins_Base_Kit_M_xjotbfniy_00_N1");
	const TCHAR* BrickWin = TEXT("/Game/MS/3D/Modular_Brick_Ruins_Window_Kit_xjotbgviy/SM_Modular_Brick_Ruins_Window_Kit_xjotbgviy_00_N1");
	const TCHAR* Furnace = TEXT("/Game/Meshes/Furnace/SM_Furnace_Low");
	const TCHAR* Chimney = TEXT("/Game/Meshes/Furnace/SM_Furnace_ChimneyAddon");
	const TCHAR* AnvilA = TEXT("/Game/Megascans/3D_Assets/BlacksmithAnvilA/SM_BlacksmithAnvilA");
	const TCHAR* GraveA = TEXT("/Game/Megascans/3D_Assets/GraveA/SM_GraveA_00");
	const TCHAR* GraveB = TEXT("/Game/Megascans/3D_Assets/GraveB/SM_GraveB");
	const TCHAR* WellCrank = TEXT("/Game/Megascans/3D_Assets/OldWellCrank/SM_OldWellCrank");
	const TCHAR* TownSign = TEXT("/Game/Meshes/Townsign/SM_Townsign");
	const TCHAR* Wheelbarrow = TEXT("/Game/Megascans/3D_Assets/WoodenWheelbarrow/SM_WoodenWheelbarrow");
	const TCHAR* Bell1 = TEXT("/Game/CustomAssets/Bells_01/SM_Bell_01_N1");
	const TCHAR* Bell2 = TEXT("/Game/CustomAssets/Bells_02/SM_Bells_02_N1");
	const TCHAR* Bell3 = TEXT("/Game/CustomAssets/Bells_03/SM_Bell_03_N1");
	const TCHAR* Chains = TEXT("/Game/MS/3D/Pile_Of_Chains_uc1ufamhx/SM_Pile_Of_Chains_uc1ufamhx_01_N1");
	const TCHAR* ChainsMS = TEXT("/Game/Megascans/3D_Assets/PileOfChains/SM_PileOfChains");
	const TCHAR* Skull = TEXT("/Game/MS/3D/Skull_wk5iect/SM_Skull_wk5iect_00_N1");
	const TCHAR* FogCard = TEXT("/Game/CustomAssets/FX/FogCards/SM_FogCard_01_N1");

	// Additional verified Megascans & Gothic props for rich environmental storytelling
	const TCHAR* ExternalCol1 = TEXT("/Game/MS/3D/Medieval_Church_Ruin_Column_01_xjsofces/SM_Medieval_Church_Ruin_External_Column_01_xjsofces_N1");
	const TCHAR* ExternalCol2 = TEXT("/Game/MS/3D/Medieval_Church_Ruin_Column_02_xjtrfc1s/SM_Medieval_Church_Ruin_External_Column_02_xjtrfc1s_N1");
	const TCHAR* WallTrimKit = TEXT("/Game/MS/3D/Modular_Stone_Wall_Trim_Kit_yh5fadtiy/SM_Stone_Wall_Trim_Kit_yh5fadtiy_Aset_historical_medieval_M_yh5fadtiy_04_N1");
	const TCHAR* RubblePile1 = TEXT("/Game/MS/3D/Concrete_Rubble_Pile_ujriaadga/SM_Concrete_Rubble_Pile_ujriaadga_01_N1");
	const TCHAR* RubblePile2 = TEXT("/Game/MS/3D/Concrete_Rubble_Pile_ujriaadga/SM_Concrete_Rubble_Pile_ujriaadga_02_N1");
	const TCHAR* RubblePile3 = TEXT("/Game/MS/3D/Concrete_Rubble_Pile_ujriaadga/SM_Concrete_Rubble_Pile_ujriaadga_03_N1");
	const TCHAR* HangChain0 = TEXT("/Game/MS/3D/Rusty_Hanging_Chain_wcwsfgudw/SM_Rusty_Hanging_Chain_wcwsfgudw_00_N1");
	const TCHAR* HangChain1 = TEXT("/Game/MS/3D/Rusty_Hanging_Chain_wcwsfgudw/SM_Rusty_Hanging_Chain_wcwsfhodw_01_N1");
	const TCHAR* HangChain2 = TEXT("/Game/MS/3D/Rusty_Hanging_Chain_wcwsfgudw/SM_Rusty_Hanging_Chain_wcwsfhzdw_02_N1");
	const TCHAR* HangChain3 = TEXT("/Game/MS/3D/Rusty_Hanging_Chain_wcwsfgudw/SM_Rusty_Hanging_Chain_wcwsfihdw_03_N1");
	const TCHAR* Candles1 = TEXT("/Game/CustomAssets/Candles/SM_Candles_01_N1");
	const TCHAR* Candles2 = TEXT("/Game/CustomAssets/Candles/SM_Candles_02_N1");
	const TCHAR* Candles3 = TEXT("/Game/CustomAssets/Candles/SM_Candles_03_N1");
	const TCHAR* ClayVase = TEXT("/Game/MS/3D/Clay_Vase_uddhbemhw/SM_Clay_Vase_uddhbemhw_01_N1");
	const TCHAR* AnvilC = TEXT("/Game/Megascans/3D_Assets/BlacksmithAnvilC/SM_BlacksmithAnvilC");
	const TCHAR* AnvilE = TEXT("/Game/Megascans/3D_Assets/BlacksmithAnvilE/SM_BlacksmithAnvilE");
	const TCHAR* Hammer = TEXT("/Game/Megascans/3D_Assets/BlacksmithHammer/SM_BlacksmithHammer");
	const TCHAR* Tongs = TEXT("/Game/Megascans/3D_Assets/BlacksmithTongs/SM_BlacksmithTongs");
	const TCHAR* Bellows = TEXT("/Game/Megascans/3D_Assets/OldBellows/SM_OldBellows");
	const TCHAR* MetalPotA = TEXT("/Game/Megascans/3D_Assets/OldMetalPotA/SM_OldMetalPotA");
	const TCHAR* MetalPotB = TEXT("/Game/Megascans/3D_Assets/OldMetalPotB/SM_OldMetalPotB");
	const TCHAR* WoodTable = TEXT("/Game/Megascans/3D_Assets/OldWoodenTable/SM_OldWoodenTable");
	const TCHAR* WoodBench = TEXT("/Game/Megascans/3D_Assets/OldWoodenBench/SM_OldWoodenBench");
	const TCHAR* WoodTrough = TEXT("/Game/Megascans/3D_Assets/OldWoodenTrough/SM_OldWoodenTrough");
	const TCHAR* BucketA = TEXT("/Game/Megascans/3D_Assets/OldWoodenBucketA/SM_OldWoodenBucketA");
	const TCHAR* BucketB = TEXT("/Game/Megascans/3D_Assets/OldWoodenBucketB/SM_OldWoodenBucketB");
	const TCHAR* BarrelStand = TEXT("/Game/Megascans/3D_Assets/BarrelOnStand/SM_BarrelOnStand");
	const TCHAR* BarrelB = TEXT("/Game/Megascans/3D_Assets/WoodenBarrelB/SM_WoodenBarrelB");
	const TCHAR* BarrelC = TEXT("/Game/Megascans/3D_Assets/WoodenBarrelC/SM_WoodenBarrelC");
	const TCHAR* WoodBox = TEXT("/Game/Megascans/3D_Assets/WoodenBox/SM_WoodenBox");
	const TCHAR* AmmoCrate = TEXT("/Game/Megascans/3D_Assets/WoodenAmmoCrate/SM_WoodenAmmoCrate");
	const TCHAR* JuteJug = TEXT("/Game/Megascans/3D_Assets/JuteJug/SM_JuteJug");
	const TCHAR* Stakes = TEXT("/Game/Megascans/3D_Assets/StakesAndWedges/SM_StakesAndWedges_00");
	const TCHAR* WoodBoards = TEXT("/Game/CustomAssets/Corridor/SM_WoodenBoards_02_N1");
	const TCHAR* BranchFence = TEXT("/Game/Meshes/Fences/Fence_H_Branch_01/SM_Fence_H_Branch_01");
	const TCHAR* GraveA01 = TEXT("/Game/Megascans/3D_Assets/GraveA/SM_GraveA_01");
	const TCHAR* WoodBowls = TEXT("/Game/Megascans/3D_Assets/WoodenBowls/SM_WoodenBowls_00");

	const TCHAR* MossyStones[] = {
		TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/SM_MossyStonesPack_00"),
		TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/SM_MossyStonesPack_01"),
		TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/SM_MossyStonesPack_02"),
		TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/SM_MossyStonesPack_03"),
	};
	const TCHAR* MossClusters[] = {
		TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_00"),
		TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_01"),
		TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_02"),
		TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_04"),
		TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_05"),
		TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_06"),
		TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_07"),
		TEXT("/Game/Megascans/3D_Assets/IcelandicMossClusters/SM_IcelandicMossClusters_08"),
	};

	// Expanded storytelling props from verified Content/ Megascans library
	const TCHAR* BoneLeg = TEXT("/Game/MS/3D/Animal_Leg_Bone_vebhfbraa/SM_Animal_Leg_Bone_vebhfbraa_01_N1");
	const TCHAR* SwordProp = TEXT("/Game/Megascans/3D_Assets/Sword/SM_Sword");
	const TCHAR* AxeProp = TEXT("/Game/Megascans/3D_Assets/Axe/SM_Axe");
	const TCHAR* OldHammer = TEXT("/Game/Megascans/3D_Assets/OldHammer/SM_OldHammer");
	const TCHAR* OldShovel = TEXT("/Game/Megascans/3D_Assets/OldShovel/SM_OldShovel");
	const TCHAR* OldChest = TEXT("/Game/Megascans/3D_Assets/OldWoodenChest/SM_OldWoodenChest");
	const TCHAR* WheelA = TEXT("/Game/Megascans/3D_Assets/WoodenWheelA/SM_WoodenWheelA");
	const TCHAR* WheelB = TEXT("/Game/Megascans/3D_Assets/WoodenWheelB/SM_WoodenWheelB");
	const TCHAR* Pulley = TEXT("/Game/Megascans/3D_Assets/OldRustyPulley/SM_OldRustyPulley");
	const TCHAR* WoodContainer = TEXT("/Game/Megascans/3D_Assets/WoodenContainer/SM_WoodenContainer");
	const TCHAR* ClayVase2 = TEXT("/Game/MS/3D/Clay_Vase_uddlffshw/SM_Clay_Vase_uddlffshw_01_N1");
	const TCHAR* Bowl3 = TEXT("/Game/Megascans/3D_Assets/WoodenBowls/SM_WoodenBowls_03");
	const TCHAR* Bowl4 = TEXT("/Game/Megascans/3D_Assets/WoodenBowls/SM_WoodenBowls_04");
	const TCHAR* WoodBoards3 = TEXT("/Game/CustomAssets/Corridor/SM_WoodenBoards_03_N1");
	const TCHAR* FloorSlabStone = TEXT("/Game/MS/3D/Medieval_ChurchRuin_Floor_Slab_Stone_xjvkfbega/SM_Medieval_Floor_Slab_Stone_xjvkfbega_01_N1");
	const TCHAR* StoneStairRough = TEXT("/Game/MS/3D/Medieval_Churchruin_Stair_Stone_Rough_02_xjvkdfp/SM_Medieval_Stair_Songle_Stone_Rough_02_xjvkdfp_01_N1");
	const TCHAR* BrickBase1 = TEXT("/Game/MS/3D/Modular_Brick_Ruins_Base_Kit_xjotbfniy/SM_Modular_Brick_Ruins_Base_Kit_M_xjotbfniy_01_N1");
	const TCHAR* BrickBase3 = TEXT("/Game/MS/3D/Modular_Brick_Ruins_Base_Kit_xjotbfniy/SM_Modular_Brick_Ruins_Base_Kit_M_xjotbfniy_03_N1");
	const TCHAR* BrickWin1 = TEXT("/Game/MS/3D/Modular_Brick_Ruins_Window_Kit_xjotbgviy/SM_Modular_Brick_Ruins_Window_Kit_xjotbgviy_01_N1");
	const TCHAR* BrickWin2 = TEXT("/Game/MS/3D/Modular_Brick_Ruins_Window_Kit_xjotbgviy/SM_Modular_Brick_Ruins_Window_Kit_xjotbgviy_02_N1");
	const TCHAR* CellGate = TEXT("/Game/CustomAssets/Corridor/SM_LargeCell_Gate_Def_01_N1");
	const TCHAR* BridgeCenter = TEXT("/Game/CustomAssets/Bridge/SM_BridgeColumn_CenterPiece_01_N1");
	const TCHAR* BridgeTop = TEXT("/Game/CustomAssets/Bridge/SM_BridgeColumn_TopSection_01_N1");
	const TCHAR* StoneWallMS = TEXT("/Game/Megascans/3D_Assets/StoneWall/SM_StoneWall");
	const TCHAR* Chain1 = TEXT("/Game/Meshes/Chain/SM_Chain_01");
	const TCHAR* Chain3 = TEXT("/Game/Meshes/Chain/SM_Chain_03");
	const TCHAR* HangChain4 = TEXT("/Game/MS/3D/Rusty_Hanging_Chain_wcwsfgudw/SM_Rusty_Hanging_Chain_wcwsfitdw_04_N1");
	const TCHAR* HangChain5 = TEXT("/Game/MS/3D/Rusty_Hanging_Chain_wcwsfgudw/SM_Rusty_Hanging_Chain_wcwsfjbdw_05_N1");
	const TCHAR* RockPlates = TEXT("/Game/MS/3D/Icelandic_Rock_Plates_skxfS/SM_Icelandic_Rock_Plates_skxfS_N1");
	const TCHAR* GraniteAsm = TEXT("/Game/Megascans/3D_Assets/GraniteRockAssembly/SM_GraniteRockAssembly");
	const TCHAR* RockyPath = TEXT("/Game/MS/3D/Rocky_Forest_Path_vefhef2ga/SM_Rocky_Forest_Path_vefhef2ga_00_N1");
	const TCHAR* DeadBranches[] = {
		TEXT("/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_00"),
		TEXT("/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_01"),
		TEXT("/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_02"),
		TEXT("/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_03"),
		TEXT("/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_04"),
		TEXT("/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_05"),
		TEXT("/Game/Megascans/3D_Assets/WoodBranchA/SM_WoodBranchA"),
		TEXT("/Game/Megascans/3D_Assets/WoodBranchB/SM_WoodBranchB"),
	};

	auto PlantBlade = [&](const TCHAR* MeshPath, double PX, double PY, float Yaw, float Tilt = 76.0f, float Sc = 1.25f)
	{
		// SM_Sword/SM_Axe long axis is Y (103cm) -> roll around X so blade stands planted upright in earth!
		S.Add(MeshPath, FTransform(FRotator(0.0f, Yaw, Tilt), FVector(PX, PY, SampleHeight(PX, PY) + 12.0), FVector(Sc)), false, true, 0, 16000, 0.0);
	};

	const TCHAR* VfxFlameVent = TEXT("/Game/Ashbound/VFX/NS_FlameVent.NS_FlameVent");
	const TCHAR* VfxAshEmbers = TEXT("/Game/Ashbound/VFX/NS_AshEmbers.NS_AshEmbers");
	// Use softened NS_AshEmbers instead of NS_AmbientAsh (DefaultSpriteMaterial emitted opaque white diagonal ovals!).
	const TCHAR* VfxAmbientAsh = TEXT("/Game/Ashbound/VFX/NS_AshEmbers.NS_AshEmbers");
	TArray<FVector> FlameVentLocations;

	const TCHAR* Cliffs[] = {
		TEXT("/Game/MS/3D/Huge_Nordic_Coastal_Cliff_venrdcgga/Smart/SM_venrdcgga_RM_N1"),
		TEXT("/Game/MS/3D/Massive_Nordic_Coastal_Cliff_vdssailfa/Smart/SM_vdssailfa_RM_N1"),
		TEXT("/Game/MS/3D/Quarry_Cliff_ubhubhyda/Smart/SM_ubhubhyda_Smart_N1"),
		TEXT("/Game/MS/3D/Quarry_Cliff_ubhvccfda/Smart/SM_ubhvccfda_Smart_00_N1"),
		TEXT("/Game/MS/3D/Quarry_Cliff_ubjuddqda/Smart/SM_ubjuddqda_Smart_00_N1"),
	};
	const TCHAR* Boulders[] = {
		TEXT("/Game/Megascans/3D_Assets/IcelandicBoulder/SM_IcelandicBoulder"),
		TEXT("/Game/Megascans/3D_Assets/MossyRock/SM_MossyRock"),
		TEXT("/Game/Megascans/3D_Assets/MossyRocksA/SM_MossyRocksA"),
		TEXT("/Game/Megascans/3D_Assets/MossyRocksB/SM_MossyRocksB"),
		TEXT("/Game/Megascans/3D_Assets/IcelandicMossyRocks/SM_IcelandicMossyRocks"),
		TEXT("/Game/MS/3D/Icelandic_Rock_Assembly_tdbmcflda/SM_Icelandic_Rock_Assembly_tdbmcflda_N1"),
		TEXT("/Game/MS/3D/Nordic_Beach_Rock_Formation_vfgkajyga/Smart/SM_vfgkajyga_Smart_N1"),
	};
	const TCHAR* Embankments[] = {
		TEXT("/Game/Megascans/3D_Assets/MossyEmbankmentA/SM_MossyEmbankmentA_00"),
		TEXT("/Game/Megascans/3D_Assets/MossyEmbankmentC/SM_MossyEmbankmentC"),
		TEXT("/Game/Megascans/3D_Assets/MossyEmbankmentD/SM_MossyEmbankmentD"),
		TEXT("/Game/Megascans/3D_Assets/MossyEmbankmentE/SM_MossyEmbankmentE"),
	};
	const TCHAR* DeadTrees[] = {
		TEXT("/Game/MS/3D/Dead_Tree_qlEtl/SM_Dead_Tree_qlEtl_01_N1"),
		TEXT("/Game/MS/3D/Dead_Tree_rlthg/SM_Dead_Tree_rlthg_01_N1"),
	};
	const TCHAR* Deadwood[] = {
		TEXT("/Game/Megascans/3D_Assets/FallenFirTree/SM_FallenFirTree"),
		TEXT("/Game/Megascans/3D_Assets/FallenTreeAssembly/SM_FallenTreeAssembly"),
		TEXT("/Game/Megascans/3D_Assets/MossyLog/SM_MossyLog"),
		TEXT("/Game/Megascans/3D_Assets/BrokenPineStump/SM_BrokenPineStump"),
		TEXT("/Game/Megascans/3D_Assets/BrokenTreeStump/SM_BrokenTreeStump"),
		TEXT("/Game/Megascans/3D_Assets/FirTreeStump/SM_FirTreeStump"),
		TEXT("/Game/Megascans/3D_Assets/LichenStump/SM_LichenStump"),
		TEXT("/Game/Megascans/3D_Assets/OldStump/SM_OldStump"),
		TEXT("/Game/Megascans/3D_Assets/ForestRootsA/SM_ForestRootsA"),
	};
	const TCHAR* Grass[] = {
		TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_01_N1"),
		TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_02_N1"),
		TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_03_N1"),
		TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_04_N1"),
		TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_05_N1"),
		TEXT("/Game/Megascans/3D_Plants/DryPlantSetA/SM_DryPlantSet_V1"),
		TEXT("/Game/Megascans/3D_Plants/DryPlantSetA/SM_DryPlantSet_V2"),
		TEXT("/Game/Megascans/3D_Plants/DryPlantSetA/SM_DryPlantSet_V3"),
		TEXT("/Game/Megascans/3D_Plants/DryPlantSetA/SM_DryPlantSet_V6"),
		TEXT("/Game/Megascans/3D_Plants/DryPlantSetA/SM_DryPlantSet_V7"),
		TEXT("/Game/Megascans/3D_Plants/DryPlantSetA/SM_DryPlantSet_V9"),
		TEXT("/Game/Megascans/3D_Plants/DeadHerbWeed/SM_DeadHerbWeed"),
	};
	const TCHAR* Ferns[] = {
		TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_00"),
		TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_01"),
		TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_02"),
		TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_03"),
		TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_04"),
		TEXT("/Game/Megascans/3D_Plants/GroundCoverA/SM_GroundCover_02"),
		TEXT("/Game/Megascans/3D_Plants/GroundCoverA/SM_GroundCover_03"),
		TEXT("/Game/Megascans/3D_Plants/GroundCoverA/SM_GroundCover_04"),
		TEXT("/Game/Megascans/3D_Plants/GroundCoverA/SM_GroundCover_06"),
		TEXT("/Game/Megascans/3D_Plants/GroundCoverA/SM_GroundCover_08"),
		TEXT("/Game/Megascans/3D_Plants/MattedPratia/SM_MattedPratia_00"),
		TEXT("/Game/Megascans/3D_Plants/MattedPratia/SM_MattedPratia_01"),
		TEXT("/Game/Megascans/3D_Plants/MattedPratia/SM_MattedPratia_02"),
		TEXT("/Game/Megascans/3D_Plants/MattedPratia/SM_MattedPratia_04"),
		TEXT("/Game/Megascans/3D_Plants/MattedPratia/SM_MattedPratia_06"),
	};
	const TCHAR* Bushes[] = {
		TEXT("/Game/Megascans/3D_Plants/DeadBroomBush/SM_DeadBroomBush_V1"),
		TEXT("/Game/Megascans/3D_Plants/DeadBroomBush/SM_DeadBroomBush_V2"),
		TEXT("/Game/Megascans/3D_Plants/DeadBroomBush/SM_DeadBroomBush_V3"),
		TEXT("/Game/Megascans/3D_Plants/DeadBroomBush/SM_DeadBroomBush_V5"),
	};
	const TCHAR* Ivy[] = {
		TEXT("/Game/Megascans/3D_Plants/EnglishIvy/SM_EnglishIvy_00"),
		TEXT("/Game/Megascans/3D_Plants/EnglishIvy/SM_EnglishIvy_02"),
		TEXT("/Game/Megascans/3D_Plants/EnglishIvy/SM_EnglishIvy_03"),
		TEXT("/Game/Megascans/3D_Plants/EnglishIvy/SM_EnglishIvy_04"),
		TEXT("/Game/Megascans/3D_Plants/EnglishIvy/SM_EnglishIvy_06"),
		TEXT("/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_00"),
		TEXT("/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_02"),
		TEXT("/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_03"),
		TEXT("/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_06"),
	};

	// Deep warm amber/ember lighting across every region (zero cool lavender/mint white pools!)
	const FLinearColor WarmLantern(1.0f, 0.50f, 0.16f);
	const FLinearColor GroveMist(0.90f, 0.70f, 0.26f);
	const FLinearColor FoundryFire(1.0f, 0.28f, 0.05f);
	const FLinearColor CitadelGold(1.0f, 0.64f, 0.20f);

	// 2. ASH REFUGE (Spawn Medieval Village — REAL complete timber-framed Avonmere houses!)
	const FVector2D Ref = Sites[0].Pos;
	BuildMedievalCottage(S, Ref.X - 1450, Ref.Y - 1450,  32.0f);
	BuildMedievalCottage(S, Ref.X + 1250, Ref.Y - 1650, -32.0f);
	BuildMedievalCottage(S, Ref.X - 1950, Ref.Y +  750,  82.0f);
	BuildMedievalCottage(S, Ref.X + 1950, Ref.Y +  450, -98.0f);

	// Village well + blacksmith forge + signpost (forge shifted left/west out of spawn camera boom cone!)
	S.AddOnTerrain(WellCrank, Ref.X + 180, Ref.Y - 120, 25.0f, FVector(1.25f), true, true, 0, 0, 10.0);
	S.AddOnTerrain(BucketA, Ref.X + 275, Ref.Y - 175, 18.0f, FVector(1.05f), false, true, 0, 14000, 2.0);
	S.AddOnTerrain(BucketB, Ref.X + 110, Ref.Y - 220, -32.0f, FVector(1.0f), false, true, 0, 14000, 2.0);
	S.AddOnTerrain(TownSign, Ref.X + 620, Ref.Y + 560, 40.0f, FVector(1.2f), true, true, 0, 0, 8.0);
	auto GetMeshHeight = [&](const TCHAR* MeshPath, double ScaleZ) -> double
	{
		if (UStaticMesh* M = S.LoadMesh(MeshPath))
		{
			const FBox B = M->GetBoundingBox();
			if (B.IsValid)
			{
				return (B.Max.Z - B.Min.Z) * ScaleZ;
			}
		}
		return 75.0;
	};
	const double RefugeAnvilH = GetMeshHeight(AnvilA, 1.1) - 4.0;
	const double RefugeTableH = GetMeshHeight(WoodTable, 1.08) - 4.0;
	const double FoundryAnvilH = GetMeshHeight(AnvilA, 1.4) - 6.0;
	const double RefugeForgeH = GetMeshHeight(Furnace, 1.1) - 10.0;
	const double FoundryFurnaceH = GetMeshHeight(Furnace, 1.85) - 28.0;
	const double CampFurnaceH = GetMeshHeight(Furnace, 0.68) - 12.0;

	// Relocated blacksmith forge cluster (clearly framed off to the left, zero camera clip on spawn!)
	const double ForgeX = Ref.X - 960.0;
	const double ForgeY = Ref.Y - 20.0;
	S.AddOnTerrain(Furnace, ForgeX, ForgeY, 20.0f, FVector(1.1f), true, true, 0, 0, 10.0);
	FlameVentLocations.Add(FVector(ForgeX, ForgeY, SampleHeight(ForgeX, ForgeY) + RefugeForgeH * 0.42));
	S.AddOnTerrain(AnvilA, ForgeX + 175.0, ForgeY + 135.0, 12.0f, FVector(1.1f), true, true, 0, 0, 4.0);
	S.AddOnTerrain(Hammer, ForgeX + 185.0, ForgeY + 150.0, 48.0f, FVector(1.15f), false, false, 0, 12000, -RefugeAnvilH);
	S.AddOnTerrain(Tongs, ForgeX + 150.0, ForgeY + 125.0, -25.0f, FVector(1.1f), false, false, 0, 12000, -RefugeAnvilH);
	S.AddOnTerrain(Bellows, ForgeX - 155.0, ForgeY + 95.0, 120.0f, FVector(1.15f), true, true, 0, 16000, 4.0);
	S.AddOnTerrain(WoodTrough, ForgeX + 260.0, ForgeY - 85.0, 15.0f, FVector(1.05f), true, true, 0, 16000, 4.0);
	S.AddOnTerrain(BucketA, ForgeX + 310.0, ForgeY - 12.0, 55.0f, FVector(1.0f), false, true, 0, 14000, 2.0);
	S.AddOnTerrain(WoodBox, ForgeX - 140.0, ForgeY - 160.0, 10.0f, FVector(1.0f), true, true, 0, 16000, 11.0);
	S.AddLanternLight(ForgeX + 45.0, ForgeY + 25.0, 88.0, FoundryFire, 1450.0f, 820.0f);

	// Village tavern/market life props (kept clear of SpawnPos ±260cm & camera boom, deeply seated in earth!)
	S.AddOnTerrain(WoodTable, Ref.X + 760.0, Ref.Y - 260.0, -35.0f, FVector(1.08f), true, true, 0, 16000, 8.0);
	S.AddOnTerrain(WoodBench, Ref.X + 685.0, Ref.Y - 340.0, -35.0f, FVector(1.05f), true, true, 0, 16000, 8.0);
	S.AddOnTerrain(JuteJug, Ref.X + 780.0, Ref.Y - 245.0, 22.0f, FVector(1.05f), false, true, 0, 14000, -RefugeTableH);
	S.AddOnTerrain(WoodBowls, Ref.X + 735.0, Ref.Y - 275.0, 65.0f, FVector(1.1f), false, false, 0, 12000, -RefugeTableH);
	S.AddOnTerrain(Candles1, Ref.X + 755.0, Ref.Y - 265.0, 12.0f, FVector(1.15f), false, false, 0, 12000, -RefugeTableH);
	S.AddOnTerrain(BarrelStand, Ref.X + 940.0, Ref.Y - 460.0, -52.0f, FVector(1.08f), true, true, 0, 16000, 11.0);
	S.AddOnTerrain(WoodBox, Ref.X + 860.0, Ref.Y - 580.0, 18.0f, FVector(1.05f), true, true, 0, 16000, 11.0);
	S.AddOnTerrain(BarrelC, Ref.X + 1020.0, Ref.Y - 390.0, 40.0f, FVector(1.05f), true, true, 0, 16000, 14.0);
	S.AddOnTerrain(Wheelbarrow, Ref.X + 820.0, Ref.Y - 760.0, -35.0f, FVector(1.0f), true, true, 0, 18000, 9.0);
	S.AddOnTerrain(Candles2, Ref.X + 520.0, Ref.Y + 480.0, 25.0f, FVector(1.3f), false, false, 0, 14000, 2.0);
	S.AddOnTerrain(Candles3, Ref.X + 360.0, Ref.Y + 380.0, -15.0f, FVector(1.25f), false, false, 0, 14000, 2.0);

	// Hero weathered stone gateway at Ash Refuge exit road (replaces flat boxy ArchGothic slab!)
	AddArchWayWithTop(S, Ref.X + 1850, Ref.Y + 1850, -45.0f, 1.45f, 38.0);
	S.AddOnTerrain(ExternalCol1, Ref.X + 1500, Ref.Y + 2190, -45.0f, FVector(1.35f, 1.35f, 1.55f), true, true, 0, 0, 26.0);
	S.AddOnTerrain(ExternalCol2, Ref.X + 2190, Ref.Y + 1500, -45.0f, FVector(1.35f, 1.35f, 1.55f), true, true, 0, 0, 26.0);
	S.AddOnTerrain(FloorSlabStone, Ref.X + 1780, Ref.Y + 1780, -45.0f, FVector(1.5f, 1.4f, 0.7f), false, false, 0, 18000, 18.0, true);
	S.AddOnTerrain(FloorSlabStone, Ref.X + 1510, Ref.Y + 1510, -42.0f, FVector(1.35f, 1.3f, 0.7f), false, false, 0, 18000, 18.0, true);
	BuildLanternPost(S, Ref.X + 1500, Ref.Y + 2100, WarmLantern, 1500.0f, 920.0f);
	BuildLanternPost(S, Ref.X + 2150, Ref.Y + 1550, WarmLantern, 1500.0f, 920.0f);

	// Rich Ash Refuge village storytelling items (wagon wheels, chests, containers, tools, cobbles, bowls, bone/graveyard tools)
	S.AddOnTerrain(Pulley, Ref.X + 265, Ref.Y - 145, 25.0f, FVector(1.05f), false, true, 0, 14000, 2.0);
	S.AddOnTerrain(WheelA, Ref.X - 680, Ref.Y - 460, 22.0f, FVector(1.05f), true, true, 0, 16000, 6.0);
	S.AddOnTerrain(WheelB, Ref.X + 1140, Ref.Y - 580, -64.0f, FVector(1.05f), true, true, 0, 16000, 6.0);
	S.AddOnTerrain(WoodContainer, Ref.X - 820, Ref.Y - 490, 35.0f, FVector(1.08f), true, true, 0, 16000, 8.0);
	S.AddOnTerrain(OldChest, Ref.X + 1090, Ref.Y - 820, -28.0f, FVector(1.12f), true, true, 0, 16000, 5.0);
	S.AddOnTerrain(ClayVase2, Ref.X + 795, Ref.Y - 300, 18.0f, FVector(1.2f), false, true, 0, 14000, 4.0);
	S.AddOnTerrain(Bowl3, Ref.X + 720, Ref.Y - 245, 42.0f, FVector(1.1f), false, false, 0, 12000, -RefugeTableH);
	S.AddOnTerrain(Bowl4, Ref.X + 765, Ref.Y - 290, -35.0f, FVector(1.1f), false, false, 0, 12000, -RefugeTableH);
	S.AddOnTerrain(WoodBoards3, Ref.X - 1180, Ref.Y + 260, 18.0f, FVector(1.15f), false, true, 0, 16000, 5.0);
	S.AddOnTerrain(OldHammer, ForgeX + 205.0, ForgeY + 118.0, 22.0f, FVector(1.15f), false, false, 0, 12000, -RefugeAnvilH);
	S.AddOnTerrain(OldShovel, Ref.X - 1540.0, Ref.Y - 480.0, 68.0f, FVector(1.15f), false, true, 0, 14000, 3.0);
	S.AddOnTerrain(StoneWallMS, Ref.X - 960.0, Ref.Y + 980.0, 45.0f, FVector(1.45f), true, true, 0, 22000, 18.0);
	S.AddOnTerrain(RockyPath, Ref.X + 940.0, Ref.Y + 920.0, -45.0f, FVector(1.5f, 1.5f, 0.8f), false, false, 0, 18000, 16.0, true);
	for (int32 I = 0; I < 6; ++I)
	{
		const double PX = Ref.X + 120.0 + I * 220.0;
		const double PY = Ref.Y + 100.0 + I * 210.0;
		S.AddOnTerrain(FloorSlabStone, PX, PY, -45.0f + Rng.FRandRange(-10, 10), FVector(1.25f, 1.15f, 0.65f), false, false, 0, 18000, 16.0, true);
	}
	for (int32 I = 0; I < 14; ++I)
	{
		const double Ang = (I / 14.0) * 2.0 * PI;
		const double R = 520.0 + (I % 3) * 340.0;
		const double DX = Ref.X + FMath::Cos(Ang) * R;
		const double DY = Ref.Y + FMath::Sin(Ang) * R;
		S.AddOnTerrain(DeadBranches[I % UE_ARRAY_COUNT(DeadBranches)], DX, DY, Rng.FRandRange(0, 360), FVector(Rng.FRandRange(0.85f, 1.35f)), false, false, 4500, 11000, 4.0, true);
		S.AddOnTerrain(Grass[I % UE_ARRAY_COUNT(Grass)], DX + 80.0, DY - 60.0, Rng.FRandRange(0, 360), FVector(Rng.FRandRange(1.2f, 2.1f)), false, false, 5000, 12000, 7.0, true);
	}

	// Perimeter low mossy village stone walls, wooden branch fences & expanded graveyard
	for (int32 I = 0; I < 14; ++I)
	{
		const float Ang = (I / 14.0f) * 2.0f * PI;
		// Keep NE road exit and NW forest path wide open!
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) - 42.0f) < 32.0f) { continue; }
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) - 115.0f) < 28.0f) { continue; }
		const double WX = Ref.X + FMath::Cos(Ang) * 2350.0;
		const double WY = Ref.Y + FMath::Sin(Ang) * 2350.0;
		S.AddOnTerrain(MossyWall, WX, WY, FMath::RadiansToDegrees(Ang) + 90.0f, FVector(2.0f, 1.8f, 1.8f), true, true, 0, 0, 22.0);
	}
	for (int32 I = 0; I < 5; ++I)
	{
		S.AddOnTerrain(BranchFence, Ref.X - 1960.0 + I * 195.0, Ref.Y - 940.0 + (I % 2) * 35.0, 12.0f, FVector(1.05f), true, true, 0, 18000, 10.0);
	}
	for (int32 I = 0; I < 8; ++I)
	{
		const TCHAR* GM = (I % 3 == 0) ? GraveA01 : ((I & 1) ? GraveA : GraveB);
		const double GX = Ref.X - 1920 + (I % 4) * 215.0;
		const double GY = Ref.Y - 700 + (I / 4) * 290.0;
		S.AddOnTerrain(GM, GX, GY, Rng.FRandRange(-20, 20), FVector(1.1f), true, true, 0, 18000, 13.0);
		AddStructureSkirt(S, GX, GY, 85.0, 3);
	}
	AddStructureSkirt(S, Ref.X + 180, Ref.Y - 120, 140.0, 6);
	S.AddOnTerrain(Candles2, Ref.X - 1650.0, Ref.Y - 560.0, 42.0f, FVector(1.3f), false, false, 0, 14000, 2.0);

	// 3. RUINED GATE (Crossroads — freestanding 360° Gothic arches & columns, skip 225° lantern so Grace_Crossroads stands solo!)
	const FVector2D Xr = Sites[1].Pos;
	for (int32 I = 0; I < 4; ++I)
	{
		const float A = (I * 90.0f + 45.0f);
		const double Rad = FMath::DegreesToRadians(A);
		S.AddOnTerrain(ArchGothic, Xr.X + FMath::Cos(Rad) * 1450.0, Xr.Y + FMath::Sin(Rad) * 1450.0, A + 90.0f, FVector(1.95f), true, true, 0, 0, 48.0);
		S.AddOnTerrain((I & 1) ? ExternalCol1 : ExternalCol2, Xr.X + FMath::Cos(Rad) * 1920.0, Xr.Y + FMath::Sin(Rad) * 1920.0, A, FVector(1.65f), true, true, 0, 0, 42.0);
		if (FMath::Abs(A - 225.0f) > 15.0f) // ZERO decorative lantern post beside Grace_Crossroads!
		{
			BuildLanternPost(S, Xr.X + FMath::Cos(Rad) * 1150.0, Xr.Y + FMath::Sin(Rad) * 1150.0, WarmLantern, 1350.0f, 1100.0f);
		}
	}
	S.AddOnTerrain(TownSign, Xr.X + 480, Xr.Y - 460, 135.0f, FVector(1.25f), true, true, 0, 0, 8.0);
	S.AddOnTerrain(StoneCoffin, Xr.X - 1100, Xr.Y + 950, 28.0f, FVector(1.25f), true, true, 0, 0, 12.0);
	S.AddOnTerrain(Candles2, Xr.X - 1010, Xr.Y + 890, 15.0f, FVector(1.4f), false, false, 0, 14000, 2.0);
	S.AddOnTerrain(Candles2, Xr.X - 1190, Xr.Y + 1015, -40.0f, FVector(1.35f), false, false, 0, 14000, 2.0);
	S.AddOnTerrain(RuinWall, Xr.X - 1750, Xr.Y - 900, 62.0f, FVector(1.8f), true, true, 0, 0, 24.0);
	S.AddOnTerrain(RubblePile1, Xr.X + 1280, Xr.Y - 1220, 35.0f, FVector(1.35f), true, true, 0, 22000, 14.0);
	S.AddOnTerrain(RubblePile2, Xr.X - 1340, Xr.Y - 1160, -52.0f, FVector(1.25f), true, true, 0, 22000, 14.0);
	for (int32 I = 0; I < 4; ++I)
	{
		const double Ang = FMath::DegreesToRadians(I * 90.0 + 18.0);
		S.AddOnTerrain(Stakes, Xr.X + FMath::Cos(Ang) * 1680.0, Xr.Y + FMath::Sin(Ang) * 1680.0, I * 90.0f + 18.0f, FVector(1.25f), true, true, 0, 20000, 12.0);
	}
	S.AddOnTerrain(WoodBoards, Xr.X + 1620, Xr.Y + 980, 65.0f, FVector(1.2f), false, true, 0, 18000, 6.0);

	// 4. HOLLOW GROVE (Vael — MaskedReaper Frost-Jade Sanctuary)
	const FVector2D Gr = Sites[2].Pos;
	for (int32 IX = -3; IX <= 3; ++IX)
	{
		for (int32 IY = -3; IY <= 3; ++IY)
		{
			if (IX * IX + IY * IY > 12) { continue; }
			S.AddOnTerrain(ShrineFloorB, Gr.X + IX * 430.0, Gr.Y + IY * 430.0, ((IX + IY * 2) & 3) * 90.0f, FVector(1.6f, 1.6f, 0.9f), true, false, 0, 26000, 16.0);
		}
	}
	for (int32 I = 0; I < 10; ++I)
	{
		const float Ang = (I / 10.0f) * 2.0f * PI;
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) - 315.0f) < 32.0f) { continue; } // Keep entrance (315°) open!
		const double PX = Gr.X + FMath::Cos(Ang) * 2150.0;
		const double PY = Gr.Y + FMath::Sin(Ang) * 2150.0;
		S.AddOnTerrain((I & 1) ? RomanCol : ArchGothic, PX, PY, FMath::RadiansToDegrees(Ang) + 90.0f, FVector((I & 1) ? 1.85f : 1.75f), true, true, 0, 0, 28.0);
		S.AddOnTerrain(Ivy[I % UE_ARRAY_COUNT(Ivy)], PX, PY, FMath::RadiansToDegrees(Ang), FVector(1.9f), false, false, 6000, 14000, 0.0);
		// Overgrown mossy stones & moss clusters around rim (combat center R < 1500 stays wide & clear!)
		S.AddOnTerrain(MossyStones[I % UE_ARRAY_COUNT(MossyStones)], Gr.X + FMath::Cos(Ang + 0.14f) * 1880.0, Gr.Y + FMath::Sin(Ang + 0.14f) * 1880.0, Rng.FRandRange(0, 360), FVector(1.45f), true, true, 0, 22000, 12.0);
		S.AddOnTerrain(MossClusters[I % UE_ARRAY_COUNT(MossClusters)], Gr.X + FMath::Cos(Ang - 0.12f) * 1760.0, Gr.Y + FMath::Sin(Ang - 0.12f) * 1760.0, Rng.FRandRange(0, 360), FVector(1.55f), false, false, 6000, 16000, 4.0);
		if ((I % 2) == 0)
		{
			BuildLanternPost(S, Gr.X + FMath::Cos(Ang) * 1650.0, Gr.Y + FMath::Sin(Ang) * 1650.0, GroveMist, 1550.0f, 1250.0f);
		}
	}
	// Fallen columns & rubble along outer Grove rim
	S.Add(RomanCol, FTransform(FRotator(84.0f, 28.0f, 12.0f), FVector(Gr.X - 1880.0, Gr.Y - 920.0, SampleHeight(Gr.X - 1880.0, Gr.Y - 920.0) + 18.0), FVector(1.55f)), true, true, 0, 24000, 35.0);
	S.AddOnTerrain(RubblePile1, Gr.X - 1780.0, Gr.Y - 820.0, 22.0f, FVector(1.3f), true, true, 0, 22000, 14.0);
	S.AddOnTerrain(RubblePile3, Gr.X + 1620.0, Gr.Y + 1480.0, -68.0f, FVector(1.25f), true, true, 0, 22000, 14.0);
	S.AddOnTerrain(ShrineStairs, Gr.X + 1650, Gr.Y - 1650, -45.0f, FVector(2.2f), true, true, 0, 0, 30.0);
	S.AddOnTerrain(Bell1, Gr.X - 1800, Gr.Y + 1800, 45.0f, FVector(1.65f), true, true, 0, 0, 10.0);
	S.AddOnTerrain(Bell3, Gr.X + 1280, Gr.Y + 1780, -25.0f, FVector(1.45f), true, true, 0, 0, 10.0);
	S.AddOnTerrain(Candles1, Gr.X + 1580, Gr.Y - 1460, 15.0f, FVector(1.4f), false, false, 0, 14000, 2.0);
	S.AddOnTerrain(ClayVase, Gr.X - 1540, Gr.Y + 1620, 38.0f, FVector(1.35f), false, true, 0, 16000, 4.0);

	// 5. CINDER FOUNDRY (Orun — SevarogBloodred Molten Bastion, walls deeply sunk 110cm!)
	const FVector2D Fn = Sites[3].Pos;
	for (int32 I = 0; I < 12; ++I)
	{
		const float Ang = (I / 12.0f) * 2.0f * PI;
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) - 135.0f) < 35.0f) { continue; } // Keep entrance bridge open!
		const double PX = Fn.X + FMath::Cos(Ang) * 2350.0;
		const double PY = Fn.Y + FMath::Sin(Ang) * 2350.0;
		S.AddOnTerrain((I % 3 == 0) ? CastleWall : ((I % 3 == 1) ? RuinWindow : RuinDoor), PX, PY, FMath::RadiansToDegrees(Ang) + 90.0f, FVector(2.0f, 1.8f, 2.15f), true, true, 0, 0, 110.0);
		if (I % 3 == 2)
		{
			const TCHAR* HC = (I % 2 == 0) ? HangChain0 : HangChain1;
			S.Add(HC, FTransform(FRotator(0.0f, FMath::RadiansToDegrees(Ang), 0.0f), FVector(PX * 0.96 + Fn.X * 0.04, PY * 0.96 + Fn.Y * 0.04, SampleHeight(PX, PY) + 210.0), FVector(1.45f)), false, true, 0, 18000, 0.0);
		}
	}
	for (int32 I = 0; I < 4; ++I)
	{
		const float Ang = I * 90.0f + 20.0f;
		const double R = FMath::DegreesToRadians(Ang);
		const double FX = Fn.X + FMath::Cos(R) * 1950.0;
		const double FY = Fn.Y + FMath::Sin(R) * 1950.0;
		S.AddOnTerrain(Furnace, FX, FY, Ang + 180.0f, FVector(1.85f), true, true, 0, 0, 28.0);
		S.AddOnTerrain(Chimney, FX, FY, Ang + 180.0f, FVector(1.85f), false, true, 0, 0, -240.0);
		FlameVentLocations.Add(FVector(FX, FY, SampleHeight(FX, FY) + FoundryFurnaceH * 0.42));
		S.AddLanternLight(FX, FY, 260.0, FoundryFire, 2600.0f, 1900.0f);
		S.AddOnTerrain((I & 1) ? ChainsMS : Chains, Fn.X + FMath::Cos(R) * 1380.0, Fn.Y + FMath::Sin(R) * 1380.0, Ang, FVector(1.5f), false, true, 0, 16000, 6.0);
		S.AddOnTerrain((I & 1) ? MetalPotA : MetalPotB, Fn.X + FMath::Cos(R + 0.25) * 1720.0, Fn.Y + FMath::Sin(R + 0.25) * 1720.0, Ang + 40.0f, FVector(1.25f), true, true, 0, 18000, 4.0);
	}
	S.AddOnTerrain(AnvilA, Fn.X + 950, Fn.Y - 820, 42.0f, FVector(1.4f), true, true, 0, 0, 6.0);
	S.AddOnTerrain(AnvilC, Fn.X - 1180, Fn.Y - 980, -24.0f, FVector(1.35f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(AnvilE, Fn.X + 1480, Fn.Y + 420, 68.0f, FVector(1.35f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(Hammer, Fn.X + 995, Fn.Y - 790, 28.0f, FVector(1.2f), false, false, 0, 14000, -FoundryAnvilH);
	S.AddOnTerrain(Tongs, Fn.X + 920, Fn.Y - 840, -18.0f, FVector(1.2f), false, false, 0, 14000, -FoundryAnvilH);
	S.AddOnTerrain(AmmoCrate, Fn.X - 1420, Fn.Y + 520, 32.0f, FVector(1.2f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(Stakes, Fn.X - 1580, Fn.Y + 1120, -40.0f, FVector(1.35f), true, true, 0, 18000, 12.0);
	S.AddOnTerrain(RubblePile1, Fn.X + 1650, Fn.Y - 1420, 18.0f, FVector(1.45f), true, true, 0, 22000, 16.0);
	S.AddOnTerrain(RubblePile3, Fn.X - 1650, Fn.Y - 1340, -75.0f, FVector(1.4f), true, true, 0, 22000, 16.0);
	S.AddOnTerrain(Skull, Fn.X - 650, Fn.Y + 720, 14.0f, FVector(2.1f), false, true, 0, 12000, 2.0);
	S.AddOnTerrain(StoneCoffin, Fn.X + 1280, Fn.Y + 950, -32.0f, FVector(1.4f), true, true, 0, 0, 10.0);
	// Ruined bridge entry from Crossroads into Foundry
	S.AddOnTerrain(ArchFlat, Fn.X - 2450, Fn.Y + 2150, -42.0f, FVector(1.25f), true, true, 0, 0, 45.0);
	S.AddOnTerrain(BridgeCol, Fn.X - 2100, Fn.Y + 2500, 45.0f, FVector(0.62f), true, true, 0, 0, 45.0);

	// 6. HOLLOW CITADEL (Ithren — SevarogChronos Towering Gothic Cathedral!)
	const FVector2D Ct = Sites[4].Pos;
	for (int32 IX = -3; IX <= 3; ++IX)
	{
		for (int32 IY = -3; IY <= 3; ++IY)
		{
			if (IX * IX + IY * IY > 13) { continue; }
			S.AddOnTerrain(ShrineFloorC, Ct.X + IX * 440.0, Ct.Y + IY * 440.0, ((IX + IY) & 3) * 90.0f, FVector(1.6f, 1.6f, 0.9f), true, false, 0, 28000, 16.0);
		}
	}
	// Towering cathedral nave silhouette (visible all the way from Ash Refuge spawn!)
	S.AddOnTerrain(CastleStairs, Ct.X - 1850, Ct.Y - 1950, 45.0f, FVector(2.4f), true, true, 0, 0, 30.0);
	S.AddOnTerrain(ArchGothic, Ct.X - 1350, Ct.Y - 1400, 45.0f, FVector(2.8f), true, true, 0, 0, 32.0);
	// Candle clusters flanking the grand stairway
	S.AddOnTerrain(Candles1, Ct.X - 1680, Ct.Y - 1560, 45.0f, FVector(1.55f), false, false, 0, 16000, 2.0);
	S.AddOnTerrain(Candles2, Ct.X - 1520, Ct.Y - 1720, -25.0f, FVector(1.5f), false, false, 0, 16000, 2.0);
	S.AddOnTerrain(Candles3, Ct.X - 1940, Ct.Y - 1780, 18.0f, FVector(1.45f), false, false, 0, 16000, 2.0);
	for (int32 I = 0; I < 10; ++I)
	{
		const float Ang = (I / 10.0f) * 2.0f * PI;
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) - 225.0f) < 38.0f) { continue; } // Keep grand stairway (225°) open!
		const double PX = Ct.X + FMath::Cos(Ang) * 2550.0;
		const double PY = Ct.Y + FMath::Sin(Ang) * 2550.0;
		const TCHAR* Piece = (I % 3 == 0) ? RuinDoor : ((I % 3 == 1) ? RuinWindow : RuinKit0);
		S.AddOnTerrain(Piece, PX, PY, FMath::RadiansToDegrees(Ang) + 90.0f, FVector(2.8f, 2.5f, 3.2f), true, true, 0, 0, 45.0);
		S.AddOnTerrain((I & 1) ? ExternalCol1 : ExternalCol2, Ct.X + FMath::Cos(Ang) * 2050.0, Ct.Y + FMath::Sin(Ang) * 2050.0, FMath::RadiansToDegrees(Ang), FVector(1.35f, 1.35f, 1.55f), true, true, 0, 0, 40.0);
		if (I % 2 == 0)
		{
			BuildLanternPost(S, Ct.X + FMath::Cos(Ang) * 1680.0, Ct.Y + FMath::Sin(Ang) * 1680.0, CitadelGold, 1650.0f, 1450.0f);
			S.AddOnTerrain(WallTrimKit, PX * 0.94 + Ct.X * 0.06, PY * 0.94 + Ct.Y * 0.06, FMath::RadiansToDegrees(Ang) + 90.0f, FVector(2.1f), true, true, 0, 26000, 18.0);
		}
		if (I % 3 == 1)
		{
			const TCHAR* HC = (I & 1) ? HangChain2 : HangChain3;
			S.Add(HC, FTransform(FRotator(0.0f, FMath::RadiansToDegrees(Ang), 0.0f), FVector(PX * 0.94 + Ct.X * 0.06, PY * 0.94 + Ct.Y * 0.06, SampleHeight(PX, PY) + 320.0), FVector(1.65f)), false, true, 0, 20000, 0.0);
		}
	}
	S.AddOnTerrain(Bell2, Ct.X + 1650, Ct.Y + 1750, -135.0f, FVector(2.6f), true, true, 0, 0, 12.0);
	S.AddOnTerrain(Bell3, Ct.X - 1420, Ct.Y + 1680, 35.0f, FVector(2.1f), true, true, 0, 0, 12.0);
	S.AddOnTerrain(StoneCoffin, Ct.X + 1450, Ct.Y - 1200, 15.0f, FVector(1.5f), true, true, 0, 0, 12.0);
	S.AddOnTerrain(Candles2, Ct.X + 1320, Ct.Y - 1120, 42.0f, FVector(1.5f), false, false, 0, 16000, 2.0);
	S.AddOnTerrain(Candles3, Ct.X + 1580, Ct.Y - 1290, -22.0f, FVector(1.45f), false, false, 0, 16000, 2.0);
	S.AddOnTerrain(RubblePile1, Ct.X + 1720, Ct.Y - 1650, 28.0f, FVector(1.45f), true, true, 0, 22000, 16.0);
	S.AddOnTerrain(RubblePile2, Ct.X - 1580, Ct.Y + 1420, -45.0f, FVector(1.4f), true, true, 0, 22000, 16.0);
	// Replaced flat-topped standalone SM_ArchWay_01_N1 with grand Gothic arch + flanking external columns!
	S.AddOnTerrain(ArchGothic, Ct.X + 1850, Ct.Y + 1850, -45.0f, FVector(2.2f), true, true, 0, 0, 42.0);
	S.AddOnTerrain(ExternalCol1, Ct.X + 1520, Ct.Y + 2160, -45.0f, FVector(1.4f, 1.4f, 1.65f), true, true, 0, 0, 35.0);
	S.AddOnTerrain(ExternalCol2, Ct.X + 2160, Ct.Y + 1520, -45.0f, FVector(1.4f, 1.4f, 1.65f), true, true, 0, 0, 35.0);

	// 6b. Campfires & Forge Braziers for all 8 Living Patrol Camps (batched into HISMs + queued for live NS_FlameVent!)
	auto AddCampfire = [&](double CX, double CY, FLinearColor LightCol, float Intensity, float Radius)
	{
		S.AddOnTerrain(Furnace, CX, CY, 35.0f, FVector(0.68f), true, true, 0, 22000, 12.0);
		FlameVentLocations.Add(FVector(CX, CY, SampleHeight(CX, CY) + CampFurnaceH * 0.42));
		S.AddOnTerrain(BarrelB, CX + 165.0, CY - 95.0, 18.0f, FVector(1.02f), true, true, 0, 18000, 10.0);
		S.AddOnTerrain(TEXT("/Game/Megascans/3D_Assets/MossyLog/SM_MossyLog"), CX - 180.0, CY + 135.0, -40.0f, FVector(0.85f), true, true, 0, 18000, 14.0);
		S.AddLanternLight(CX, CY, 130.0, LightCol, FMath::Clamp(Intensity, 1000.0f, 2200.0f), Radius);
	};
	AddCampfire(-6280.0, -5420.0, FoundryFire, 1800.0f, 1100.0f);  // Pilgrim's Crossing camp
	AddCampfire(-17580.0, 2660.0, GroveMist,   1600.0f, 1050.0f);  // Mossroot Forest outpost
	AddCampfire(6740.0,  -6220.0, FoundryFire, 2000.0f, 1250.0f);  // Foundry Approach forge brazier
	S.AddOnTerrain(Chains, 6460.0, -6540.0, 28.0f, FVector(1.35f), false, true, 0, 16000, 6.0);

	// Camp 7: Cinder Bridge Watch (9200, -8200)
	AddCampfire(9200.0, -8200.0, FoundryFire, 1950.0f, 1200.0f);
	S.AddOnTerrain(WoodBox, 9440.0, -8050.0, 24.0f, FVector(1.1f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(AmmoCrate, 9320.0, -8490.0, -18.0f, FVector(1.12f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(BarrelC, 8920.0, -8380.0, 40.0f, FVector(1.05f), true, true, 0, 18000, 10.0);
	S.AddOnTerrain(Stakes, 8850.0, -7920.0, 32.0f, FVector(1.25f), true, true, 0, 18000, 12.0);
	S.AddOnTerrain(Stakes, 9560.0, -8460.0, -145.0f, FVector(1.25f), true, true, 0, 18000, 12.0);

	// Camp 8: Ashford Ruins (-3200, -8400)
	AddCampfire(-3200.0, -8400.0, WarmLantern, 1750.0f, 1150.0f);
	S.AddOnTerrain(RuinWall, -3560.0, -8220.0, 52.0f, FVector(1.65f), true, true, 0, 24000, 24.0);
	S.AddOnTerrain(RubblePile1, -3420.0, -8580.0, -28.0f, FVector(1.25f), true, true, 0, 20000, 14.0);
	S.AddOnTerrain(WoodBox, -2960.0, -8240.0, 14.0f, FVector(1.08f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(BarrelC, -2880.0, -8520.0, 65.0f, FVector(1.05f), true, true, 0, 18000, 10.0);
	S.AddOnTerrain(Stakes, -2920.0, -8040.0, -35.0f, FVector(1.2f), true, true, 0, 18000, 12.0);
	S.AddOnTerrain(Candles2, -3340.0, -8180.0, 20.0f, FVector(1.3f), false, false, 0, 14000, 2.0);

	// 7. ROADSIDE LANDMARKS, ARCHES, LANTERNS, GRAVES & PAVING (every step feels hand-crafted!)
	const TArray<TArray<FVector2D>>& Roads = GetRoads();
	for (int32 RI = 0; RI < Roads.Num(); ++RI)
	{
		const TArray<FVector2D>& Poly = Roads[RI];
		for (int32 I = 0; I + 1 < Poly.Num(); ++I)
		{
			const FVector2D A = Poly[I];
			const FVector2D B = Poly[I + 1];
			const double Len = FVector2D::Distance(A, B);
			const FVector2D Dir = (B - A).GetSafeNormal();
			const FVector2D Perp(-Dir.Y, Dir.X);
			const float RoadYaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));

			for (double D = 0.0; D < Len; D += 460.0)
			{
				const FVector2D P = A + Dir * D;
				if (MinDistToSite(P) < 120.0f) { continue; }
				// Occasional real carved stone slab embedded along the muddy/cobble road
				if (Rng.FRand() < 0.62f)
				{
					const TCHAR* Slab = Rng.FRand() < 0.5f ? ShrineFloorA : ShrineFloorB;
					S.AddOnTerrain(Slab, P.X + Rng.FRandRange(-90, 90), P.Y + Rng.FRandRange(-90, 90),
						RoadYaw + Rng.FRandRange(-12, 12), FVector(1.35f, 1.25f, 0.7f), false, false, 0, 22000, 22.0, true);
				}
				// Lantern posts & ruin arches framing sightlines along roads!
				if (static_cast<int32>(D) % 1840 < 460)
				{
					const double Side = ((static_cast<int32>(D) / 460 + RI) & 1) ? 1.0 : -1.0;
					const FVector2D LP = P + Perp * (Side * 520.0);
					const FLinearColor LCol = (RI == 1 || RI == 4) ? GroveMist : (RI == 2 ? FoundryFire : (RI == 3 ? CitadelGold : WarmLantern));
					BuildLanternPost(S, LP.X, LP.Y, LCol, 1350.0f, 1050.0f);
				}
				if (static_cast<int32>(D) % 3680 < 460 && Rng.FRand() < 0.55f)
				{
					const FVector2D RP = P + Perp * (Rng.FRand() < 0.5f ? 820.0 : -820.0);
					S.AddOnTerrain(Rng.FRand() < 0.5f ? RuinWall : GraveA, RP.X, RP.Y, RoadYaw + Rng.FRandRange(-35, 35), FVector(Rng.FRandRange(1.2f, 1.8f)), true, true, 0, 26000, 18.0);
				}
			}
		}
	}

	// 8. OPEN LAYERED MOUNTAIN VISTA (breaks up boxy fishbowl canyon ring w/ jagged peaks & distant saddle gaps!)
	for (int32 I = 0; I < 72; ++I)
	{
		// Leave scenic low horizon saddles so volumetric dusk clouds & layered golden light spill across the sky!
		if (I % 9 == 4 || I % 11 == 2) { continue; }
		const float Ang = (I / 72.0f) * 2.0f * PI;
		const double R = Rng.FRandRange(39200.0, 43400.0);
		const double CX = FMath::Cos(Ang) * R;
		const double CY = FMath::Sin(Ang) * R;
		// Favor jagged Nordic coastal peaks over flat blocky quarry slabs!
		const TCHAR* C = (I % 3 != 0) ? Cliffs[I % 2] : Cliffs[2 + (I % 3)];
		const float Scale = Rng.FRandRange(4.0f, 7.6f);
		const float HeightMul = (I % 4 == 0) ? Rng.FRandRange(0.58f, 0.85f) : Rng.FRandRange(0.82f, 1.38f);
		S.AddOnTerrain(C, CX, CY, FMath::RadiansToDegrees(Ang) + Rng.FRandRange(65.0f, 115.0f), FVector(Scale, Scale * Rng.FRandRange(0.85f, 1.30f), Scale * HeightMul), true, true, 0, 0, Scale * 250.0, false);
	}
	// Removed legacy pre-44k Foundry rock skirt loop: those cliffs sat directly across the Foundry->Ironhold road and clipped Ironhold Watch!
	// Mid-ground organic Nordic rock formations & mossy embankments across 44k valley
	for (int32 I = 0; I < 78; ++I)
	{
		const double CX = Rng.FRandRange(-34000.0, 34000.0);
		const double CY = Rng.FRandRange(-34000.0, 34000.0);
		const FVector2D P(CX, CY);
		if (MinDistToSite(P) < 1200.0f || MinRoadDistance(P) < 1200.0) { continue; }
		const TCHAR* Rock = Boulders[Rng.RandHelper(UE_ARRAY_COUNT(Boulders))];
		const float Scale = Rng.FRandRange(2.4f, 4.8f);
		S.AddOnTerrain(Rock, CX, CY, Rng.FRandRange(0.0f, 360.0f), FVector(Scale, Scale * 1.1f, Scale * Rng.FRandRange(0.85f, 1.35f)), true, true, 0, 0, Scale * 185.0, false);
	}

	// 9. DENSE REAL FOREST, DEADWOOD, BOULDERS, BUSHES, FERNS & DRY GRASS (RTX 4050 culled HISMs!)
	for (int32 I = 0; I < 2000; ++I)
	{
		const double X = Rng.FRandRange(-35500.0, 35500.0);
		const double Y = Rng.FRandRange(-35500.0, 35500.0);
		const FVector2D P(X, Y);
		if (MinDistToSite(P) < 350.0f || MinRoadDistance(P) < 620.0) { continue; }
		const float Sc = Rng.FRandRange(1.05f, 2.35f);
		const TCHAR* Tree = DeadTrees[Rng.RandHelper(UE_ARRAY_COUNT(DeadTrees))];
		S.AddOnTerrain(Tree, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(Sc, Sc, Sc * Rng.FRandRange(0.9f, 1.25f)), true, true, 22000, 38000, 26.0);
	}
	for (int32 I = 0; I < 420; ++I)
	{
		const double X = Rng.FRandRange(-34000.0, 34000.0);
		const double Y = Rng.FRandRange(-34000.0, 34000.0);
		const FVector2D P(X, Y);
		if (MinDistToSite(P) < 750.0f || MinRoadDistance(P) < 780.0) { continue; }
		const TCHAR* Log = Deadwood[Rng.RandHelper(UE_ARRAY_COUNT(Deadwood))];
		S.AddOnTerrain(Log, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(Rng.FRandRange(0.95f, 1.85f)), true, true, 12000, 22000, 32.0, false);
	}
	for (int32 I = 0; I < 560; ++I)
	{
		const double X = Rng.FRandRange(-34500.0, 34500.0);
		const double Y = Rng.FRandRange(-34500.0, 34500.0);
		const FVector2D P(X, Y);
		if (MinDistToSite(P) < 600.0f || MinRoadDistance(P) < 680.0) { continue; }
		const bool bEmb = Rng.FRand() < 0.25f;
		const TCHAR* Rock = bEmb ? Embankments[Rng.RandHelper(UE_ARRAY_COUNT(Embankments))] : Boulders[Rng.RandHelper(UE_ARRAY_COUNT(Boulders))];
		const float RS = Rng.FRandRange(0.85f, 2.25f);
		S.AddOnTerrain(Rock, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(RS), true, true, 16000, 30000, RS * 45.0, false);
	}
	for (int32 I = 0; I < 2300; ++I)
	{
		const double X = Rng.FRandRange(-33000.0, 33000.0);
		const double Y = Rng.FRandRange(-33000.0, 33000.0);
		const FVector2D P(X, Y);
		if (MinDistToSite(P) < 80.0f || MinRoadDistance(P) < 380.0) { continue; }
		const TCHAR* Bush = Bushes[Rng.RandHelper(UE_ARRAY_COUNT(Bushes))];
		S.AddOnTerrain(Bush, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(Rng.FRandRange(0.95f, 1.95f)), false, false, 7000, 14000, 10.0, true);
	}
	for (int32 I = 0; I < 26000; ++I)
	{
		const double X = Rng.FRandRange(-32500.0, 32500.0);
		const double Y = Rng.FRandRange(-32500.0, 32500.0);
		const FVector2D P(X, Y);
		if (MinRoadDistance(P) < 165.0) { continue; }
		const double GroveD = FMath::Min(FVector2D::Distance(P, Sites[2].Pos), FVector2D::Distance(P, Sites[6].Pos));
		const double FoundryD = FMath::Min(FVector2D::Distance(P, Sites[3].Pos), FVector2D::Distance(P, Sites[5].Pos));
		const double RegionBias = FMath::Clamp((FoundryD - GroveD) / 14000.0, -1.0, 1.0);
		const double FernChance = (RegionBias >= 0.0) ? FMath::Lerp(0.18, 0.62, RegionBias) : FMath::Lerp(0.18, 0.03, -RegionBias);
		const TCHAR* Fol = (Rng.FRand() < FernChance) ? Ferns[Rng.RandHelper(UE_ARRAY_COUNT(Ferns))] : Grass[Rng.RandHelper(UE_ARRAY_COUNT(Grass))];
		S.AddOnTerrain(Fol, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(Rng.FRandRange(1.20f, 2.65f)), false, false, 5200, 12000, 7.0, true);
	}
	for (int32 I = 0; I < 1400; ++I)
	{
		const double X = Rng.FRandRange(-31500.0, 31500.0);
		const double Y = Rng.FRandRange(-31500.0, 31500.0);
		const FVector2D P(X, Y);
		if (MinDistToSite(P) < 120.0f || MinRoadDistance(P) < 220.0) { continue; }
		S.AddOnTerrain(DeadBranches[Rng.RandHelper(UE_ARRAY_COUNT(DeadBranches))], X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(Rng.FRandRange(0.9f, 1.65f)), false, false, 4500, 10500, 4.0, true);
	}
	for (int32 I = 0; I < 1800; ++I)
	{
		const double X = Rng.FRandRange(-30000.0, 30000.0);
		const double Y = Rng.FRandRange(-30000.0, 30000.0);
		const FVector2D P(X, Y);
		if (MinRoadDistance(P) < 165.0) { continue; }
		const bool bStone = Rng.FRand() < 0.42f;
		const TCHAR* Det = bStone ? MossyStones[Rng.RandHelper(UE_ARRAY_COUNT(MossyStones))] : (Rng.FRand() < 0.5f ? MossClusters[Rng.RandHelper(UE_ARRAY_COUNT(MossClusters))] : Ferns[Rng.RandHelper(UE_ARRAY_COUNT(Ferns))]);
		S.AddOnTerrain(Det, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(bStone ? Rng.FRandRange(0.55f, 1.15f) : Rng.FRandRange(1.05f, 1.95f)), false, false, 4800, 11000, 8.0, true);
	}

	// 9a. NEW EXPANDED STRUCTURES (Ironhold Watchtower, Wolfhold Barracks + Stable Yard, Shattered Causeway, Ashen Ridge, Silkwood Hollow!)
	const FVector2D Ridge = Sites[5].Pos;
	const FVector2D Silk  = Sites[6].Pos;
	const FVector2D Iron  = Sites[7].Pos;
	const FVector2D Wolf  = Sites[8].Pos;
	const FVector2D Cway  = Sites[9].Pos;

	const TCHAR* WatchtowerSM = TEXT("/Game/Ashbound/Props/Buildings/SM_GraniteWatchtower");
	const TCHAR* BarracksSM   = TEXT("/Game/Ashbound/Props/Buildings/SM_WolfholdBarracks");
	const TCHAR* BarrelSM     = TEXT("/Game/Ashbound/Props/Medieval/SM_Barrel");
	const TCHAR* CratesSM     = TEXT("/Game/Ashbound/Props/Medieval/SM_Crates");
	const TCHAR* SacksSM      = TEXT("/Game/Ashbound/Props/Medieval/SM_GrainSacks");
	const TCHAR* HaySM        = TEXT("/Game/Ashbound/Props/Medieval/SM_HayBale");

	// Ironhold Watch: Imposing 13m Granite Watchtower fortress + heavily dressed siege courtyard!
	S.AddOnTerrain(WatchtowerSM, Iron.X + 420.0, Iron.Y - 380.0, 135.0f, FVector(1.42f), true, true, 0, 0, 16.0, false);
	AddStructureSkirt(S, Iron.X + 420.0, Iron.Y - 380.0, 520.0, 18);
	S.AddOnTerrain(CastleWall, Iron.X - 1100.0, Iron.Y - 950.0, 40.0f, FVector(2.0f, 1.8f, 1.9f), true, true, 0, 0, 65.0);
	S.AddOnTerrain(CastleWall, Iron.X + 1250.0, Iron.Y + 620.0, -50.0f, FVector(2.0f, 1.8f, 1.9f), true, true, 0, 0, 65.0);
	S.AddOnTerrain(BrickBase1, Iron.X - 680.0, Iron.Y - 1220.0, 22.0f, FVector(1.25f), true, true, 0, 24000, 24.0);
	S.AddOnTerrain(BrickWin1, Iron.X + 1120.0, Iron.Y - 920.0, -55.0f, FVector(1.25f), true, true, 0, 24000, 24.0);
	S.AddOnTerrain(StoneWallMS, Iron.X + 180.0, Iron.Y + 720.0, 14.0f, FVector(1.55f), true, true, 0, 22000, 18.0);
	S.AddOnTerrain(CellGate, Iron.X - 880.0, Iron.Y + 65.0, 128.0f, FVector(0.95f), true, true, 0, 22000, 18.0);
	S.AddOnTerrain(WheelA, Iron.X + 260.0, Iron.Y + 180.0, 32.0f, FVector(1.15f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(WheelB, Iron.X - 190.0, Iron.Y + 260.0, -45.0f, FVector(1.12f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(WoodContainer, Iron.X + 760.0, Iron.Y + 190.0, 22.0f, FVector(1.18f), true, true, 0, 18000, 8.0);
	S.AddOnTerrain(OldChest, Iron.X + 860.0, Iron.Y - 120.0, -35.0f, FVector(1.18f), true, true, 0, 18000, 5.0);
	S.AddOnTerrain(RubblePile2, Iron.X + 940.0, Iron.Y + 420.0, 65.0f, FVector(1.35f), true, true, 0, 22000, 16.0);
	S.AddOnTerrain(BoneLeg, Iron.X + 85.0, Iron.Y + 210.0, 32.0f, FVector(1.6f), false, true, 0, 14000, 2.0);
	S.AddOnTerrain(Skull, Iron.X + 125.0, Iron.Y + 190.0, 85.0f, FVector(1.8f), false, true, 0, 14000, 2.0);
	S.AddOnTerrain(Chain1, Iron.X + 540.0, Iron.Y + 260.0, 24.0f, FVector(1.25f), false, true, 0, 16000, 4.0);
	PlantBlade(SwordProp, Iron.X - 40.0, Iron.Y + 320.0, 25.0f, 75.0f, 1.35f);
	PlantBlade(AxeProp, Iron.X + 680.0, Iron.Y + 350.0, -40.0f, 72.0f, 1.35f);
	for (int32 I = 0; I < 16; ++I)
	{
		const double A = (I / 16.0) * 2.0 * PI;
		const double RR = 420.0 + (I % 3) * 260.0;
		const double PX = Iron.X + FMath::Cos(A) * RR;
		const double PY = Iron.Y + FMath::Sin(A) * RR;
		S.AddOnTerrain((I % 3 == 0) ? FloorSlabStone : ((I & 1) ? Grass[I % UE_ARRAY_COUNT(Grass)] : DeadBranches[I % UE_ARRAY_COUNT(DeadBranches)]),
			PX, PY, Rng.FRandRange(0, 360), FVector(I % 3 == 0 ? 1.25f : 1.75f), false, false, 5200, 14000, 10.0, true);
	}
	BuildLanternPost(S, Iron.X - 420.0, Iron.Y + 520.0, FoundryFire, 1600.0f, 920.0f);
	BuildLanternPost(S, Iron.X + 680.0, Iron.Y + 420.0, FoundryFire, 1600.0f, 920.0f);

	// Wolfhold Outpost: Massive 18m Wolfhold Barracks + rich pack-ravaged yard + grass skirt!
	S.AddOnTerrain(BarracksSM, Wolf.X + 650.0, Wolf.Y + 350.0, -165.0f, FVector(1.06f), true, true, 0, 0, 14.0, false);
	AddStructureSkirt(S, Wolf.X + 650.0, Wolf.Y + 350.0, 760.0, 22);
	S.AddOnTerrain(WoodTrough, Wolf.X - 960.0, Wolf.Y - 480.0, 15.0f, FVector(1.35f), true, true, 0, 18000, 4.0);
	S.AddOnTerrain(BranchFence, Wolf.X - 1220.0, Wolf.Y - 880.0, 10.0f, FVector(1.1f), true, true, 0, 18000, 8.0);
	S.AddOnTerrain(BranchFence, Wolf.X - 1020.0, Wolf.Y - 920.0, 10.0f, FVector(1.1f), true, true, 0, 18000, 8.0);
	S.AddOnTerrain(WheelA, Wolf.X - 640.0, Wolf.Y - 520.0, 48.0f, FVector(1.15f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(WheelB, Wolf.X - 240.0, Wolf.Y - 620.0, -18.0f, FVector(1.15f), true, true, 0, 18000, 6.0);
	S.AddOnTerrain(WoodContainer, Wolf.X - 380.0, Wolf.Y + 420.0, 25.0f, FVector(1.18f), true, true, 0, 18000, 8.0);
	S.AddOnTerrain(OldChest, Wolf.X - 490.0, Wolf.Y + 510.0, -40.0f, FVector(1.15f), true, true, 0, 18000, 5.0);
	S.AddOnTerrain(WoodBoards3, Wolf.X - 820.0, Wolf.Y - 260.0, 32.0f, FVector(1.25f), false, true, 0, 18000, 5.0);
	S.AddOnTerrain(OldShovel, Wolf.X - 880.0, Wolf.Y - 410.0, 65.0f, FVector(1.2f), false, true, 0, 14000, 2.0);
	S.AddOnTerrain(StoneWallMS, Wolf.X - 320.0, Wolf.Y - 980.0, 14.0f, FVector(1.55f), true, true, 0, 22000, 18.0);
	S.AddOnTerrain(BrickBase3, Wolf.X - 150.0, Wolf.Y + 1280.0, -72.0f, FVector(1.25f), true, true, 0, 24000, 22.0);
	S.AddOnTerrain(BoneLeg, Wolf.X - 710.0, Wolf.Y + 110.0, 44.0f, FVector(1.8f), false, true, 0, 14000, 2.0);
	S.AddOnTerrain(BoneLeg, Wolf.X - 660.0, Wolf.Y + 160.0, -28.0f, FVector(1.6f), false, true, 0, 14000, 2.0);
	S.AddOnTerrain(Skull, Wolf.X - 680.0, Wolf.Y + 135.0, 18.0f, FVector(1.9f), false, true, 0, 14000, 2.0);
	PlantBlade(SwordProp, Wolf.X - 540.0, Wolf.Y - 210.0, -22.0f, 74.0f, 1.35f);
	PlantBlade(AxeProp, Wolf.X - 780.0, Wolf.Y + 340.0, 48.0f, 72.0f, 1.35f);
	for (int32 I = 0; I < 18; ++I)
	{
		const double A = (I / 18.0) * 2.0 * PI;
		const double RR = 520.0 + (I % 3) * 380.0;
		S.AddOnTerrain((I % 4 == 0) ? DeadBranches[I % UE_ARRAY_COUNT(DeadBranches)] : Grass[I % UE_ARRAY_COUNT(Grass)],
			Wolf.X + FMath::Cos(A) * RR, Wolf.Y + FMath::Sin(A) * RR, Rng.FRandRange(0, 360), FVector(Rng.FRandRange(1.4f, 2.4f)), false, false, 5200, 14000, 7.0, true);
	}
	BuildLanternPost(S, Wolf.X - 720.0, Wolf.Y + 260.0, WarmLantern, 1650.0f, 920.0f);
	BuildLanternPost(S, Wolf.X - 520.0, Wolf.Y - 680.0, WarmLantern, 1650.0f, 920.0f);

	// Ashen Ridge: Ringed volcanic dragon aerie with jagged pillars, knight remains, planted blades & scorched coffins (wide open flight bowl!)
	for (int32 I = 0; I < 8; ++I)
	{
		const float Ang = (I / 8.0f) * 2.0f * PI;
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) - 25.0f) < 40.0f) { continue; }
		const double RX = Ridge.X + FMath::Cos(Ang) * 2700.0;
		const double RY = Ridge.Y + FMath::Sin(Ang) * 2700.0;
		const bool bDragonSightline = FMath::Abs(FMath::RadiansToDegrees(Ang) - 200.0f) < 35.0f;
		if (!bDragonSightline)
		{
			S.AddOnTerrain((I & 1) ? CastleWall : RuinWall, RX, RY, FMath::RadiansToDegrees(Ang) + 90.0f, FVector(1.85f, 1.8f, 1.35f), true, true, 0, 0, 52.0);
		}
		S.AddOnTerrain((I & 1) ? GraniteAsm : RockPlates, Ridge.X + FMath::Cos(Ang + 0.22) * 2420.0, Ridge.Y + FMath::Sin(Ang + 0.22) * 2420.0, Rng.FRandRange(0, 360), FVector(1.45f), true, true, 0, 26000, 26.0);
		PlantBlade((I & 1) ? SwordProp : AxeProp, Ridge.X + FMath::Cos(Ang - 0.14) * 2080.0, Ridge.Y + FMath::Sin(Ang - 0.14) * 2080.0, FMath::RadiansToDegrees(Ang), 76.0f, 1.45f);
		if (I % 2 == 0)
		{
			BuildLanternPost(S, Ridge.X + FMath::Cos(Ang) * 2150.0, Ridge.Y + FMath::Sin(Ang) * 2150.0, FoundryFire, 1800.0f, 920.0f);
			S.AddOnTerrain(BoneLeg, Ridge.X + FMath::Cos(Ang + 0.08) * 1980.0, Ridge.Y + FMath::Sin(Ang + 0.08) * 1980.0, Rng.FRandRange(0, 360), FVector(1.85f), false, true, 0, 16000, 2.0);
			S.AddOnTerrain(Skull, Ridge.X + FMath::Cos(Ang + 0.10) * 1940.0, Ridge.Y + FMath::Sin(Ang + 0.10) * 1940.0, Rng.FRandRange(0, 360), FVector(2.0f), false, true, 0, 16000, 2.0);
		}
	}
	S.AddOnTerrain(GraniteAsm, Ridge.X - 2100.0, Ridge.Y - 1250.0, 32.0f, FVector(1.35f), true, true, 0, 26000, 32.0);
	S.AddOnTerrain(RubblePile3, Ridge.X + 1850.0, Ridge.Y + 1320.0, -32.0f, FVector(1.45f), true, true, 0, 24000, 18.0);
	S.AddOnTerrain(StoneCoffin, Ridge.X - 1600.0, Ridge.Y + 1200.0, 28.0f, FVector(1.5f), true, true, 0, 0, 12.0);

	// Silkwood Hollow: Gnarled spider-queen basin w/ fallen logs, prey bones, moss carpets & jade lanterns!
	for (int32 I = 0; I < 9; ++I)
	{
		const float Ang = (I / 9.0f) * 2.0f * PI;
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) - 315.0f) < 35.0f) { continue; }
		S.AddOnTerrain(Deadwood[I % UE_ARRAY_COUNT(Deadwood)], Silk.X + FMath::Cos(Ang) * 2250.0, Silk.Y + FMath::Sin(Ang) * 2250.0, FMath::RadiansToDegrees(Ang) + 45.0f, FVector(1.65f), true, true, 0, 26000, 28.0);
		S.AddOnTerrain(MossClusters[I % UE_ARRAY_COUNT(MossClusters)], Silk.X + FMath::Cos(Ang + 0.16) * 1950.0, Silk.Y + FMath::Sin(Ang + 0.16) * 1950.0, Rng.FRandRange(0, 360), FVector(1.75f), false, false, 5000, 14000, 5.0);
		S.AddOnTerrain(BoneLeg, Silk.X + FMath::Cos(Ang - 0.12) * 1680.0, Silk.Y + FMath::Sin(Ang - 0.12) * 1680.0, Rng.FRandRange(0, 360), FVector(1.7f), false, true, 0, 14000, 2.0);
		if (I % 3 == 0)
		{
			BuildLanternPost(S, Silk.X + FMath::Cos(Ang) * 1850.0, Silk.Y + FMath::Sin(Ang) * 1850.0, GroveMist, 1500.0f, 920.0f);
			S.AddOnTerrain(Chain3, Silk.X + FMath::Cos(Ang + 0.08) * 1720.0, Silk.Y + FMath::Sin(Ang + 0.08) * 1720.0, Rng.FRandRange(0, 360), FVector(1.3f), false, true, 0, 16000, 4.0);
		}
	}

	// Shattered Causeway: Towering ruined bridge arches dressed with ivy, broken capitals, chains & cobbles!
	S.AddOnTerrain(ArchFlat, Cway.X, Cway.Y - 950.0, 0.0f, FVector(1.45f), true, true, 0, 0, 45.0);
	S.AddOnTerrain(ArchGothic, Cway.X, Cway.Y + 750.0, 90.0f, FVector(1.95f), true, true, 0, 0, 42.0);
	S.AddOnTerrain(BridgeCol, Cway.X - 750.0, Cway.Y - 350.0, 0.0f, FVector(0.62f), true, true, 0, 0, 45.0);
	S.AddOnTerrain(BridgeCol, Cway.X + 750.0, Cway.Y - 350.0, 0.0f, FVector(0.62f), true, true, 0, 0, 45.0);
	S.AddOnTerrain(BridgeCenter, Cway.X - 580.0, Cway.Y - 820.0, 22.0f, FVector(0.55f), true, true, 0, 22000, 22.0);
	S.AddOnTerrain(BridgeTop, Cway.X + 610.0, Cway.Y - 780.0, -34.0f, FVector(0.55f), true, true, 0, 22000, 20.0);
	S.AddOnTerrain(BrickWin2, Cway.X - 980.0, Cway.Y + 320.0, 82.0f, FVector(1.25f), true, true, 0, 24000, 22.0);
	S.AddOnTerrain(StoneStairRough, Cway.X - 180.0, Cway.Y - 580.0, 0.0f, FVector(1.35f), true, true, 0, 22000, 12.0);
	S.AddOnTerrain(FloorSlabStone, Cway.X + 120.0, Cway.Y - 220.0, 18.0f, FVector(1.5f, 1.4f, 0.7f), false, false, 0, 20000, 16.0, true);
	S.AddOnTerrain(FloorSlabStone, Cway.X - 140.0, Cway.Y + 180.0, -14.0f, FVector(1.5f, 1.4f, 0.7f), false, false, 0, 20000, 16.0, true);
	S.AddOnTerrain(RubblePile1, Cway.X - 880.0, Cway.Y - 120.0, 42.0f, FVector(1.3f), true, true, 0, 22000, 16.0);
	S.AddOnTerrain(Ivy[0], Cway.X - 710.0, Cway.Y - 350.0, 12.0f, FVector(2.1f), false, false, 6000, 16000, 0.0);
	S.AddOnTerrain(Ivy[3], Cway.X + 710.0, Cway.Y - 350.0, 165.0f, FVector(2.1f), false, false, 6000, 16000, 0.0);
	S.Add(HangChain4, FTransform(FRotator(0.0f, 15.0f, 0.0f), FVector(Cway.X - 420.0, Cway.Y - 940.0, SampleHeight(Cway.X - 420.0, Cway.Y - 940.0) + 320.0), FVector(1.45f)), false, true, 0, 18000, 0.0);
	PlantBlade(SwordProp, Cway.X + 410.0, Cway.Y - 210.0, -30.0f, 75.0f, 1.35f);
	BuildLanternPost(S, Cway.X - 620.0, Cway.Y + 380.0, CitadelGold, 1600.0f, 920.0f);
	BuildLanternPost(S, Cway.X + 620.0, Cway.Y + 380.0, CitadelGold, 1600.0f, 920.0f);

	// Ground the Ash Refuge blacksmith forge, stone arches & ALL 4 Spirit Springs BEFORE flushing!
	AddStructureSkirt(S, ForgeX, ForgeY, 210.0, 12);
	AddStructureSkirt(S, Cway.X, Cway.Y - 950.0, 320.0, 14);
	AddStructureSkirt(S, Cway.X, Cway.Y + 750.0, 320.0, 14);
	AddSpringDressing(S, -21800.0,   -400.0); // Ashen Ridge spring
	AddSpringDressing(S, -15900.0,  17800.0); // Silkwood spring
	AddSpringDressing(S,  18200.0, -16200.0); // Ironhold spring
	AddSpringDressing(S,  17600.0,  13000.0); // Wolfhold spring

	S.Flush();

	// 9b. LIVE NIAGARA VFX (furnace/campfire flames, altar embers — ZERO DefaultSpriteMaterial white ovals!)
	for (int32 I = 0; I < FlameVentLocations.Num(); ++I)
	{
		SpawnVFX(World, VfxFlameVent, FlameVentLocations[I], FRotator::ZeroRotator, FVector(0.68f),
			*FString::Printf(TEXT("VFX_FlameVent_%02d"), I));
	}
	SpawnVFX(World, VfxAshEmbers, FVector(Fn.X, Fn.Y, SampleHeight(Fn.X, Fn.Y) + 30.0), FRotator::ZeroRotator, FVector(2.0f), TEXT("VFX_Embers_Foundry"));
	SpawnVFX(World, VfxAshEmbers, FVector(Ct.X, Ct.Y, SampleHeight(Ct.X, Ct.Y) + 30.0), FRotator::ZeroRotator, FVector(1.8f), TEXT("VFX_Embers_Citadel"));
	SpawnVFX(World, VfxAshEmbers, FVector(Gr.X, Gr.Y, SampleHeight(Gr.X, Gr.Y) + 25.0), FRotator::ZeroRotator, FVector(1.4f), TEXT("VFX_Embers_Grove"));
	SpawnVFX(World, VfxAmbientAsh, FVector(Xr.X, Xr.Y, SampleHeight(Xr.X, Xr.Y) + 180.0), FRotator::ZeroRotator, FVector(1.2f), TEXT("VFX_AmbientAsh_Crossroads"));
	SpawnVFX(World, VfxAmbientAsh, FVector(Gr.X, Gr.Y, SampleHeight(Gr.X, Gr.Y) + 180.0), FRotator::ZeroRotator, FVector(1.2f), TEXT("VFX_AmbientAsh_Grove"));
	SpawnVFX(World, VfxAmbientAsh, FVector(Fn.X, Fn.Y, SampleHeight(Fn.X, Fn.Y) + 180.0), FRotator::ZeroRotator, FVector(1.4f), TEXT("VFX_AmbientAsh_Foundry"));
	SpawnVFX(World, VfxAmbientAsh, FVector(Ct.X, Ct.Y, SampleHeight(Ct.X, Ct.Y) + 200.0), FRotator::ZeroRotator, FVector(1.3f), TEXT("VFX_AmbientAsh_Citadel"));
	UE_LOG(LogTemp, Display, TEXT("[MSWorld] Spawned %d FlameVents, 3 Ember pillars, and 4 AmbientAsh emitters"), FlameVentLocations.Num());

	// 10. MOODY STORMVEIL DUSK ATMOSPHERE (Cool Sky Fill + Aerial Perspective + Volumetric Clouds!)
	ADirectionalLight* SunActor = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 5000), FRotator(-11.5f, -58.0f, 0.0f));
	if (SunActor)
	{
		if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(SunActor->GetLightComponent()))
		{
			Sun->SetMobility(EComponentMobility::Movable);
			Sun->SetAtmosphereSunLight(true);
			Sun->SetIntensity(2.38f);
			Sun->SetLightColor(FColor(255, 206, 162));
			Sun->SetCastShadows(true);
		}
	}
	World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);
	AVolumetricCloud* CloudActor = World->SpawnActor<AVolumetricCloud>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (CloudActor && CloudActor->GetRootComponent())
	{
		if (UVolumetricCloudComponent* VCC = Cast<UVolumetricCloudComponent>(CloudActor->FindComponentByClass<UVolumetricCloudComponent>()))
		{
			if (UMaterialInterface* CloudMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst")))
			{
				VCC->SetMaterial(CloudMat);
			}
			VCC->SetLayerBottomAltitude(2.6f);
			VCC->SetLayerHeight(6.2f);
			VCC->SetTracingStartMaxDistance(350.0f);
		}
	}
	ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 2000), FRotator::ZeroRotator);
	if (Sky)
	{
		if (USkyLightComponent* SC = Sky->GetLightComponent())
		{
			SC->SetMobility(EComponentMobility::Movable);
			SC->SourceType = ESkyLightSourceType::SLS_CapturedScene;
			SC->bRealTimeCapture = true;
			SC->bLowerHemisphereIsBlack = false;
			SC->LowerHemisphereColor = FLinearColor(0.14f, 0.16f, 0.21f, 1.0f);
			SC->SetIntensity(1.48f);
			SC->SetLightColor(FColor(152, 182, 232));
		}
	}
	AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 0), FRotator::ZeroRotator);
	if (Fog)
	{
		if (UExponentialHeightFogComponent* FC = Fog->GetComponent())
		{
			FC->SetFogDensity(0.0086f);
			FC->SetFogHeightFalloff(0.13f);
			FC->SetStartDistance(520.0f);
			FC->FogInscatteringLuminance = FLinearColor(0.115f, 0.132f, 0.185f);
			// Second elevated mist layer creates soft drifting aerial perspective between ridges!
			FC->SecondFogData.FogDensity = 0.0046f;
			FC->SecondFogData.FogHeightFalloff = 0.042f;
			FC->SecondFogData.FogHeightOffset = 680.0f;
			FC->SetVolumetricFog(false);
		}
	}
	APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>();
	if (PPV)
	{
		PPV->bUnbound = true;
		FPostProcessSettings& PP = PPV->Settings;
		PP.bOverride_AutoExposureBias = true; PP.AutoExposureBias = -0.45f;
		PP.bOverride_BloomIntensity = true; PP.BloomIntensity = 0.28f;
		PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = 0.36f;
		PP.bOverride_ColorSaturation = true; PP.ColorSaturation = FVector4(0.78f, 0.82f, 0.88f, 1.0f);
		PP.bOverride_ColorContrast = true; PP.ColorContrast = FVector4(1.05f, 1.04f, 1.04f, 1.0f);
		PP.bOverride_ColorGain = true; PP.ColorGain = FVector4(1.00f, 1.00f, 1.02f, 1.0f);
	}

	// 11. PLAYER START, SCULPTOR'S IDOLS (FAST TRAVEL), LANDMARKS & SUBTLE EMBER WISPS
	const FVector SpawnPos(Ref.X - 300.0, Ref.Y - 350.0, SampleHeight(Ref.X - 300.0, Ref.Y - 350.0) + 115.0);
	const FRotator SpawnRot(0.0f, 43.0f, 0.0f); // Facing NE through Gothic arch straight toward Hollow Citadel!
	World->SpawnActor<APlayerStart>(SpawnPos, SpawnRot);

	auto SpawnIdol = [&](FName GraceId, const TCHAR* GraceDisplayName, bool bStartsDiscovered, double X, double Y)
	{
		ASculptorsIdol* Idol = World->SpawnActor<ASculptorsIdol>(FVector(X, Y, SampleHeight(X, Y)), FRotator::ZeroRotator);
		if (Idol)
		{
			Idol->GraceId = GraceId;
			Idol->GraceDisplayName = FText::FromString(GraceDisplayName);
			Idol->bStartsDiscovered = bStartsDiscovered;
			Idol->SetActorLabel(FString::Printf(TEXT("Grace_%s"), GraceDisplayName));
		}
	};
	auto SpawnLandmark = [&](const TCHAR* Name, FName Type, double X, double Y, FName GId = NAME_None, FName GraceId = NAME_None)
	{
		AAshboundMapLandmark* LM = World->SpawnActor<AAshboundMapLandmark>(FVector(X, Y, SampleHeight(X, Y) + 80.0), FRotator::ZeroRotator);
		if (LM)
		{
			LM->DisplayName = FText::FromString(Name);
			LM->SiteType = Type;
			LM->GuardianId = GId;
			LM->GraceId = GraceId;
			LM->SetActorLabel(Name);
		}
	};

	auto ResolveSiteGraceId = [](const TCHAR* Key) -> FName
	{
		if (FCString::Strcmp(Key, TEXT("Refuge")) == 0)     { return TEXT("Grace_AshRefuge"); }
		if (FCString::Strcmp(Key, TEXT("Crossroads")) == 0) { return TEXT("Grace_Crossroads"); }
		if (FCString::Strcmp(Key, TEXT("Grove")) == 0)      { return TEXT("Grace_HollowGrove"); }
		if (FCString::Strcmp(Key, TEXT("Foundry")) == 0)    { return TEXT("Grace_CinderFoundry"); }
		if (FCString::Strcmp(Key, TEXT("Citadel")) == 0)    { return TEXT("Grace_HollowCitadel"); }
		if (FCString::Strcmp(Key, TEXT("AshenRidge")) == 0) { return TEXT("Grace_AshenRidge"); }
		if (FCString::Strcmp(Key, TEXT("Ironhold")) == 0)   { return TEXT("Grace_IronholdWatch"); }
		if (FCString::Strcmp(Key, TEXT("Wolfhold")) == 0)   { return TEXT("Grace_WolfholdOutpost"); }
		return NAME_None;
	};

	for (const FSiteDef& Site : Sites)
	{
		SpawnLandmark(Site.DisplayName, Site.SiteType, Site.Pos.X, Site.Pos.Y, Site.GuardianId, ResolveSiteGraceId(Site.Key));
	}
	// Only Ash Refuge starts discovered; all other Sites of Grace play their unlock animation on first visit!
	SpawnIdol(TEXT("Grace_AshRefuge"),       TEXT("Ash Refuge"),             true,  Ref.X + 420.0,   Ref.Y + 320.0);
	SpawnIdol(TEXT("Grace_Crossroads"),      TEXT("Ruined Gate"),            false, Xr.X - 740.0,    Xr.Y - 740.0);
	SpawnIdol(TEXT("Grace_HollowGrove"),     TEXT("Hollow Grove Sanctuary"), false, Gr.X + 1850.0,   Gr.Y - 1900.0);
	SpawnIdol(TEXT("Grace_CinderFoundry"),   TEXT("Cinder Foundry Gate"),    false, Fn.X - 1950.0,   Fn.Y + 1750.0);
	SpawnIdol(TEXT("Grace_HollowCitadel"),   TEXT("Hollow Citadel Steps"),   false, Ct.X - 1950.0,   Ct.Y - 2100.0);
	SpawnIdol(TEXT("Grace_AshenRidge"),      TEXT("Ashen Ridge Approach"),   false, Ridge.X + 2700,  Ridge.Y + 750);
	SpawnIdol(TEXT("Grace_IronholdWatch"),   TEXT("Ironhold Watch Gate"),    false, Iron.X - 1300,   Iron.Y + 1150);
	SpawnIdol(TEXT("Grace_WolfholdOutpost"), TEXT("Wolfhold Courtyard"),     false, Wolf.X - 1650,   Wolf.Y - 450);

	// 11a. INTERACTIVE WORLD GAMEPLAY (3 Sanctuary Bells, 6 Signal Braziers, 4 Spirit Springs, 5 Lore Stones, ~36 Breakables!)
	auto SpawnBell = [&](FName Id, const TCHAR* Name, double X, double Y, float Yaw = 0.0f)
	{
		AAshboundInteractiveBell* B = World->SpawnActor<AAshboundInteractiveBell>(FVector(X, Y, SampleHeight(X, Y)), FRotator(0.0f, Yaw, 0.0f));
		if (B) { B->BellId = Id; B->BellDisplayName = FText::FromString(Name); B->SetActorLabel(Id.ToString()); }
	};
	SpawnBell(TEXT("Bell_Grove"),    TEXT("HOLLOW GROVE BELL"),      Gr.X - 1760.0,   Gr.Y + 1720.0,  45.0f);
	SpawnBell(TEXT("Bell_Citadel"),  TEXT("CITADEL VESPERS BELL"),   Ct.X + 1580.0,   Ct.Y + 1680.0, -135.0f);
	SpawnBell(TEXT("Bell_Causeway"), TEXT("CAUSEWAY SANCTUARY BELL"), Cway.X,         Cway.Y + 120.0,   0.0f);

	auto SpawnBrazier = [&](FName Id, const TCHAR* Name, double X, double Y)
	{
		AAshboundSignalBrazier* Br = World->SpawnActor<AAshboundSignalBrazier>(FVector(X, Y, SampleHeight(X, Y)), FRotator::ZeroRotator);
		if (Br) { Br->BrazierId = Id; Br->BrazierDisplayName = FText::FromString(Name); Br->SetActorLabel(Id.ToString()); }
	};
	SpawnBrazier(TEXT("Brazier_Crossroads"), TEXT("RUINED GATE BEACON"),   Xr.X + 980.0,    Xr.Y + 980.0);
	SpawnBrazier(TEXT("Brazier_AshenRidge"), TEXT("ASHEN RIDGE BEACON"),   Ridge.X + 1950,  Ridge.Y - 450);
	SpawnBrazier(TEXT("Brazier_Silkwood"),   TEXT("SILKWOOD BEACON"),      Silk.X + 1550,   Silk.Y - 1400);
	SpawnBrazier(TEXT("Brazier_Ironhold"),   TEXT("IRONHOLD BEACON"),      Iron.X - 650,    Iron.Y + 420);
	SpawnBrazier(TEXT("Brazier_Wolfhold"),   TEXT("WOLFHOLD BEACON"),      Wolf.X - 950,    Wolf.Y + 520);
	SpawnBrazier(TEXT("Brazier_Causeway"),   TEXT("CAUSEWAY BEACON"),      Cway.X + 560,    Cway.Y - 480);

	auto SpawnSpring = [&](const TCHAR* Label, double X, double Y)
	{
		AAshboundSpiritSpring* Sp = World->SpawnActor<AAshboundSpiritSpring>(FVector(X, Y, SampleHeight(X, Y)), FRotator::ZeroRotator);
		if (Sp) { Sp->SetActorLabel(Label); }
	};
	SpawnSpring(TEXT("Spring_AshenRidge"), -21800.0,  -400.0);
	SpawnSpring(TEXT("Spring_Silkwood"),   -15900.0, 17800.0);
	SpawnSpring(TEXT("Spring_Ironhold"),    18200.0, -16200.0);
	SpawnSpring(TEXT("Spring_Wolfhold"),    17600.0, 13000.0);

	auto SpawnLore = [&](FName Id, const TCHAR* Title, const TCHAR* Body, double X, double Y, float Yaw = 0.0f)
	{
		AAshboundLoreStone* L = World->SpawnActor<AAshboundLoreStone>(FVector(X, Y, SampleHeight(X, Y)), FRotator(0.0f, Yaw, 0.0f));
		if (L) { L->LoreId = Id; L->Title = FText::FromString(Title); L->LoreBody = FText::FromString(Body); L->SetActorLabel(Id.ToString()); }
	};
	SpawnLore(TEXT("Lore_Refuge"),     TEXT("CHARTER OF ASH REFUGE"),     TEXT("Press [H] to summon your armored warhorse. [Space] mid-air double-jumps; glowing wind columns launch skyward."), Ref.X - 380.0, Ref.Y + 620.0, 35.0f);
	SpawnLore(TEXT("Lore_Crossroads"), TEXT("THE FOUR ROADS"),            TEXT("West burns beneath Ashwing's shadow; northwest nests the Broodweaver; east guards Ironhold and the wolves of Wolfhold."), Xr.X - 960.0, Xr.Y + 460.0, -40.0f);
	SpawnLore(TEXT("Lore_AshenRidge"), TEXT("FALL OF THE CINDER AERIE"),  TEXT("When the sun bled into ember, Ashwing claimed the western ridge and drove the watchmen down into ruin."), Ridge.X + 2350, Ridge.Y + 1150, 160.0f);
	SpawnLore(TEXT("Lore_Silkwood"),   TEXT("WHISPERING COCOONS"),        TEXT("None return from Silkwood after dusk. Vexis spins iron-thick silk across the ancient stones."), Silk.X + 1950, Silk.Y - 1020, 120.0f);
	SpawnLore(TEXT("Lore_Wolfhold"),   TEXT("OATH OF THE PACK"),          TEXT("Wolfhold held the eastern pass for a century before Fenrir and his pale pack tore through the timber gate."), Wolf.X - 1350, Wolf.Y - 220, 15.0f);

	// Breakable wooden crates, barrels, sacks & hay bales (shatter on sword hit OR horse gallop!)
	const TCHAR* BreakPaths[] = { BarrelSM, CratesSM, SacksSM, HaySM };
	const float BreakScales[] = { 0.80f, 0.72f, 0.88f, 0.78f };
	struct FBreakCluster { double X; double Y; int32 Count; };
	const FBreakCluster BreakClusters[] = {
		{ Ref.X + 940.0,   Ref.Y - 220.0,   5 },
		{ -6200.0,         -5580.0,         4 },
		{ Iron.X - 340.0,  Iron.Y - 260.0,  7 },
		{ Wolf.X - 880.0,  Wolf.Y - 380.0,  9 },
		{ Cway.X - 380.0,  Cway.Y - 260.0,  5 },
		{ -3180.0,         -8350.0,         4 },
		{ 9220.0,          -8380.0,         4 },
	};
	int32 BreakIdx = 0;
	for (const FBreakCluster& Cl : BreakClusters)
	{
		for (int32 K = 0; K < Cl.Count; ++K)
		{
			const int32 Kind = (BreakIdx + K) % 4;
			const double BX = Cl.X + FMath::Cos(K * 2.15) * (130.0 + K * 36.0);
			const double BY = Cl.Y + FMath::Sin(K * 2.15) * (130.0 + K * 36.0);
			AAshboundBreakableProp* BP = World->SpawnActor<AAshboundBreakableProp>(FVector(BX, BY, SampleHeight(BX, BY)), FRotator(0.0f, K * 53.0f, 0.0f));
			if (BP && BP->PropMesh)
			{
				if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, BreakPaths[Kind]))
				{
					BP->PropMesh->SetStaticMesh(M);
					BP->PropMesh->SetRelativeScale3D(FVector(BreakScales[Kind]));
				}
				BP->AshDrop = 20 + (Kind * 5);
				BP->SetActorLabel(*FString::Printf(TEXT("Breakable_%02d"), BreakIdx++));
			}
		}
	}

	// 11d. NEW REAL SKELETAL CREATURE BOSSES & PACKS (Ashwing Drake, Vexis Broodweaver, Spider minions, Fenrir Alpha, Dire Wolves!)
	auto SpawnCreature = [&](EAshboundCreatureKind Kind, FName GId, const TCHAR* Name, bool bBoss, int32 Ash, double X, double Y, float Yaw = -135.0f)
	{
		AAshboundCreatureBoss* C = World->SpawnActor<AAshboundCreatureBoss>(FVector(X, Y, SampleHeight(X, Y) + 125.0f), FRotator(0.0f, Yaw, 0.0f));
		if (C)
		{
			C->CreatureKind = Kind;
			C->GuardianId = GId;
			C->DisplayName = FText::FromString(Name);
			C->bIsBoss = bBoss;
			C->AshReward = Ash;
			C->SetActorLabel(Name);
		}
	};
	// Boss #7: 12 m Wingspan Wyvern Dragon Boss!
	SpawnCreature(EAshboundCreatureKind::AshwingDrake,     TEXT("AshwingDrake"),     TEXT("ASHWING, THE CINDER DRAKE"), true,  2200, Ridge.X, Ridge.Y, 20.0f);
	// Boss #8: 7.9 m Spider Queen + 4 Spider minions!
	SpawnCreature(EAshboundCreatureKind::GiantSpiderQueen, TEXT("VexisBroodweaver"), TEXT("VEXIS, BROODWEAVER"),        true,  1400, Silk.X,  Silk.Y, -45.0f);
	SpawnCreature(EAshboundCreatureKind::GiantSpiderMinion, NAME_None,               TEXT("Silkwood Spider"),           false,   85, Silk.X + 750,  Silk.Y - 450, -30.0f);
	SpawnCreature(EAshboundCreatureKind::GiantSpiderMinion, NAME_None,               TEXT("Silkwood Spider"),           false,   85, Silk.X - 650,  Silk.Y + 550,  60.0f);
	SpawnCreature(EAshboundCreatureKind::GiantSpiderMinion, NAME_None,               TEXT("Causeway Spider"),           false,   85, Cway.X + 180,  Cway.Y - 560, -90.0f);
	SpawnCreature(EAshboundCreatureKind::GiantSpiderMinion, NAME_None,               TEXT("Causeway Spider"),           false,   85, Cway.X + 460,  Cway.Y + 340, -120.0f);
	// Mini-boss: Fenrir Ashen Alpha + 3 Dire Wolves patrolling Wolfhold Outpost!
	SpawnCreature(EAshboundCreatureKind::DireWolfAlpha,    TEXT("FenrirAlpha"),      TEXT("FENRIR, ASHEN ALPHA"),       true,   680, Wolf.X - 580,  Wolf.Y + 120, -170.0f);
	SpawnCreature(EAshboundCreatureKind::DireWolf,         NAME_None,                TEXT("Ash Dire Wolf"),             false,   95, Wolf.X - 960,  Wolf.Y + 620, -160.0f);
	SpawnCreature(EAshboundCreatureKind::DireWolf,         NAME_None,                TEXT("Ash Dire Wolf"),             false,   95, Wolf.X - 1180, Wolf.Y - 380, -150.0f);
	SpawnCreature(EAshboundCreatureKind::DireWolf,         NAME_None,                TEXT("Ash Dire Wolf"),             false,   95, 18200.0,       13100.0,      -175.0f);

	// 3 Wayside Fast-Travel Shrines
	SpawnIdol(TEXT("Grace_PilgrimsCrossing"), TEXT("Pilgrim's Crossing"), false, -6400.0, -5600.0);
	SpawnLandmark(TEXT("Pilgrim's Crossing"), TEXT("shrine"), -6400.0, -5600.0, NAME_None, TEXT("Grace_PilgrimsCrossing"));
	SpawnIdol(TEXT("Grace_Mossroot"),         TEXT("Mossroot Waystone"),  false, -17800.0, 2500.0);
	SpawnLandmark(TEXT("Mossroot Waystone"),  TEXT("shrine"), -17800.0, 2500.0, NAME_None, TEXT("Grace_Mossroot"));
	SpawnIdol(TEXT("Grace_AscentOverlook"),   TEXT("Ascent Overlook"),    false, 6200.0,   6200.0);
	SpawnLandmark(TEXT("Ascent Overlook"),    TEXT("shrine"), 6200.0,   6200.0, NAME_None, TEXT("Grace_AscentOverlook"));

	// Clean map pins for the 2 new mini-bosses (distinct short names!)
	SpawnLandmark(TEXT("Pale Blade"),      TEXT("boss"), -17200.0, 2200.0, TEXT("MossrootBlade"));
	SpawnLandmark(TEXT("Ashbound Knight"), TEXT("boss"),   6800.0, 6800.0, TEXT("CitadelKnight"));

	// Subtle drifting amber ember wisps near shrines (NO blocky deer/cows!)
	for (int32 I = 0; I < 24; ++I)
	{
		const FSiteDef& Site = Sites[I % 5];
		const double A = (I * 1.618) * 2.0 * PI;
		const double R = Rng.FRandRange(450.0, 1850.0);
		const double MX = Site.Pos.X + FMath::Cos(A) * R;
		const double MY = Site.Pos.Y + FMath::Sin(A) * R;
		AAshboundWildlife* Wisp = World->SpawnActor<AAshboundWildlife>(FVector(MX, MY, SampleHeight(MX, MY) + 120.0), FRotator::ZeroRotator);
		if (Wisp) { Wisp->bMoth = true; Wisp->RoamRadius = 420.0f; }
	}

	// 11b. 22 LIVING ENEMY GUARDS ACROSS 8 CAMPS & PATROL POSTS (BP_AshboundDummy)
	struct FEnemySpawnDef
	{
		const TCHAR* Label;
		double X;
		double Y;
		float Yaw;
		ECombatAIStyle Style;
		float Scale;
		float Health;
	};
	const FEnemySpawnDef PatrolGuards[] = {
		// Pilgrim's Crossing camp (-6400, -5600) — 2 guards
		{ TEXT("Pilgrim_Guard_01"),  -6120.0, -5360.0, -135.0f, ECombatAIStyle::Duelist,   1.00f, 105.0f },
		{ TEXT("Pilgrim_Guard_02"),  -6680.0, -5180.0,  -45.0f, ECombatAIStyle::Aggressor, 1.06f, 118.0f },
		// Mossroot Forest outpost (-17800, 2500) — 2 guards
		{ TEXT("Mossroot_Guard_01"), -17420.0, 2420.0,  160.0f, ECombatAIStyle::Duelist,   1.02f, 112.0f },
		{ TEXT("Mossroot_Guard_02"), -17960.0, 2880.0,  -75.0f, ECombatAIStyle::Sentinel,  1.10f, 138.0f },
		// Grove Approach (-7000, 5400) — 2 guards
		{ TEXT("Grove_Guard_01"),    -6780.0,  5160.0,  -48.0f, ECombatAIStyle::Duelist,   1.00f, 115.0f },
		{ TEXT("Grove_Guard_02"),    -7280.0,  5660.0, -120.0f, ECombatAIStyle::Duelist,   1.04f, 122.0f },
		// Foundry Approach (6600, -6400) — 3 guards
		{ TEXT("Foundry_Guard_01"),   6340.0, -6140.0,  135.0f, ECombatAIStyle::Aggressor, 1.05f, 125.0f },
		{ TEXT("Foundry_Guard_02"),   6900.0, -6180.0,  175.0f, ECombatAIStyle::Aggressor, 1.08f, 132.0f },
		{ TEXT("Foundry_Guard_03"),   6680.0, -6780.0,   95.0f, ECombatAIStyle::Sentinel,  1.12f, 150.0f },
		// Citadel Staircase (6200, 6200 & 9200, 9600) — 3 guards
		{ TEXT("Citadel_Guard_01"),   6480.0,  6460.0, -135.0f, ECombatAIStyle::Sentinel,  1.10f, 142.0f },
		{ TEXT("Citadel_Guard_02"),   8980.0,  9340.0, -130.0f, ECombatAIStyle::Duelist,   1.04f, 130.0f },
		{ TEXT("Citadel_Guard_03"),   9480.0,  9840.0, -145.0f, ECombatAIStyle::Sentinel,  1.12f, 148.0f },
		// Refuge Outer Watch (-9200, -7800) — 2 scouts
		{ TEXT("Refuge_Scout_01"),   -9060.0, -7640.0, -138.0f, ECombatAIStyle::Duelist,   0.96f,  95.0f },
		{ TEXT("Refuge_Scout_02"),   -9420.0, -7960.0,  -42.0f, ECombatAIStyle::Aggressor, 0.99f, 102.0f },
		// Cinder Bridge Watch (9200, -8200) — 4 guards
		{ TEXT("Bridge_Guard_01"),    8980.0, -8040.0,  135.0f, ECombatAIStyle::Aggressor, 1.06f, 128.0f },
		{ TEXT("Bridge_Guard_02"),    9420.0, -7960.0,  165.0f, ECombatAIStyle::Duelist,   1.04f, 122.0f },
		{ TEXT("Bridge_Guard_03"),    9140.0, -8560.0,   75.0f, ECombatAIStyle::Sentinel,  1.12f, 148.0f },
		{ TEXT("Bridge_Guard_04"),    9540.0, -8340.0, -160.0f, ECombatAIStyle::Aggressor, 1.08f, 135.0f },
		// Ashford Ruins (-3200, -8400) — 4 guards
		{ TEXT("Ashford_Guard_01"),  -2980.0, -8180.0,  -45.0f, ECombatAIStyle::Duelist,   1.02f, 114.0f },
		{ TEXT("Ashford_Guard_02"),  -3440.0, -8080.0,   25.0f, ECombatAIStyle::Aggressor, 1.05f, 124.0f },
		{ TEXT("Ashford_Guard_03"),  -3120.0, -8760.0,   95.0f, ECombatAIStyle::Sentinel,  1.10f, 142.0f },
		{ TEXT("Ashford_Guard_04"),  -3520.0, -8640.0,  140.0f, ECombatAIStyle::Duelist,   1.00f, 110.0f },
	};
	FActorSpawnParameters EnemySP;
	EnemySP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	int32 SpawnedGuards = 0;
	for (const FEnemySpawnDef& ED : PatrolGuards)
	{
		AAshboundEnemy* Guard = World->SpawnActor<AAshboundEnemy>(
			DummyBP->GeneratedClass, FVector(ED.X, ED.Y, SampleHeight(ED.X, ED.Y) + 102.0), FRotator(0.0f, ED.Yaw, 0.0f), EnemySP);
		if (!Guard)
		{
			UE_LOG(LogTemp, Error, TEXT("[MSWorld] Guard spawn failed: %s"), ED.Label);
			continue;
		}
		Guard->SetActorLabel(ED.Label);
		Guard->bWorldEnemy = true;
		Guard->PatrolLeashRadius = 2400.0f;
		if (USkeletalMeshComponent* MC = Guard->GetMesh())
		{
			MC->SetRelativeScale3D(FVector(ED.Scale));
		}
		if (UPostureComponent* P = Guard->GetPostureComponent())
		{
			P->MaxHealth = ED.Health;
		}
		if (UCombatAIComponent* AI = Guard->GetCombatAIComponent())
		{
			AI->bIsFeelGauntletDummy = false;
			AI->bAwaitEncounterActivation = false;
			AI->CombatStyle = ED.Style;
			AI->AggroRange = 1350.0f;
		}
		++SpawnedGuards;
	}
	UE_LOG(LogTemp, Display, TEXT("[MSWorld] Spawned %d living camp/patrol guards across 8 locations"), SpawnedGuards);

	// 11c. 12 TREASURE CHESTS & GLOWING RELIC PICKUPS (AAshboundExplorationReward)
	struct FRewardDef
	{
		FName Id;
		const TCHAR* Title;
		const TCHAR* Desc;
		bool bChest;
		double X;
		double Y;
		float Yaw;
		int32 Ash;
		int32 BonusGourds;
		int32 BonusEmblems;
		bool bRefill;
	};
	const FRewardDef Rewards[] = {
		{ TEXT("Chest_RefugeForge"),     TEXT("Blacksmith's Supply Chest"), TEXT("Refuge smithing cache. +250 Ash • Consumables Refilled."), true,  ForgeX + 180.0, ForgeY + 280.0,  35.0f, 250, 0, 0, true  },
		{ TEXT("Chest_PilgrimsCamp"),    TEXT("Pilgrim's Flask Cache"),     TEXT("A sacred vessel lies within. +1 Max Flask Charge • +200 Ash."), true, -6040.0, -5820.0, -25.0f, 200, 1, 0, false },
		{ TEXT("Chest_Mossroot"),        TEXT("Mossroot Armament Chest"),   TEXT("Forged iron kunai pouch. +3 Max Kunai/Emblems • +300 Ash."), true, -18080.0, 2240.0,  55.0f, 300, 0, 3, false },
		{ TEXT("Relic_Crossroads"),      TEXT("Crypt Ember Memory"),        TEXT("Echoes of the Ruined Gate wardens. +400 Ash."), false, Xr.X - 1220.0, Xr.Y + 860.0, 0.0f, 400, 0, 0, false },
		{ TEXT("Chest_FoundryCache"),    TEXT("Cinder Ash Cache"),          TEXT("Tempered gourd shard. +1 Max Flask Charge • +450 Ash."), true, 6980.0, -6580.0, 145.0f, 450, 1, 0, false },
		{ TEXT("Chest_CitadelOverlook"), TEXT("Citadel Vanguard Chest"),    TEXT("Regent's war chest. +4 Max Kunai/Emblems • +500 Ash."), true, 6540.0, 5860.0, -40.0f, 500, 0, 4, false },
		{ TEXT("Relic_GroveLog"),        TEXT("Hollow Grove Echo"),         TEXT("A lingering ember tucked by mossy timber. +350 Ash • Consumables Refilled."), false, -7480.0, 5940.0, 0.0f, 350, 0, 0, true },
		{ TEXT("Chest_Graveyard"),       TEXT("Graveyard Reliquary"),       TEXT("Offerings left for the fallen. +300 Ash."), true, Ref.X - 1680.0, Ref.Y - 460.0, 82.0f, 300, 0, 0, false },
		// 4 new treasure chests & relics across new camps & mini-boss routes!
		{ TEXT("Chest_CinderBridge"),    TEXT("Bridge Watch Strongbox"),    TEXT("Smuggled iron blades. +4 Max Kunai • +420 Ash."), true, 9560.0, -8260.0, -110.0f, 420, 0, 4, false },
		{ TEXT("Chest_AshfordRuins"),    TEXT("Ashford Reliquary Chest"),   TEXT("Lost pilgrim's gourd. +1 Max Flask Charge • +380 Ash."), true, -2920.0, -8640.0, 42.0f, 380, 1, 0, false },
		{ TEXT("Relic_CitadelSteps"),    TEXT("Hollow Regent's Echo"),      TEXT("A blazing memory on the ascent. +550 Ash • Consumables Refilled."), false, 9850.0, 10150.0, 0.0f, 550, 0, 0, true },
		{ TEXT("Chest_GroveSanctum"),    TEXT("Mossroot Relic Chest"),      TEXT("Warden's travel coffer. +480 Ash • Consumables Refilled."), true, -16750.0, 2650.0, -65.0f, 480, 0, 0, true },
	};
	int32 SpawnedRewards = 0;
	for (const FRewardDef& RD : Rewards)
	{
		AAshboundExplorationReward* Reward = World->SpawnActor<AAshboundExplorationReward>(
			FVector(RD.X, RD.Y, SampleHeight(RD.X, RD.Y) + 42.0), FRotator(0.0f, RD.Yaw, 0.0f), EnemySP);
		if (!Reward) { continue; }
		Reward->SetActorLabel(RD.Id.ToString());
		Reward->RewardId = RD.Id;
		Reward->RewardTitle = FText::FromString(RD.Title);
		Reward->RewardDescription = FText::FromString(RD.Desc);
		Reward->bIsTreasureChest = RD.bChest;
		Reward->AshReward = RD.Ash;
		Reward->BonusMaxGourds = RD.BonusGourds;
		Reward->BonusMaxEmblems = RD.BonusEmblems;
		Reward->bRefillConsumables = RD.bRefill;
		++SpawnedRewards;
	}
	UE_LOG(LogTemp, Display, TEXT("[MSWorld] Spawned %d treasure chests & glowing relic pickups"), SpawnedRewards);

	// 12. 3 MINI-BOSSES + 3 UNIQUE PARAGON MAIN BOSSES + FULL-VALLEY STATIC NAVMESH
	struct FBossSite
	{
		FVector2D P;
		float Z;
		const TCHAR* Id;
		const TCHAR* Name;
		ECombatAIStyle Style;
		float Scale;
		float Health;
		int32 Bonus;
		const TCHAR* SkinMesh;
		const TCHAR* AnimBPPath;
	};
	const FBossSite Bosses[] = {
		{ Xr + FVector2D(280.0, 260.0), Sites[1].Z, TEXT("CrossroadsWarden"), TEXT("GATEKEEPER MALAKOR"),
			ECombatAIStyle::Duelist, 1.04f, 210.0f, 450,
			TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Skins/Tier_1/Sevarog_Red/Meshes/SevarogBloodred.SevarogBloodred"), nullptr },
		{ FVector2D(-17200.0, 2200.0), static_cast<float>(SampleHeight(-17200.0, 2200.0)), TEXT("MossrootBlade"), TEXT("KAELEN, PALE BLADE"),
			ECombatAIStyle::Duelist, 1.12f, 235.0f, 520,
			TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Meshes/KwangAlbino.KwangAlbino"),
			TEXT("/Game/Ashbound/Animations/Kwang/ABP_Kwang") },
		{ FVector2D(6800.0, 6800.0), static_cast<float>(SampleHeight(6800.0, 6800.0)), TEXT("CitadelKnight"), TEXT("SER ALDRIC, ASHBOUND KNIGHT"),
			ECombatAIStyle::Aggressor, 1.18f, 255.0f, 680,
			TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/Novaborn/Meshes/Greystone_Novaborn.Greystone_Novaborn"),
			TEXT("/Game/Ashbound/Animations/Greystone/ABP_Greystone") },
		{ Gr, Sites[2].Z, TEXT("GroveGuardian"), TEXT("VAEL, FROSTBLADE RONIN"),
			ECombatAIStyle::Duelist, 1.22f, 260.0f, 650,
			TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Skins/Tier2/Kwang_Manbun_Zombie/Meshes/KwangFrostwalker.KwangFrostwalker"),
			TEXT("/Game/Ashbound/Animations/Kwang/ABP_Kwang") },
		{ Fn, Sites[3].Z, TEXT("FoundryGuardian"), TEXT("ORUN, DRAGONLORD OF ASH"),
			ECombatAIStyle::Aggressor, 1.30f, 320.0f, 1050,
			TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/Dragonlord/Meshes/Greystone_Dragonlord.Greystone_Dragonlord"),
			TEXT("/Game/Ashbound/Animations/Greystone/ABP_Greystone") },
		{ Ct, Sites[4].Z, TEXT("CitadelGuardian"), TEXT("ITHREN, THE HOLLOW REGENT"),
			ECombatAIStyle::Sentinel, 1.28f, 360.0f, 1600,
			TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Skins/Tier_1/Sevarog_Chronos/Meshes/SevarogChronos.SevarogChronos"), nullptr },
	};
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FBossSite& BS : Bosses)
	{
		AAshboundBossCharacter* Boss = World->SpawnActor<AAshboundBossCharacter>(
			BossBP->GeneratedClass, FVector(BS.P.X, BS.P.Y, SampleHeight(BS.P.X, BS.P.Y) + 125.0f), FRotator(0.0f, -135.0f, 0.0f), SP);
		if (!Boss) { UE_LOG(LogTemp, Error, TEXT("[MSWorld] Boss spawn failed: %s"), BS.Id); return 1; }
		Boss->SetActorLabel(BS.Name);
		Boss->BossDisplayName = FText::FromString(BS.Name);
		Boss->bUseArenaStoryEffects = false;
		if (USkeletalMesh* Skin = LoadObject<USkeletalMesh>(nullptr, BS.SkinMesh))
		{
			if (USkeletalMeshComponent* MC = Boss->GetMesh())
			{
				MC->SetSkeletalMesh(Skin, true);
				MC->SetRelativeScale3D(FVector(BS.Scale));
				if (BS.AnimBPPath)
				{
					if (UBlueprint* AnimBP = LoadObject<UBlueprint>(nullptr, BS.AnimBPPath))
					{
						UAnimBlueprint* ABP = Cast<UAnimBlueprint>(AnimBP);
						if (ABP && ABP->GeneratedClass && ABP->TargetSkeleton == Skin->GetSkeleton())
						{
							MC->SetAnimInstanceClass(ABP->GeneratedClass);
						}
						else
						{
							UE_LOG(LogTemp, Warning, TEXT("[MSWorld] AnimBP %s skeleton mismatch or missing for %s; skipping AnimBP swap"), BS.AnimBPPath, BS.Id);
						}
					}
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[MSWorld] Boss skin missing for %s: %s"), BS.Id, BS.SkinMesh);
		}
		if (UPostureComponent* P = Boss->GetPostureComponent()) { P->MaxHealth = BS.Health; }
		if (UCombatAIComponent* AI = Boss->GetCombatAIComponent())
		{
			AI->CombatStyle = BS.Style;
			AI->bAwaitEncounterActivation = true;
		}
		AAshboundWorldEncounter* Enc = World->SpawnActor<AAshboundWorldEncounter>(FVector(BS.P.X, BS.P.Y, SampleHeight(BS.P.X, BS.P.Y) + 100.0f), FRotator::ZeroRotator, SP);
		if (!Enc)
		{
			UE_LOG(LogTemp, Error, TEXT("[MSWorld] Encounter spawn failed: %s"), BS.Id);
			return 1;
		}
		Enc->LinkedGuardian = Boss;
		Enc->GuardianId = BS.Id;
		Enc->BonusAsh = BS.Bonus;
	}

	// Single clean Static NavMesh bounds covering the full playable valley (all 8 camps, roads, Crossroads & 6 bosses/mini-bosses).
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		FNavigationSystem::AddNavigationSystemToWorld(*World, FNavigationSystemRunMode::EditorMode, nullptr, true, false);
		NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	}
	ANavMeshBoundsVolume* NavBoundsActor = World->SpawnActor<ANavMeshBoundsVolume>(FVector(-1000.0, 1000.0, 600.0), FRotator::ZeroRotator);
	if (NavBoundsActor && NavBoundsActor->GetBrushComponent())
	{
		NavBoundsActor->SetActorLabel(TEXT("AshboundValleyNavBounds"));
		SetValleyNavBrush(NavBoundsActor);
		NavBoundsActor->GetBrushComponent()->SetMobility(EComponentMobility::Movable);
		NavBoundsActor->SetActorLocation(FVector(0.0, 0.0, 600.0));
		NavBoundsActor->GetBrushComponent()->SetMobility(EComponentMobility::Static);
		NavBoundsActor->GetBrushComponent()->UpdateBounds();
	}

	// Ensure a real ARecastNavMesh actor exists BEFORE registering bounds & building so maxTiles > 0 and tiles save cleanly!
	auto CountRecastNavMeshes = [](UWorld* W) -> int32
	{
		int32 Count = 0;
		for (TActorIterator<ARecastNavMesh> It(W); It; ++It) { ++Count; }
		return Count;
	};
	if (CountRecastNavMeshes(World) == 0)
	{
		if (NavSys)
		{
			NavSys->GetDefaultNavDataInstance(FNavigationSystem::Create);
		}
		if (CountRecastNavMeshes(World) == 0)
		{
			ARecastNavMesh* SpawnedNav = World->SpawnActor<ARecastNavMesh>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (SpawnedNav)
			{
				SpawnedNav->SetActorLabel(TEXT("RecastNavMesh-Default"));
				if (NavSys)
				{
					NavSys->RequestRegistrationDeferred(*SpawnedNav);
				}
			}
		}
	}

	// Configure Dynamic RecastNavMesh so navigation always generates cleanly around every static mesh on load
	// (no stale 0-tile static NavMesh or red "NAVMESH NEEDS TO BE REBUILT" banner!).
	auto ConfigureStaticNavMesh = [](ARecastNavMesh* NavMesh)
	{
		if (!NavMesh) { return; }
		if (FBoolProperty* ForceProp = FindFProperty<FBoolProperty>(ARecastNavMesh::StaticClass(), TEXT("bForceRebuildOnLoad")))
		{
			ForceProp->SetPropertyValue_InContainer(NavMesh, true);
		}
		if (FFloatProperty* TileProp = FindFProperty<FFloatProperty>(ARecastNavMesh::StaticClass(), TEXT("TileSizeUU")))
		{
			TileProp->SetPropertyValue_InContainer(NavMesh, 4000.0f);
		}
		if (FEnumProperty* P = FindFProperty<FEnumProperty>(ARecastNavMesh::StaticClass(), TEXT("RuntimeGeneration")))
		{
			P->GetUnderlyingProperty()->SetIntPropertyValue(P->ContainerPtrToValuePtr<void>(NavMesh), static_cast<int64>(ERuntimeGenerationType::Dynamic));
		}
	};
	for (TActorIterator<ARecastNavMesh> It(World); It; ++It)
	{
		ConfigureStaticNavMesh(*It);
	}
	if (NavSys && NavBoundsActor)
	{
		NavSys->OnNavigationBoundsAdded(NavBoundsActor);
		NavSys->OnNavigationBoundsUpdated(NavBoundsActor);
		NavSys->Build();
	}
	else if (NavSys)
	{
		NavSys->Build();
	}
	else
	{
		FNavigationSystem::Build(*World);
	}
	int32 TotalNavActors = 0;
	int32 TotalNavTiles = 0;
	for (TActorIterator<ARecastNavMesh> It(World); It; ++It)
	{
		++TotalNavActors;
		ConfigureStaticNavMesh(*It);
		It->MarkPackageDirty();
		const int32 Tiles = It->GetNavMeshTilesCount();
		TotalNavTiles += Tiles;
		UE_LOG(LogTemp, Display, TEXT("[MSWorld] Dynamic NavMesh configured: %s -> %d tiles (bForceRebuildOnLoad=true)"), *It->GetName(), Tiles);
	}
	if (TotalNavActors == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MSWorld] WARNING: No RecastNavMesh actor found!"));
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("[MSWorld] Dynamic RecastNavMesh configured: Actors=%d InitialTiles=%d (rebuilds cleanly on load)"), TotalNavActors, TotalNavTiles);
	}

	// Safety edge walls preventing leaving the expanded 44k cliff rim
	AddAshboundFloorSupport(World, FVector(-43000, 0, 6000), FVector(500, 44000, 12000));
	AddAshboundFloorSupport(World, FVector( 43000, 0, 6000), FVector(500, 44000, 12000));
	AddAshboundFloorSupport(World, FVector(0, -43000, 6000), FVector(44000, 500, 12000));
	AddAshboundFloorSupport(World, FVector(0,  43000, 6000), FVector(44000, 500, 12000));

	World->GetWorldSettings()->DefaultGameMode = GameMode->GeneratedClass;
	FAssetRegistryModule::AssetCreated(World);
	const bool bSaved = SaveAssetPackage(World, true);
	World->DestroyWorld(false);
	UE_LOG(LogTemp, Display, TEXT("[MSWorld] Rebuild COMPLETE! Saved=%d"), bSaved ? 1 : 0);
	return bSaved ? 0 : 1;
}
