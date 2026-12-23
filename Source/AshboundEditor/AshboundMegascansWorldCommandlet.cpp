#include "AshboundMegascansWorldCommandlet.h"
#include "AshboundMapFloorHelpers.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/AshboundEnemy.h"
#include "AI/CombatAIComponent.h"
#include "Combat/PostureComponent.h"
#include "World/AshboundExploration.h"
#include "World/AshboundExplorationReward.h"
#include "World/AshboundWorldEncounter.h"
#include "World/AshboundWorldScenery.h"
#include "World/SculptorsIdol.h"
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
#include "Factories/TextureFactory.h"
#include "Factories/WorldFactory.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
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
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

namespace AshboundMSWorld
{
	static constexpr double HalfSize = 34000.0;
	static constexpr int32 GridRes = 200; // 3.4 m vertex spacing!
	static const FString MapPackage = TEXT("/Game/Ashbound/Maps/L_AshboundWorld");
	static const FString TerrainPackage = TEXT("/Game/Ashbound/World/SM_AshboundTerrain");
	static const FString GroundMatPackage = TEXT("/Game/Ashbound/World/M_AshboundWorldPBR");
	static const FString AtlasPackage = TEXT("/Game/Ashbound/Exploration/T_ExplorationAtlas");
	static const FString AtlasPngPath = TEXT("C:/Users/Jay/.gemini/antigravity/brain/a23acf65-6477-4c42-9496-4317cb23179f/scratch/world_build/T_ExplorationAtlas_New.png");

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
		{ TEXT("Refuge"),     TEXT("Ash Refuge"),     FVector2D(-12000.0, -11000.0),   0.0f, 2600.0f, TEXT("refuge"),     NAME_None },
		{ TEXT("Crossroads"), TEXT("Ruined Gate"),    FVector2D(     0.0,      0.0), 240.0f, 2400.0f, TEXT("crossroads"), NAME_None },
		{ TEXT("Grove"),      TEXT("Hollow Grove"),   FVector2D(-13500.0,  12500.0), 520.0f, 2700.0f, TEXT("boss"),       TEXT("GroveGuardian") },
		{ TEXT("Foundry"),    TEXT("Cinder Foundry"), FVector2D( 13500.0, -11500.0), -80.0f, 2800.0f, TEXT("boss"),       TEXT("FoundryGuardian") },
		{ TEXT("Citadel"),    TEXT("Hollow Citadel"), FVector2D( 12500.0,  13500.0), 980.0f, 2900.0f, TEXT("boss"),       TEXT("CitadelGuardian") },
	};

	static const TArray<TArray<FVector2D>>& GetRoads()
	{
		static const TArray<TArray<FVector2D>> Roads = {
			{ FVector2D(-12000, -11000), FVector2D(-9200, -7800), FVector2D(-6400, -5600), FVector2D(-3600, -2400), FVector2D(0, 0) },
			{ FVector2D(0, 0), FVector2D(-3400, 3200), FVector2D(-6800, 5200), FVector2D(-9600, 8800), FVector2D(-13500, 12500) },
			{ FVector2D(0, 0), FVector2D(3500, -2600), FVector2D(6200, -6400), FVector2D(9800, -8800), FVector2D(13500, -11500) },
			{ FVector2D(0, 0), FVector2D(2600, 3800), FVector2D(6200, 6200), FVector2D(8800, 9800), FVector2D(12500, 13500) },
			{ FVector2D(-12000, -11000), FVector2D(-16500, -4500), FVector2D(-17800, 2500), FVector2D(-16000, 8000), FVector2D(-13500, 12500) },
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
		const double RimT = SmoothStep(0.58, 0.98, Basin);
		const double RimRidge = 0.70 + 0.42 * FMath::Abs(Fbm(X / 4800.0 + 13.7, Y / 4800.0 + 4.9));
		H += RimT * RimT * 6200.0 * RimRidge;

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
		const FString ChosenPngPath = FPaths::FileExists(ProjectAtlasPath) ? ProjectAtlasPath : AtlasPngPath;
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *ChosenPngPath))
		{
			UE_LOG(LogTemp, Warning, TEXT("[MSWorld] Atlas PNG missing at %s (and fallback %s)"), *ProjectAtlasPath, *AtlasPngPath);
			return LoadObject<UTexture2D>(nullptr, *AtlasPackage);
		}
		UE_LOG(LogTemp, Display, TEXT("[MSWorld] Loading atlas PNG from %s"), *ChosenPngPath);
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
		UTexture* RoadD = LoadTex(TEXT("/Game/Ashbound/Imported/Polyhaven/mossy_cobblestone/T_mossy_cobblestone_Diffuse_1k"));
		UTexture* RoadN = LoadTex(TEXT("/Game/Ashbound/Imported/Polyhaven/mossy_cobblestone/T_mossy_cobblestone_nor_gl_1k"));
		UTexture* GrassD = LoadTex(TEXT("/Game/MS/Surfaces/Burnt_Grass_smlmnnn/T_Burnt_Grass_smlmnnn_D"));
		UTexture* GrassN = LoadTex(TEXT("/Game/MS/Surfaces/Burnt_Grass_smlmnnn/T_Burnt_Grass_smlmnnn_N"));
		UTexture* CliffD = LoadTex(TEXT("/Game/MS/Surfaces/Layered_Rock_Cliff_ubulehofw/T_Layered_Rock_Cliff_ubulehofw_D"));
		UTexture* CliffN = LoadTex(TEXT("/Game/MS/Surfaces/Layered_Rock_Cliff_ubulehofw/T_Layered_Rock_Cliff_ubulehofw_N"));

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

		UMaterialExpressionConstant* TileDivC = NewObject<UMaterialExpressionConstant>(Mat);
		TileDivC->R = 460.0f;
		UMaterialExpressionDivide* UVMain = NewObject<UMaterialExpressionDivide>(Mat);
		UVMain->A.Connect(0, WXY);
		UVMain->B.Connect(0, TileDivC);

		UMaterialExpressionConstant* TileRoadC = NewObject<UMaterialExpressionConstant>(Mat);
		TileRoadC->R = 540.0f;
		UMaterialExpressionDivide* UVRoad = NewObject<UMaterialExpressionDivide>(Mat);
		UVRoad->A.Connect(0, WXY);
		UVRoad->B.Connect(0, TileRoadC);

		UMaterialExpressionConstant* TileCliffC = NewObject<UMaterialExpressionConstant>(Mat);
		TileCliffC->R = 760.0f;
		UMaterialExpressionDivide* UVCliff = NewObject<UMaterialExpressionDivide>(Mat);
		UVCliff->A.Connect(0, WXY);
		UVCliff->B.Connect(0, TileCliffC);

		UMaterialExpressionVertexColor* VC = NewObject<UMaterialExpressionVertexColor>(Mat);

		Mat->GetExpressionCollection().AddExpression(WPos);
		Mat->GetExpressionCollection().AddExpression(WXY);
		Mat->GetExpressionCollection().AddExpression(TileDivC);
		Mat->GetExpressionCollection().AddExpression(UVMain);
		Mat->GetExpressionCollection().AddExpression(TileRoadC);
		Mat->GetExpressionCollection().AddExpression(UVRoad);
		Mat->GetExpressionCollection().AddExpression(TileCliffC);
		Mat->GetExpressionCollection().AddExpression(UVCliff);
		Mat->GetExpressionCollection().AddExpression(VC);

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

		// Sample diffuse layers (paired with normal availability)
		UMaterialExpressionTextureSample* DSoil = MakeTex(SoilD, UVMain, false);
		UMaterialExpressionTextureSample* DRoad = bHasRoad ? MakeTex(RoadD, UVRoad, false) : nullptr;
		UMaterialExpressionTextureSample* DGrass = bHasGrass ? MakeTex(GrassD, UVMain, false) : nullptr;
		UMaterialExpressionTextureSample* DCliff = bHasCliff ? MakeTex(CliffD, UVCliff, false) : nullptr;

		// Tint moss/grass darker moody olive & ash deeper charcoal so the world looks Souls-like!
		UMaterialExpressionConstant3Vector* AshTint = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		AshTint->Constant = FLinearColor(0.28f, 0.24f, 0.23f);
		UMaterialExpressionMultiply* AshD = NewObject<UMaterialExpressionMultiply>(Mat);
		AshD->A.Connect(0, DSoil);
		AshD->B.Connect(0, AshTint);
		Mat->GetExpressionCollection().AddExpression(AshTint);
		Mat->GetExpressionCollection().AddExpression(AshD);

		// Subtle organic road cobblestone blend (70% damp earth/soil + 30% mossy stones — NOT a giant brick parking lot!)
		UMaterialExpressionConstant* RoadMix = NewObject<UMaterialExpressionConstant>(Mat);
		RoadMix->R = 0.48f;
		UMaterialExpressionMultiply* RoadMask = NewObject<UMaterialExpressionMultiply>(Mat);
		RoadMask->A.Connect(1, VC);
		RoadMask->B.Connect(0, RoadMix);
		Mat->GetExpressionCollection().AddExpression(RoadMix);
		Mat->GetExpressionCollection().AddExpression(RoadMask);

		UMaterialExpression* Col = DSoil;
		if (bHasGrass)
		{
			UMaterialExpressionConstant3Vector* MossTint = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			MossTint->Constant = FLinearColor(0.55f, 0.72f, 0.48f);
			UMaterialExpressionMultiply* MossD = NewObject<UMaterialExpressionMultiply>(Mat);
			MossD->A.Connect(0, DGrass);
			MossD->B.Connect(0, MossTint);
			Mat->GetExpressionCollection().AddExpression(MossTint);
			Mat->GetExpressionCollection().AddExpression(MossD);
			Col = Lerp3(Col, 0, MossD, 0, VC, 2);
		}
		Col = Lerp3(Col, 0, AshD, 0, VC, 3);
		if (bHasRoad)  { Col = Lerp3(Col, 0, DRoad, 0, RoadMask, 0); }
		if (bHasCliff) { Col = Lerp3(Col, 0, DCliff, 0, VC, 4); }

		// Rich dark damp Souls-like macro tint (kills washed-out desert tan!)
		UMaterialExpressionConstant3Vector* MoodTint = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		MoodTint->Constant = FLinearColor(0.32f, 0.35f, 0.33f);
		UMaterialExpressionMultiply* FinalCol = NewObject<UMaterialExpressionMultiply>(Mat);
		FinalCol->A.Connect(0, Col);
		FinalCol->B.Connect(0, MoodTint);
		Mat->GetExpressionCollection().AddExpression(MoodTint);
		Mat->GetExpressionCollection().AddExpression(FinalCol);

		Mat->GetEditorOnlyData()->BaseColor.Connect(0, FinalCol);

		// Blend normal maps across the same paired vertex channels and normalize
		UMaterialExpressionTextureSample* NSoil = MakeTex(SoilN, UVMain, true);
		UMaterialExpression* Norm = NSoil;
		if (bHasGrass) { Norm = Lerp3(Norm, 0, MakeTex(GrassN, UVMain, true), 0, VC, 2); }
		if (bHasRoad)  { Norm = Lerp3(Norm, 0, MakeTex(RoadN, UVRoad, true), 0, VC, 1); }
		if (bHasCliff) { Norm = Lerp3(Norm, 0, MakeTex(CliffN, UVCliff, true), 0, VC, 4); }
		UMaterialExpressionNormalize* NormOut = NewObject<UMaterialExpressionNormalize>(Mat);
		NormOut->VectorInput.Connect(0, Norm);
		Mat->GetExpressionCollection().AddExpression(NormOut);
		Mat->GetEditorOnlyData()->Normal.Connect(0, NormOut);

		// Grounded dry matte roughness + subtle specular (zero mirror leg reflections or lantern glare blobs!)
		UMaterialExpressionConstant* RoughGround = NewObject<UMaterialExpressionConstant>(Mat);
		RoughGround->R = 0.96f;
		UMaterialExpressionConstant* RoughRoad = NewObject<UMaterialExpressionConstant>(Mat);
		RoughRoad->R = 0.94f;
		UMaterialExpressionConstant* LowSpec = NewObject<UMaterialExpressionConstant>(Mat);
		LowSpec->R = 0.14f;
		Mat->GetExpressionCollection().AddExpression(RoughGround);
		Mat->GetExpressionCollection().AddExpression(RoughRoad);
		Mat->GetExpressionCollection().AddExpression(LowSpec);
		UMaterialExpressionLinearInterpolate* FinalRough = Lerp3(RoughGround, 0, RoughRoad, 0, VC, 1);
		Mat->GetEditorOnlyData()->Roughness.Connect(0, FinalRough);
		Mat->GetEditorOnlyData()->Specular.Connect(0, LowSpec);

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

				const double GroveD = FVector2D::Distance(P, FVector2D(-13500.0, 12500.0));
				const double MossW = FMath::Clamp(
					(1.0 - SmoothStep(5000.0, 21000.0, GroveD)) * 0.85
					+ 0.35 * (Fbm(WX / 6500.0 - 5.1, WY / 6500.0 + 2.2) * 0.5 + 0.5),
					0.0, 1.0);

				const double FoundryD = FVector2D::Distance(P, FVector2D(13500.0, -11500.0));
				const double AshW = FMath::Clamp(
					(1.0 - SmoothStep(4500.0, 18500.0, FoundryD)) * 0.96
					+ 0.18 * FMath::Max(0.0, Fbm(WX / 4500.0 + 9.0, WY / 4500.0 - 6.0)),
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
		if (UCubeBuilder* Cube = NewObject<UCubeBuilder>(Nav))
		{
			Cube->X = 42000.0f;
			Cube->Y = 42000.0f;
			Cube->Z = 5600.0f;
			Cube->Build(Nav->GetWorld(), Nav);
		}
		if (UBrushComponent* Brush = Nav->GetBrushComponent())
		{
			Brush->SetCollisionProfileName(TEXT("NoCollision"));
		}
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
			const FString Key = FString::Printf(TEXT("%s|%d|%d|%d|%p"), MeshPath, bCollision ? 1 : 0, bCastShadow ? 1 : 0, EndCull, MatOverride);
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
				PL->SetMobility(EComponentMobility::Static);
				PL->SetLightColor(Color);
				PL->SetIntensityUnits(ELightUnits::Candelas);
				PL->SetIntensity(FMath::Min(Intensity * 0.045f, 180.0f)); // Warm soft Souls-like glow (never blinding white!)
				PL->SetAttenuationRadius(Radius);
				PL->SetCastShadows(false);
				PL->SetSoftSourceRadius(28.0f);
				PL->SetSpecularScale(0.22f);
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

	static void BuildMedievalCottage(FSceneryBuilder& S, double CX, double CY, float YawDeg)
	{
		// Solid 360-degree thick medieval stone keep/ruin (zero gaps, zero 1-sided walls, zero white shards!)
		const double BaseZ = SampleHeight(CX, CY) - 38.0;
		const FRotator Rot(0.0f, YawDeg, 0.0f);
		const FQuat Q = Rot.Quaternion();
		const TCHAR* StoneW = TEXT("/Game/Megascans/3D_Assets/StoneWall/SM_StoneWall");
		const TCHAR* MossW = TEXT("/Game/Megascans/3D_Assets/MossyStoneWallB/SM_MossyStoneWallB");
		const TCHAR* RuinWin = TEXT("/Game/MS/3D/Modular_Church_Ruin_Stone_Window_xjsiabp/SM_Modular_Church_Ruin_Stone_Window_xjsiabp_00_N1");
		const TCHAR* RuinDoor = TEXT("/Game/MS/3D/Modular_Church_Ruin_Stone_Door_xjvibecga/SM_Modular_Church_Ruin_Stone_Door_xjvibecga_00_N1");
		const TCHAR* IvyMesh = TEXT("/Game/Megascans/3D_Plants/EnglishIvy/SM_EnglishIvy_00");

		auto PlaceLocal = [&](const TCHAR* Mesh, const FVector& LocalPos, float LocalYaw, const FVector& Scale, double Sink = 28.0, bool bCol = true)
		{
			const FVector WP = FVector(CX, CY, BaseZ) + Q.RotateVector(LocalPos);
			S.Add(Mesh, FTransform(Q * FRotator(0.0f, LocalYaw, 0.0f).Quaternion(), WP, Scale), bCol, true, 0, 0, Sink);
		};

		// Tightly enclosed 4-sided stone ruin sanctuary with Gothic doorway, window & hanging ivy
		PlaceLocal(RuinDoor, FVector(   0, -180, 0),   0.0f, FVector(1.30f, 1.30f, 1.25f));
		PlaceLocal(StoneW,   FVector(   0,  180, 0), 180.0f, FVector(1.55f, 1.35f, 1.35f));
		PlaceLocal(RuinWin,  FVector(-210,    0, 0),  90.0f, FVector(1.25f, 1.30f, 1.25f));
		PlaceLocal(RuinWin,  FVector( 210,    0, 0), -90.0f, FVector(1.25f, 1.30f, 1.25f));
		PlaceLocal(MossW,    FVector(-225, -185, 0),  35.0f, FVector(1.20f, 1.15f, 1.05f));
		PlaceLocal(MossW,    FVector( 225, -185, 0), -35.0f, FVector(1.20f, 1.15f, 1.05f));
		PlaceLocal(IvyMesh,  FVector(-215, -100, 120), 90.0f, FVector(1.45f), 0.0, false);

		// Clean wrought-iron lantern beside the doorway (warm inviting glow, zero white doorway blowout!)
		const FVector LP = FVector(CX, CY, BaseZ) + Q.RotateVector(FVector(135, -245, 0));
		S.AddOnTerrain(TEXT("/Game/Meshes/Lantern/SM_ManMade_Lantern_01"), LP.X, LP.Y, YawDeg, FVector(0.95f), true, true, 0, 20000, 10.0);
		S.AddLanternLight(LP.X, LP.Y, 175.0, FLinearColor(1.0f, 0.56f, 0.20f), 1400.0f, 850.0f);

		// Barrels beside entrance
		const FVector BP = FVector(CX, CY, BaseZ) + Q.RotateVector(FVector(-165, -255, 0));
		S.Add(TEXT("/Game/Megascans/3D_Assets/WoodenBarrelB/SM_WoodenBarrelB"), FTransform(Q, BP, FVector(1.05f)), true, true, 0, 16000, 12.0);
	}

	static void BuildLanternPost(FSceneryBuilder& S, double X, double Y, FLinearColor LightCol, float Intensity, float Radius)
	{
		S.AddOnTerrain(TEXT("/Game/Meshes/Lantern/SM_ManMade_Lantern_01"), X, Y, static_cast<float>(FMath::Sin(X * 0.01) * 180.0), FVector(1.05f), true, true, 0, 22000, 8.0);
		S.AddLanternLight(X, Y, 210.0, LightCol, Intensity, Radius);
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
	if (FPackageName::DoesPackageExist(MapPackage)) { MapPkg->FullyLoad(); }
	UWorldFactory* WF = NewObject<UWorldFactory>();
	WF->WorldType = EWorldType::Inactive;
	WF->bInformEngineOfWorld = true;
	WF->bCreateWorldPartition = false;
	UWorld* World = Cast<UWorld>(WF->FactoryCreateNew(UWorld::StaticClass(), MapPkg, TEXT("L_AshboundWorld"), RF_Public | RF_Standalone, nullptr, GWarn));
	if (!World) { return 1; }

	// 1. Spawn sculpted PBR terrain mesh
	AStaticMeshActor* TerrainActor = World->SpawnActor<AStaticMeshActor>(FVector::ZeroVector, FRotator::ZeroRotator);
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
	const TCHAR* Chains = TEXT("/Game/MS/3D/Pile_Of_Chains_uc1ufamhx/SM_Pile_Of_Chains_uc1ufamhx_01_N1");
	const TCHAR* Skull = TEXT("/Game/MS/3D/Skull_wk5iect/SM_Skull_wk5iect_00_N1");
	const TCHAR* FogCard = TEXT("/Game/CustomAssets/FX/FogCards/SM_FogCard_01_N1");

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
		TEXT("/Game/Megascans/3D_Assets/ForestRootsA/SM_ForestRootsA"),
	};
	const TCHAR* Grass[] = {
		TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_01_N1"),
		TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_02_N1"),
		TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/SM_Dry_Grass_tbbqejqr_03_N1"),
		TEXT("/Game/Megascans/3D_Plants/DryPlantSetA/SM_DryPlantSet_V1"),
		TEXT("/Game/Megascans/3D_Plants/DryPlantSetA/SM_DryPlantSet_V2"),
		TEXT("/Game/Megascans/3D_Plants/DryPlantSetA/SM_DryPlantSet_V3"),
	};
	const TCHAR* Ferns[] = {
		TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_00"),
		TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_01"),
		TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_02"),
		TEXT("/Game/Megascans/3D_Plants/GroundCoverA/SM_GroundCover_02"),
		TEXT("/Game/Megascans/3D_Plants/GroundCoverA/SM_GroundCover_03"),
		TEXT("/Game/Megascans/3D_Plants/MattedPratia/SM_MattedPratia_00"),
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
		TEXT("/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_00"),
		TEXT("/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_02"),
	};

	const FLinearColor WarmLantern(1.0f, 0.62f, 0.24f);
	const FLinearColor GroveMist(0.28f, 0.90f, 0.62f);
	const FLinearColor FoundryFire(1.0f, 0.34f, 0.08f);
	const FLinearColor CitadelGold(0.84f, 0.72f, 1.0f);

	// 2. ASH REFUGE (Spawn Medieval Village — REAL modular stone/timber cottages!)
	const FVector2D Ref = Sites[0].Pos;
	BuildMedievalCottage(S, Ref.X - 1050, Ref.Y - 1250, 32.0f);
	BuildMedievalCottage(S, Ref.X + 750,  Ref.Y - 1350, -28.0f);
	BuildMedievalCottage(S, Ref.X - 1650, Ref.Y + 450,  78.0f);
	BuildMedievalCottage(S, Ref.X + 1450, Ref.Y + 250, -108.0f);
	BuildMedievalCottage(S, Ref.X - 950,  Ref.Y + 1450, 148.0f);
	BuildMedievalCottage(S, Ref.X + 850,  Ref.Y + 1450, -155.0f);

	// Village well + blacksmith forge + signpost (clean PBR cobblestone terrain without Z-fighting slabs!)
	S.AddOnTerrain(WellCrank, Ref.X + 120, Ref.Y - 160, 25.0f, FVector(1.25f), true, true, 0, 0, 10.0);
	S.AddOnTerrain(TownSign, Ref.X + 620, Ref.Y + 560, 40.0f, FVector(1.2f), true, true, 0, 0, 8.0);
	S.AddOnTerrain(Furnace, Ref.X - 580, Ref.Y - 720, 45.0f, FVector(1.1f), true, true, 0, 0, 10.0);
	S.AddOnTerrain(AnvilA, Ref.X - 420, Ref.Y - 560, 12.0f, FVector(1.1f), true, true, 0, 0, 4.0);
	S.AddOnTerrain(Wheelbarrow, Ref.X + 620, Ref.Y - 680, -35.0f, FVector(1.0f), true, true, 0, 18000, 4.0);
	S.AddLanternLight(Ref.X - 520, Ref.Y - 640, 160.0, FoundryFire, 4200.0f, 1100.0f);

	// Hero framing Gothic Arch right along the exit road facing NE toward Hollow Citadel!
	S.AddOnTerrain(ArchGothic, Ref.X + 1850, Ref.Y + 1850, -45.0f, FVector(2.2f), true, true, 0, 0, 30.0);
	BuildLanternPost(S, Ref.X + 1500, Ref.Y + 2100, WarmLantern, 3600.0f, 1300.0f);
	BuildLanternPost(S, Ref.X + 2150, Ref.Y + 1550, WarmLantern, 3600.0f, 1300.0f);

	// Perimeter low mossy village stone walls & small graveyard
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
	for (int32 I = 0; I < 6; ++I)
	{
		S.AddOnTerrain((I & 1) ? GraveA : GraveB, Ref.X - 1850 + I * 190.0, Ref.Y - 650 + (I % 2) * 240.0, Rng.FRandRange(-20, 20), FVector(1.1f), true, true, 0, 18000, 6.0);
	}

	// 3. RUINED GATE (Crossroads — freestanding 360° Gothic arches & columns, zero floating half-arches!)
	const FVector2D Xr = Sites[1].Pos;
	for (int32 I = 0; I < 4; ++I)
	{
		const float A = (I * 90.0f + 45.0f);
		const double Rad = FMath::DegreesToRadians(A);
		S.AddOnTerrain(ArchGothic, Xr.X + FMath::Cos(Rad) * 1450.0, Xr.Y + FMath::Sin(Rad) * 1450.0, A + 90.0f, FVector(1.95f), true, true, 0, 0, 48.0);
		S.AddOnTerrain(RomanCol, Xr.X + FMath::Cos(Rad) * 1920.0, Xr.Y + FMath::Sin(Rad) * 1920.0, A, FVector(1.65f), true, true, 0, 0, 42.0);
		BuildLanternPost(S, Xr.X + FMath::Cos(Rad) * 1150.0, Xr.Y + FMath::Sin(Rad) * 1150.0, WarmLantern, 3200.0f, 1300.0f);
	}
	S.AddOnTerrain(TownSign, Xr.X + 480, Xr.Y - 460, 135.0f, FVector(1.25f), true, true, 0, 0, 8.0);
	S.AddOnTerrain(StoneCoffin, Xr.X - 1100, Xr.Y + 950, 28.0f, FVector(1.25f), true, true, 0, 0, 12.0);
	S.AddOnTerrain(RuinWall, Xr.X - 1750, Xr.Y - 900, 62.0f, FVector(1.8f), true, true, 0, 0, 24.0);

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
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) + 45.0f) < 32.0f) { continue; } // Keep entrance open!
		const double PX = Gr.X + FMath::Cos(Ang) * 2150.0;
		const double PY = Gr.Y + FMath::Sin(Ang) * 2150.0;
		S.AddOnTerrain((I & 1) ? RomanCol : ArchGothic, PX, PY, FMath::RadiansToDegrees(Ang) + 90.0f, FVector((I & 1) ? 1.85f : 1.75f), true, true, 0, 0, 28.0);
		S.AddOnTerrain(Ivy[I % UE_ARRAY_COUNT(Ivy)], PX, PY, FMath::RadiansToDegrees(Ang), FVector(1.9f), false, false, 6000, 14000, 0.0);
		if ((I % 2) == 0)
		{
			BuildLanternPost(S, Gr.X + FMath::Cos(Ang) * 1650.0, Gr.Y + FMath::Sin(Ang) * 1650.0, GroveMist, 4800.0f, 1500.0f);
		}
	}
	S.AddOnTerrain(ShrineStairs, Gr.X + 1650, Gr.Y - 1650, -45.0f, FVector(2.2f), true, true, 0, 0, 30.0);
	S.AddOnTerrain(Bell1, Gr.X - 1800, Gr.Y + 1800, 45.0f, FVector(1.65f), true, true, 0, 0, 10.0);

	// 5. CINDER FOUNDRY (Orun — SevarogBloodred Molten Bastion, crisp Gothic stonework!)
	const FVector2D Fn = Sites[3].Pos;
	for (int32 I = 0; I < 12; ++I)
	{
		const float Ang = (I / 12.0f) * 2.0f * PI;
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) - 135.0f) < 35.0f) { continue; } // Keep entrance bridge open!
		const double PX = Fn.X + FMath::Cos(Ang) * 2350.0;
		const double PY = Fn.Y + FMath::Sin(Ang) * 2350.0;
		S.AddOnTerrain((I % 3 == 0) ? CastleWall : ((I % 3 == 1) ? RuinWindow : RuinDoor), PX, PY, FMath::RadiansToDegrees(Ang) + 90.0f, FVector(2.0f, 1.8f, 2.15f), true, true, 0, 0, 42.0);
	}
	for (int32 I = 0; I < 4; ++I)
	{
		const float Ang = I * 90.0f + 20.0f;
		const double R = FMath::DegreesToRadians(Ang);
		const double FX = Fn.X + FMath::Cos(R) * 1950.0;
		const double FY = Fn.Y + FMath::Sin(R) * 1950.0;
		S.AddOnTerrain(Furnace, FX, FY, Ang + 180.0f, FVector(1.85f), true, true, 0, 0, 18.0);
		S.AddOnTerrain(Chimney, FX, FY, Ang + 180.0f, FVector(1.85f), false, true, 0, 0, -240.0);
		S.AddLanternLight(FX, FY, 320.0, FoundryFire, 7800.0f, 2200.0f);
		S.AddOnTerrain(Chains, Fn.X + FMath::Cos(R) * 1380.0, Fn.Y + FMath::Sin(R) * 1380.0, Ang, FVector(1.5f), false, true, 0, 16000, 6.0);
	}
	S.AddOnTerrain(AnvilA, Fn.X + 950, Fn.Y - 820, 42.0f, FVector(1.4f), true, true, 0, 0, 6.0);
	S.AddOnTerrain(Skull, Fn.X - 650, Fn.Y + 720, 14.0f, FVector(2.1f), false, true, 0, 12000, 2.0);
	S.AddOnTerrain(StoneCoffin, Fn.X + 1280, Fn.Y + 950, -32.0f, FVector(1.4f), true, true, 0, 0, 10.0);
	// Ruined bridge entry from Crossroads into Foundry
	S.AddOnTerrain(ArchFlat, Fn.X - 2450, Fn.Y + 2150, -42.0f, FVector(1.9f), true, true, 0, 0, 35.0);
	S.AddOnTerrain(BridgeCol, Fn.X - 2100, Fn.Y + 2500, 45.0f, FVector(2.0f), true, true, 0, 0, 25.0);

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
	for (int32 I = 0; I < 10; ++I)
	{
		const float Ang = (I / 10.0f) * 2.0f * PI;
		if (FMath::Abs(FMath::RadiansToDegrees(Ang) + 135.0f) < 38.0f) { continue; } // Keep grand stairway open!
		const double PX = Ct.X + FMath::Cos(Ang) * 2550.0;
		const double PY = Ct.Y + FMath::Sin(Ang) * 2550.0;
		const TCHAR* Piece = (I % 3 == 0) ? RuinDoor : ((I % 3 == 1) ? RuinWindow : RuinKit0);
		S.AddOnTerrain(Piece, PX, PY, FMath::RadiansToDegrees(Ang) + 90.0f, FVector(2.8f, 2.5f, 3.2f), true, true, 0, 0, 35.0);
		S.AddOnTerrain(RomanCol, Ct.X + FMath::Cos(Ang) * 2050.0, Ct.Y + FMath::Sin(Ang) * 2050.0, FMath::RadiansToDegrees(Ang), FVector(2.4f, 2.4f, 3.1f), true, true, 0, 0, 25.0);
		if (I % 2 == 0)
		{
			BuildLanternPost(S, Ct.X + FMath::Cos(Ang) * 1680.0, Ct.Y + FMath::Sin(Ang) * 1680.0, CitadelGold, 5600.0f, 1700.0f);
		}
	}
	S.AddOnTerrain(Bell2, Ct.X + 1650, Ct.Y + 1750, -135.0f, FVector(2.6f), true, true, 0, 0, 12.0);
	S.AddOnTerrain(StoneCoffin, Ct.X + 1450, Ct.Y - 1200, 15.0f, FVector(1.5f), true, true, 0, 0, 12.0);
	S.AddOnTerrain(ArchWay, Ct.X + 1850, Ct.Y + 1850, -45.0f, FVector(3.1f), true, true, 0, 0, 40.0);

	// Atmospheric depth handled cleanly by ExponentialHeightFog (skip broken checkerboard FogCard static mesh!)

	// 6b. Campfires & Forge Braziers for the Living Patrol Camps (added before S.Flush() so they batch into HISMs!)
	auto AddCampfire = [&](double CX, double CY, FLinearColor LightCol, float Intensity, float Radius)
	{
		S.AddOnTerrain(Furnace, CX, CY, 35.0f, FVector(0.68f), true, true, 0, 22000, 12.0);
		S.AddOnTerrain(TEXT("/Game/Megascans/3D_Assets/WoodenBarrelB/SM_WoodenBarrelB"), CX + 165.0, CY - 95.0, 18.0f, FVector(1.02f), true, true, 0, 18000, 10.0);
		S.AddOnTerrain(TEXT("/Game/Megascans/3D_Assets/MossyLog/SM_MossyLog"), CX - 180.0, CY + 135.0, -40.0f, FVector(0.85f), true, true, 0, 18000, 14.0);
		S.AddLanternLight(CX, CY, 130.0, LightCol, Intensity, Radius);
	};
	AddCampfire(-6280.0, -5420.0, FoundryFire, 4200.0f, 1200.0f);  // Pilgrim's Crossing camp
	AddCampfire(-17580.0, 2660.0, GroveMist,   3800.0f, 1150.0f);  // Mossroot Forest outpost
	AddCampfire(6740.0,  -6220.0, FoundryFire, 5200.0f, 1450.0f);  // Foundry Approach forge brazier
	S.AddOnTerrain(Chains, 6460.0, -6540.0, 28.0f, FVector(1.35f), false, true, 0, 16000, 6.0);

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
					BuildLanternPost(S, LP.X, LP.Y, LCol, 3400.0f, 1150.0f);
				}
				if (static_cast<int32>(D) % 3680 < 460 && Rng.FRand() < 0.55f)
				{
					const FVector2D RP = P + Perp * (Rng.FRand() < 0.5f ? 820.0 : -820.0);
					S.AddOnTerrain(Rng.FRand() < 0.5f ? RuinWall : GraveA, RP.X, RP.Y, RoadYaw + Rng.FRandRange(-35, 35), FVector(Rng.FRandRange(1.2f, 1.8f)), true, true, 0, 26000, 18.0);
				}
			}
		}
	}

	// 8. OUTER CLIFFS sealing ALL 4 horizon edges (deeply embedded & organic, zero floating shelves!)
	for (int32 I = 0; I < 68; ++I)
	{
		const float Ang = (I / 68.0f) * 2.0f * PI;
		const double R = Rng.FRandRange(25800.0, 30500.0);
		const double CX = FMath::Cos(Ang) * R;
		const double CY = FMath::Sin(Ang) * R;
		const TCHAR* C = Cliffs[I % UE_ARRAY_COUNT(Cliffs)];
		const float Scale = Rng.FRandRange(5.2f, 8.6f);
		S.AddOnTerrain(C, CX, CY, FMath::RadiansToDegrees(Ang) + Rng.FRandRange(70.0f, 110.0f), FVector(Scale, Scale * Rng.FRandRange(0.9f, 1.25f), Scale * Rng.FRandRange(1.0f, 1.4f)), true, true, 0, 0, 620.0, false);
	}
	// Mid-ground organic Nordic rock formations & mossy embankments (deeply sunk, upright — zero floating overhang!)
	for (int32 I = 0; I < 56; ++I)
	{
		const double CX = Rng.FRandRange(-23000.0, 23000.0);
		const double CY = Rng.FRandRange(-23000.0, 23000.0);
		const FVector2D P(CX, CY);
		if (MinDistToSite(P) < 1200.0f || MinRoadDistance(P) < 1200.0) { continue; }
		const TCHAR* Rock = Boulders[Rng.RandHelper(UE_ARRAY_COUNT(Boulders))];
		const float Scale = Rng.FRandRange(2.4f, 4.8f);
		S.AddOnTerrain(Rock, CX, CY, Rng.FRandRange(0.0f, 360.0f), FVector(Scale, Scale * 1.1f, Scale * Rng.FRandRange(0.85f, 1.35f)), true, true, 0, 0, Scale * 185.0, false);
	}

	// 9. DENSE REAL FOREST, DEADWOOD, BOULDERS, BUSHES, FERNS & DRY GRASS (RTX 4050 culled HISMs!)
	for (int32 I = 0; I < 1500; ++I)
	{
		const double X = Rng.FRandRange(-25500.0, 25500.0);
		const double Y = Rng.FRandRange(-25500.0, 25500.0);
		const FVector2D P(X, Y);
		if (MinDistToSite(P) < 350.0f || MinRoadDistance(P) < 620.0) { continue; }
		const float Sc = Rng.FRandRange(1.05f, 2.35f);
		const TCHAR* Tree = DeadTrees[Rng.RandHelper(UE_ARRAY_COUNT(DeadTrees))];
		S.AddOnTerrain(Tree, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(Sc, Sc, Sc * Rng.FRandRange(0.9f, 1.25f)), true, true, 22000, 38000, 26.0);
	}
	for (int32 I = 0; I < 320; ++I)
	{
		const double X = Rng.FRandRange(-24500.0, 24500.0);
		const double Y = Rng.FRandRange(-24500.0, 24500.0);
		const FVector2D P(X, Y);
		if (MinDistToSite(P) < 750.0f || MinRoadDistance(P) < 780.0) { continue; }
		const TCHAR* Log = Deadwood[Rng.RandHelper(UE_ARRAY_COUNT(Deadwood))];
		S.AddOnTerrain(Log, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(Rng.FRandRange(0.95f, 1.85f)), true, true, 12000, 22000, 32.0, false);
	}
	for (int32 I = 0; I < 420; ++I)
	{
		const double X = Rng.FRandRange(-25000.0, 25000.0);
		const double Y = Rng.FRandRange(-25000.0, 25000.0);
		const FVector2D P(X, Y);
		if (MinDistToSite(P) < 600.0f || MinRoadDistance(P) < 680.0) { continue; }
		const bool bEmb = Rng.FRand() < 0.25f;
		const TCHAR* Rock = bEmb ? Embankments[Rng.RandHelper(UE_ARRAY_COUNT(Embankments))] : Boulders[Rng.RandHelper(UE_ARRAY_COUNT(Boulders))];
		const float RS = Rng.FRandRange(0.85f, 2.25f);
		S.AddOnTerrain(Rock, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(RS), true, true, 16000, 30000, RS * 45.0, false);
	}
	for (int32 I = 0; I < 1800; ++I)
	{
		const double X = Rng.FRandRange(-23000.0, 23000.0);
		const double Y = Rng.FRandRange(-23000.0, 23000.0);
		const FVector2D P(X, Y);
		if (MinDistToSite(P) < 80.0f || MinRoadDistance(P) < 380.0) { continue; }
		const TCHAR* Bush = Bushes[Rng.RandHelper(UE_ARRAY_COUNT(Bushes))];
		S.AddOnTerrain(Bush, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(Rng.FRandRange(0.95f, 1.95f)), false, false, 7000, 14000, 10.0, true);
	}
	for (int32 I = 0; I < 5200; ++I)
	{
		const double X = Rng.FRandRange(-22000.0, 22000.0);
		const double Y = Rng.FRandRange(-22000.0, 22000.0);
		const FVector2D P(X, Y);
		if (MinRoadDistance(P) < 300.0) { continue; }
		const bool bGroveSide = (X < 4000.0 && Y > -2000.0);
		const TCHAR* Fol = (bGroveSide || Rng.FRand() < 0.42f) ? Ferns[Rng.RandHelper(UE_ARRAY_COUNT(Ferns))] : Grass[Rng.RandHelper(UE_ARRAY_COUNT(Grass))];
		S.AddOnTerrain(Fol, X, Y, Rng.FRandRange(0.0f, 360.0f), FVector(Rng.FRandRange(1.1f, 2.35f)), false, false, 5200, 11000, 6.0, true);
	}

	S.Flush();

	// 10. COHESIVE ELDEN RING STORMVEIL DUSK LIGHTING (NO clashing night HDRI vs warm sun!)
	ADirectionalLight* SunActor = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 5000), FRotator(-18.0f, -52.0f, 0.0f));
	if (SunActor)
	{
		if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(SunActor->GetLightComponent()))
		{
			Sun->SetMobility(EComponentMobility::Movable);
			Sun->SetAtmosphereSunLight(true);
			Sun->SetIntensity(2.35f);
			Sun->SetLightColor(FColor(255, 212, 175));
			Sun->SetCastShadows(true);
		}
	}
	World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);
	ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 2000), FRotator::ZeroRotator);
	if (Sky)
	{
		if (USkyLightComponent* SC = Sky->GetLightComponent())
		{
			SC->SetMobility(EComponentMobility::Movable);
			SC->SourceType = ESkyLightSourceType::SLS_CapturedScene;
			SC->bRealTimeCapture = true;
			SC->SetIntensity(1.05f);
			SC->SetLightColor(FColor(168, 188, 224));
		}
	}
	AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 0), FRotator::ZeroRotator);
	if (Fog)
	{
		if (UExponentialHeightFogComponent* FC = Fog->GetComponent())
		{
			FC->SetFogDensity(0.0062f);
			FC->SetFogHeightFalloff(0.22f);
			FC->SetStartDistance(380.0f);
			FC->FogInscatteringLuminance = FLinearColor(0.08f, 0.10f, 0.14f);
			FC->SetVolumetricFog(false);
		}
	}
	APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>();
	if (PPV)
	{
		PPV->bUnbound = true;
		FPostProcessSettings& PP = PPV->Settings;
		PP.bOverride_AutoExposureBias = true; PP.AutoExposureBias = -0.50f;
		PP.bOverride_BloomIntensity = true; PP.BloomIntensity = 0.42f;
		PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = 0.40f;
		PP.bOverride_ColorSaturation = true; PP.ColorSaturation = FVector4(0.84f, 0.85f, 0.88f, 1.0f);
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
		return NAME_None;
	};

	for (const FSiteDef& Site : Sites)
	{
		SpawnLandmark(Site.DisplayName, Site.SiteType, Site.Pos.X, Site.Pos.Y, Site.GuardianId, ResolveSiteGraceId(Site.Key));
	}
	// Only Ash Refuge starts discovered; all other Sites of Grace play their unlock animation on first visit!
	SpawnIdol(TEXT("Grace_AshRefuge"),      TEXT("Ash Refuge"),             true,  Ref.X + 420.0,  Ref.Y + 320.0);
	SpawnIdol(TEXT("Grace_Crossroads"),     TEXT("Ruined Gate"),            false, Xr.X - 900.0,   Xr.Y - 900.0);
	SpawnIdol(TEXT("Grace_HollowGrove"),    TEXT("Hollow Grove Sanctuary"), false, Gr.X + 1850.0,  Gr.Y - 1900.0);
	SpawnIdol(TEXT("Grace_CinderFoundry"),  TEXT("Cinder Foundry Gate"),    false, Fn.X - 1950.0,  Fn.Y + 1750.0);
	SpawnIdol(TEXT("Grace_HollowCitadel"),  TEXT("Hollow Citadel Steps"),   false, Ct.X - 1950.0,  Ct.Y - 2100.0);

	// 3 Wayside Fast-Travel Shrines
	SpawnIdol(TEXT("Grace_PilgrimsCrossing"), TEXT("Pilgrim's Crossing"), false, -6400.0, -5600.0);
	SpawnLandmark(TEXT("Pilgrim's Crossing"), TEXT("shrine"), -6400.0, -5600.0, NAME_None, TEXT("Grace_PilgrimsCrossing"));
	SpawnIdol(TEXT("Grace_Mossroot"),         TEXT("Mossroot Waystone"),  false, -17800.0, 2500.0);
	SpawnLandmark(TEXT("Mossroot Waystone"),  TEXT("shrine"), -17800.0, 2500.0, NAME_None, TEXT("Grace_Mossroot"));
	SpawnIdol(TEXT("Grace_AscentOverlook"),   TEXT("Ascent Overlook"),    false, 6200.0,   6200.0);
	SpawnLandmark(TEXT("Ascent Overlook"),    TEXT("shrine"), 6200.0,   6200.0, NAME_None, TEXT("Grace_AscentOverlook"));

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

	// 11b. 14 LIVING ENEMY GUARDS ACROSS 6 CAMPS & PATROL POSTS (BP_AshboundDummy)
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
	UE_LOG(LogTemp, Display, TEXT("[MSWorld] Spawned %d living camp/patrol guards across 6 locations"), SpawnedGuards);

	// 11c. 8 TREASURE CHESTS & GLOWING RELIC PICKUPS (AAshboundExplorationReward)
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
		{ TEXT("Chest_RefugeForge"),     TEXT("Blacksmith's Supply Chest"), TEXT("Refuge smithing cache. +250 Ash • Consumables Refilled."), true,  Ref.X - 310.0,  Ref.Y - 620.0,  35.0f, 250, 0, 0, true  },
		{ TEXT("Chest_PilgrimsCamp"),    TEXT("Pilgrim's Flask Cache"),     TEXT("A sacred vessel lies within. +1 Max Flask Charge • +200 Ash."), true, -6040.0, -5820.0, -25.0f, 200, 1, 0, false },
		{ TEXT("Chest_Mossroot"),        TEXT("Mossroot Armament Chest"),   TEXT("Forged iron kunai pouch. +3 Max Kunai/Emblems • +300 Ash."), true, -18080.0, 2240.0,  55.0f, 300, 0, 3, false },
		{ TEXT("Relic_Crossroads"),      TEXT("Crypt Ember Memory"),        TEXT("Echoes of the Ruined Gate wardens. +400 Ash."), false, Xr.X - 1220.0, Xr.Y + 860.0, 0.0f, 400, 0, 0, false },
		{ TEXT("Chest_FoundryCache"),    TEXT("Cinder Ash Cache"),          TEXT("Tempered gourd shard. +1 Max Flask Charge • +450 Ash."), true, 6980.0, -6580.0, 145.0f, 450, 1, 0, false },
		{ TEXT("Chest_CitadelOverlook"), TEXT("Citadel Vanguard Chest"),    TEXT("Regent's war chest. +4 Max Kunai/Emblems • +500 Ash."), true, 6540.0, 5860.0, -40.0f, 500, 0, 4, false },
		{ TEXT("Relic_GroveLog"),        TEXT("Hollow Grove Echo"),         TEXT("A lingering ember tucked by mossy timber. +350 Ash • Consumables Refilled."), false, -7480.0, 5940.0, 0.0f, 350, 0, 0, true },
		{ TEXT("Chest_Graveyard"),       TEXT("Graveyard Reliquary"),       TEXT("Offerings left for the fallen. +300 Ash."), true, Ref.X - 1680.0, Ref.Y - 460.0, 82.0f, 300, 0, 0, false },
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

	// 12. CROSSROADS MINI-BOSS + THREE UNIQUE PARAGON MAIN BOSSES + FULL-VALLEY STATIC NAVMESH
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

	// Single clean Static NavMesh bounds covering the playable valley (all 6 camps, roads, Crossroads & 3 boss courts; outer cliffs excluded).
	if (ANavMeshBoundsVolume* Nav = World->SpawnActor<ANavMeshBoundsVolume>(FVector(-1500.0, 1000.0, 600.0), FRotator::ZeroRotator))
	{
		Nav->SetActorLabel(TEXT("AshboundValleyNavBounds"));
		SetValleyNavBrush(Nav);
		Nav->GetBrushComponent()->SetMobility(EComponentMobility::Movable);
		Nav->SetActorLocation(FVector(-1500.0, 1000.0, 600.0));
		Nav->GetBrushComponent()->SetMobility(EComponentMobility::Static);
		if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			NavSys->OnNavigationBoundsUpdated(Nav);
		}
	}

	// Configure Static RecastNavMesh BEFORE build so built tiles save cleanly and UE never flashes "NAVMESH NEEDS TO BE REBUILT"!
	auto ConfigureStaticNavMesh = [](ARecastNavMesh* NavMesh)
	{
		if (!NavMesh) { return; }
		if (FBoolProperty* ForceProp = FindFProperty<FBoolProperty>(ARecastNavMesh::StaticClass(), TEXT("bForceRebuildOnLoad")))
		{
			ForceProp->SetPropertyValue_InContainer(NavMesh, false);
		}
		if (FFloatProperty* TileProp = FindFProperty<FFloatProperty>(ARecastNavMesh::StaticClass(), TEXT("TileSizeUU")))
		{
			TileProp->SetPropertyValue_InContainer(NavMesh, 1500.0f);
		}
		if (FEnumProperty* P = FindFProperty<FEnumProperty>(ARecastNavMesh::StaticClass(), TEXT("RuntimeGeneration")))
		{
			P->GetUnderlyingProperty()->SetIntPropertyValue(P->ContainerPtrToValuePtr<void>(NavMesh), static_cast<int64>(ERuntimeGenerationType::Static));
		}
	};
	for (TActorIterator<ARecastNavMesh> It(World); It; ++It)
	{
		ConfigureStaticNavMesh(*It);
	}
	FNavigationSystem::Build(*World);
	for (TActorIterator<ARecastNavMesh> It(World); It; ++It)
	{
		ConfigureStaticNavMesh(*It);
		It->MarkPackageDirty();
		UE_LOG(LogTemp, Display, TEXT("[MSWorld] Static NavMesh built: %d tiles (bForceRebuildOnLoad=false)"), It->GetNavMeshTilesCount());
	}

	// Safety edge walls preventing leaving the cliff rim
	AddAshboundFloorSupport(World, FVector(-33000, 0, 6000), FVector(500, 34000, 12000));
	AddAshboundFloorSupport(World, FVector( 33000, 0, 6000), FVector(500, 34000, 12000));
	AddAshboundFloorSupport(World, FVector(0, -33000, 6000), FVector(34000, 500, 12000));
	AddAshboundFloorSupport(World, FVector(0,  33000, 6000), FVector(34000, 500, 12000));

	World->GetWorldSettings()->DefaultGameMode = GameMode->GeneratedClass;
	FAssetRegistryModule::AssetCreated(World);
	const bool bSaved = SaveAssetPackage(World, true);
	World->DestroyWorld(false);
	UE_LOG(LogTemp, Display, TEXT("[MSWorld] Rebuild COMPLETE! Saved=%d"), bSaved ? 1 : 0);
	return bSaved ? 0 : 1;
}
