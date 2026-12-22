#include "AshboundWorldCommandlet.h"
#include "AshboundMapFloorHelpers.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "Combat/PostureComponent.h"
#include "World/AshboundWorldEncounter.h"
#include "World/AshboundWorldScenery.h"
#include "World/SculptorsIdol.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/StaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/BrushComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Polys.h"
#include "Engine/Texture2D.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "Builders/CubeBuilder.h"
#include "Model.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "Factories/WorldFactory.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "PhysicsEngine/BodySetup.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

namespace AshboundWorld
{
	const FString MapPath = TEXT("/Game/Ashbound/Maps/L_AshboundWorld");
	const FVector2D Refuge(-65000, -60000);
	const FVector2D Junction(0, 0);
	const FVector2D Grove(-55000, 50000);
	const FVector2D Foundry(55000, -45000);
	const FVector2D Citadel(55000, 55000);
	constexpr float HalfSize = 120000.0f;

	float SegmentDistance(FVector2D P, FVector2D A, FVector2D B)
	{
		const FVector2D D = B - A;
		return FVector2D::Distance(P, A + D * FMath::Clamp(FVector2D::DotProduct(P - A, D) / D.SizeSquared(), 0.0, 1.0));
	}

	float TrailDistance(FVector2D P)
	{
		return FMath::Min(FMath::Min(SegmentDistance(P, Refuge, Junction), SegmentDistance(P, Junction, Grove)),
			FMath::Min(SegmentDistance(P, Junction, Foundry), SegmentDistance(P, Junction, Citadel)));
	}

	float Height(FVector2D P)
	{
		const float Broad = FMath::PerlinNoise2D(P / 38000.0) * 3400.0f;
		const float Detail = FMath::PerlinNoise2D(P / 11000.0 + FVector2D(17, 8)) * 750.0f;
		const float Edge = FMath::SmoothStep(97000.0f, HalfSize, static_cast<float>(FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y))));
		float H = Broad + Detail + Edge * (12500.0f + 3000.0f * FMath::PerlinNoise2D(P / 13000.0));
		const TPair<FVector2D, float> Sites[] = { {Refuge, 0}, {Junction, 200}, {Grove, 450}, {Foundry, -200}, {Citadel, 750} };
		for (const auto& Site : Sites)
		{
			const float Blend = FMath::SmoothStep(9000.0f, 19000.0f, static_cast<float>(FVector2D::Distance(P, Site.Key)));
			H = FMath::Lerp(Site.Value, H, Blend);
		}
		return H;
	}

	float SurfaceHeight(FVector2D P)
	{
		constexpr float Step = HalfSize * 2 / 160;
		const double GX = (P.X + HalfSize) / Step, GY = (P.Y + HalfSize) / Step;
		const int32 X = FMath::FloorToInt(GX), Y = FMath::FloorToInt(GY);
		const float FX = GX - X, FY = GY - Y;
		const FVector2D A(-HalfSize + X * Step, -HalfSize + Y * Step);
		const float HA = Height(A), HB = Height(A + FVector2D(Step,0)), HC = Height(A + FVector2D(0,Step)), HD = Height(A + FVector2D(Step,Step));
		return FX >= FY ? HA + FX * (HB - HA) + FY * (HD - HB) : HA + FY * (HC - HA) + FX * (HD - HC);
	}

	FLinearColor GroundColor(FVector2D P)
	{
		const float N = FMath::Clamp(0.5f + FMath::PerlinNoise2D(P / 8500.0) * 0.5f, 0.0f, 1.0f);
		FLinearColor C = FMath::Lerp(FLinearColor(0.045f, 0.095f, 0.045f), FLinearColor(0.19f, 0.24f, 0.085f), N);
		const float FoundryMix = 1.0f - FMath::SmoothStep(12000.0f, 36000.0f, static_cast<float>(FVector2D::Distance(P, Foundry)));
		C = FMath::Lerp(C, FLinearColor(0.19f, 0.095f, 0.055f), FoundryMix * 0.85f);
		const float GroveMix = 1.0f - FMath::SmoothStep(12000.0f, 33000.0f, static_cast<float>(FVector2D::Distance(P, Grove)));
		C = FMath::Lerp(C, FLinearColor(0.10f, 0.18f, 0.09f), GroveMix * 0.65f);
		const float Trail = 1.0f - FMath::SmoothStep(700.0f, 2600.0f, TrailDistance(P));
		return FLinearColor::LerpUsingHSV(C, FLinearColor(0.26f, 0.21f, 0.145f), Trail * 0.85f);
	}

	bool Save(UObject* Asset, bool bMap = false)
	{
		UPackage* Pkg = Asset->GetOutermost();
		Pkg->MarkPackageDirty();
		const FString File = FPackageName::LongPackageNameToFilename(Pkg->GetName(), bMap ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Pkg, Asset, *File, Args);
	}

	void SetCourtBrush(ANavMeshBoundsVolume* Nav)
	{
		if (!Nav) { return; }
		Nav->Modify();
		Nav->UnregisterAllComponents();
		Nav->Brush = NewObject<UModel>(Nav, NAME_None, RF_Transactional);
		Nav->Brush->Initialize(Nav, true);
		Nav->GetBrushComponent()->Brush = Nav->Brush;
		const FVector3f V[] = {
			{-7500,-7500,-2500}, {-7500,-7500,2500}, {-7500,7500,-2500}, {-7500,7500,2500},
			{7500,-7500,-2500}, {7500,-7500,2500}, {7500,7500,-2500}, {7500,7500,2500}
		};
		const int32 Faces[][4] = {{0,1,3,2},{2,3,7,6},{6,7,5,4},{4,5,1,0},{3,1,5,7},{0,2,6,4}};
		for (const auto& Face : Faces)
		{
			FPoly Poly;
			Poly.Init(); Poly.Base = V[Face[0]];
			for (int32 Index : Face) { Poly.Vertices.Add(V[Index]); }
			if (Poly.Finalize(Nav, 1) == 0) { Nav->Brush->Polys->Element.Add(Poly); }
		}
		Nav->Brush->Linked = 1;
		Nav->Brush->BuildBound();
		Nav->GetBrushComponent()->BuildSimpleBrushCollision();
		Nav->SetRootComponent(Nav->GetBrushComponent());
		Nav->RegisterAllComponents();
		Nav->GetBrushComponent()->UpdateBounds();
		Nav->MarkPackageDirty();
	}

	UTexture2D* MakeGroundTexture(bool bDetail)
	{
		const FString Name = bDetail ? TEXT("T_WorldGroundDetail") : TEXT("T_WorldGroundColor");
		const FString Path = TEXT("/Game/Ashbound/World/") + Name;
		if (UTexture2D* Existing = LoadObject<UTexture2D>(nullptr, *Path)) { return Existing; }
		const int32 N = bDetail ? 256 : 1024;
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(N * N);
		for (int32 Y = 0; Y < N; ++Y)
		for (int32 X = 0; X < N; ++X)
		{
			if (bDetail)
			{
				const float U = X * 2 * PI / N, V = Y * 2 * PI / N;
				const float Noise = 0.5f + 0.13f * FMath::Sin(7*U + 3*V) + 0.12f * FMath::Sin(13*V - 9*U)
					+ 0.10f * FMath::Sin(31*U + 23*V) + 0.09f * FMath::Sin(53*V - 41*U);
				const uint8 C = FMath::Clamp(FMath::RoundToInt(Noise * 255), 0, 255);
				Pixels[Y*N + X] = FColor(C, C, C, 255);
			}
			else
			{
				const FVector2D P(-HalfSize + (X + 0.5) * (2 * HalfSize / N), -HalfSize + (Y + 0.5) * (2 * HalfSize / N));
				Pixels[Y*N + X] = GroundColor(P).ToFColorSRGB();
			}
		}
		UPackage* Pkg = CreatePackage(*Path);
		UTexture2D* Texture = NewObject<UTexture2D>(Pkg, FName(*Name), RF_Public | RF_Standalone);
		Texture->Source.Init(N, N, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
		Texture->SRGB = !bDetail;
		Texture->CompressionSettings = bDetail ? TC_Grayscale : TC_Default;
		Texture->NeverStream = !bDetail;
		Texture->PostEditChange();
		FAssetRegistryModule::AssetCreated(Texture);
		return Save(Texture) ? Texture : nullptr;
	}

	UMaterial* MakeGroundMaterial()
	{
		const FString Path = TEXT("/Game/Ashbound/World/M_WorldGround");
		if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *Path)) { return Existing; }
		UTexture2D* Macro = MakeGroundTexture(false);
		UTexture2D* Detail = MakeGroundTexture(true);
		if (!Macro || !Detail) { return nullptr; }
		UPackage* Pkg = CreatePackage(*Path);
		UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_WorldGround"), RF_Public | RF_Standalone);
		auto* Base = NewObject<UMaterialExpressionTextureSample>(Mat);
		Base->Texture = Macro; Base->SamplerType = SAMPLERTYPE_Color;
		auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
		UV->UTiling = 600; UV->VTiling = 600;
		auto* Grain = NewObject<UMaterialExpressionTextureSample>(Mat);
		Grain->Texture = Detail; Grain->SamplerType = SAMPLERTYPE_LinearGrayscale; Grain->Coordinates.Connect(0, UV);
		auto* Range = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
		Range->ConstA = 0.65f; Range->ConstB = 1.30f; Range->Alpha.Connect(0, Grain);
		auto* Multiply = NewObject<UMaterialExpressionMultiply>(Mat);
		Multiply->A.Connect(0, Base); Multiply->B.Connect(0, Range);
		auto* Rough = NewObject<UMaterialExpressionConstant>(Mat); Rough->R = 0.9f;
		for (UMaterialExpression* E : TArray<UMaterialExpression*>{Base, UV, Grain, Range, Multiply, Rough})
		{ Mat->GetExpressionCollection().AddExpression(E); }
		Mat->GetEditorOnlyData()->BaseColor.Connect(0, Multiply);
		Mat->GetEditorOnlyData()->Roughness.Connect(0, Rough);
		Mat->PostEditChange();
		FAssetRegistryModule::AssetCreated(Mat);
		return Save(Mat) ? Mat : nullptr;
	}

	UMaterial* MakeInstancedMaterial(UMaterial* Original)
	{
		if (!Original) { return nullptr; }
		const FString Name = TEXT("M_World_") + Original->GetName();
		const FString Path = TEXT("/Game/Ashbound/World/") + Name;
		if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *Path)) { return Existing; }
		UPackage* Pkg = CreatePackage(*Path);
		UMaterial* Copy = DuplicateObject<UMaterial>(Original, Pkg, FName(*Name));
		Copy->SetFlags(RF_Public | RF_Standalone);
		Copy->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes, true);
		Copy->PostEditChange();
		FAssetRegistryModule::AssetCreated(Copy);
		return Save(Copy) ? Copy : nullptr;
	}

	UMaterial* MakeRimMaterial()
	{
		const FString Path = TEXT("/Game/Ashbound/World/M_GuardianRim");
		if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *Path)) { return Existing; }
		UMaterial* Mat = NewObject<UMaterial>(CreatePackage(*Path), TEXT("M_GuardianRim"), RF_Public | RF_Standalone);
		Mat->BlendMode = BLEND_Additive;
		Mat->SetShadingModel(MSM_Unlit);
		Mat->SetUsageByFlag(MATUSAGE_SkeletalMesh, true);
		auto* Color = NewObject<UMaterialExpressionVectorParameter>(Mat);
		Color->ParameterName = TEXT("RimColor"); Color->DefaultValue = FLinearColor(0.1f, 0.2f, 0.1f);
		auto* Edge = NewObject<UMaterialExpressionFresnel>(Mat); Edge->Exponent = 3.0f; Edge->BaseReflectFraction = 0;
		auto* Mul = NewObject<UMaterialExpressionMultiply>(Mat); Mul->A.Connect(0, Color); Mul->B.Connect(0, Edge);
		for (UMaterialExpression* E : TArray<UMaterialExpression*>{Color, Edge, Mul}) { Mat->GetExpressionCollection().AddExpression(E); }
		Mat->GetEditorOnlyData()->EmissiveColor.Connect(0, Mul);
		Mat->PostEditChange(); FAssetRegistryModule::AssetCreated(Mat);
		return Save(Mat) ? Mat : nullptr;
	}

	UStaticMesh* MakeGrass()
	{
		const FString Path = TEXT("/Game/Ashbound/World/SM_WorldGrass");
		if (UStaticMesh* Existing = LoadObject<UStaticMesh>(nullptr, *Path)) { return Existing; }
		const FString MatPath = TEXT("/Game/Ashbound/World/M_WorldGrass");
		UMaterial* Mat = LoadObject<UMaterial>(nullptr, *MatPath);
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(CreatePackage(*MatPath), TEXT("M_WorldGrass"), RF_Public | RF_Standalone);
			Mat->TwoSided = true; Mat->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes, true);
			auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Mat); Color->Constant = FLinearColor(0.13f, 0.22f, 0.055f);
			Mat->GetExpressionCollection().AddExpression(Color); Mat->GetEditorOnlyData()->BaseColor.Connect(0, Color);
			Mat->PostEditChange(); FAssetRegistryModule::AssetCreated(Mat); if (!Save(Mat)) { return nullptr; }
		}
		FMeshDescription Desc; FStaticMeshAttributes Attr(Desc); Attr.Register();
		const FPolygonGroupID Group = Desc.CreatePolygonGroup(); Attr.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Grass");
		auto Pos = Attr.GetVertexPositions(); auto Normal = Attr.GetVertexInstanceNormals(); auto UV = Attr.GetVertexInstanceUVs();
		FRandomStream R(1127);
		for (int32 I = 0; I < 10; ++I)
		{
			const float A = I * 2 * PI / 10;
			const FVector3f D(FMath::Cos(A), FMath::Sin(A), 0), Side(-D.Y, D.X, 0);
			const FVector3f Base = D * R.FRandRange(1, 11);
			const FVector3f Tip = Base + D * R.FRandRange(10, 28) + FVector3f(0,0,R.FRandRange(28,65));
			const FVector3f Points[] = {Base - Side*3, Base + Side*3, Tip};
			FVertexInstanceID VI[3];
			for (int32 J = 0; J < 3; ++J)
			{
				FVertexID V = Desc.CreateVertex(); Pos[V] = Points[J]; VI[J] = Desc.CreateVertexInstance(V);
				Normal[VI[J]] = FVector3f(D.X*0.35f, D.Y*0.35f, 1).GetSafeNormal(); UV.Set(VI[J], 0, FVector2f(J*0.5f, J == 2 ? 1 : 0));
			}
			Desc.CreateTriangle(Group, {VI[0], VI[1], VI[2]});
		}
		UStaticMesh* Mesh = NewObject<UStaticMesh>(CreatePackage(*Path), TEXT("SM_WorldGrass"), RF_Public | RF_Standalone);
		Mesh->GetStaticMaterials().Add(FStaticMaterial(Mat, TEXT("Grass")));
		UStaticMesh::FBuildMeshDescriptionsParams Build; Build.bFastBuild = true;
		TArray<const FMeshDescription*> Descs = {&Desc};
		if (!Mesh->BuildFromMeshDescriptions(Descs, Build)) { return nullptr; }
		FAssetRegistryModule::AssetCreated(Mesh);
		return Save(Mesh) ? Mesh : nullptr;
	}

	UStaticMesh* MakeTerrain()
	{
		const FString MatPath = TEXT("/Game/Ashbound/World/M_AshboundTerrain");
		const FString MeshPath = TEXT("/Game/Ashbound/World/SM_AshboundTerrain");
		if (UStaticMesh* Existing = LoadObject<UStaticMesh>(nullptr, *MeshPath)) { return Existing; }
		UPackage* MatPkg = CreatePackage(*MatPath);
		UMaterial* Mat = LoadObject<UMaterial>(nullptr, *MatPath);
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(MatPkg, TEXT("M_AshboundTerrain"), RF_Public | RF_Standalone);
			UMaterialEditorOnlyData* Data = Mat->GetEditorOnlyData();
			auto* Color = NewObject<UMaterialExpressionVertexColor>(Mat);
			Mat->GetExpressionCollection().AddExpression(Color);
			Data->BaseColor.Connect(0, Color);
			auto* Rough = NewObject<UMaterialExpressionConstant>(Mat);
			Rough->R = 0.89f;
			Mat->GetExpressionCollection().AddExpression(Rough);
			Data->Roughness.Connect(0, Rough);
			Mat->PostEditChange();
			FAssetRegistryModule::AssetCreated(Mat);
			if (!Save(Mat)) { return nullptr; }
		}

		FMeshDescription Desc;
		FStaticMeshAttributes Attr(Desc);
		Attr.Register();
		const FPolygonGroupID Group = Desc.CreatePolygonGroup();
		Attr.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Terrain");
		auto Positions = Attr.GetVertexPositions();
		auto Normals = Attr.GetVertexInstanceNormals();
		auto Colors = Attr.GetVertexInstanceColors();
		auto UV = Attr.GetVertexInstanceUVs();
		constexpr int32 N = 160;
		constexpr float Step = HalfSize * 2 / N;
		TArray<FVertexInstanceID> Grid;
		Grid.SetNum((N + 1) * (N + 1));
		for (int32 Y = 0; Y <= N; ++Y)
		for (int32 X = 0; X <= N; ++X)
		{
			const FVector2D P(-HalfSize + X * Step, -HalfSize + Y * Step);
			const FVertexID V = Desc.CreateVertex();
			Positions[V] = FVector3f(P.X, P.Y, Height(P));
			const FVertexInstanceID I = Desc.CreateVertexInstance(V);
			Grid[Y * (N + 1) + X] = I;
			const float DX = (Height(P + FVector2D(50, 0)) - Height(P - FVector2D(50, 0))) / 100;
			const float DY = (Height(P + FVector2D(0, 50)) - Height(P - FVector2D(0, 50))) / 100;
			Normals[I] = FVector3f(-DX, -DY, 1).GetSafeNormal();
			const FLinearColor C = GroundColor(P);
			Colors[I] = FVector4f(C.R, C.G, C.B, 1);
			UV.Set(I, 0, FVector2f(X / float(N), Y / float(N)));
		}
		for (int32 Y = 0; Y < N; ++Y)
		for (int32 X = 0; X < N; ++X)
		{
			const int32 A = Y * (N + 1) + X, B = A + 1, C = A + N + 1, D = C + 1;
			Desc.CreateTriangle(Group, {Grid[A], Grid[D], Grid[B]});
			Desc.CreateTriangle(Group, {Grid[A], Grid[C], Grid[D]});
		}
		UPackage* Pkg = CreatePackage(*MeshPath);
		UStaticMesh* Mesh = NewObject<UStaticMesh>(Pkg, TEXT("SM_AshboundTerrain"), RF_Public | RF_Standalone);
		Mesh->GetStaticMaterials().Add(FStaticMaterial(Mat, TEXT("Terrain")));
		UStaticMesh::FBuildMeshDescriptionsParams Build;
		Build.bFastBuild = true;
		Build.bAllowCpuAccess = true;
		TArray<const FMeshDescription*> Descs = { &Desc };
		if (!Mesh->BuildFromMeshDescriptions(Descs, Build)) { return nullptr; }
		Mesh->CreateBodySetup();
		Mesh->GetBodySetup()->CollisionTraceFlag = CTF_UseComplexAsSimple;
		Mesh->GetBodySetup()->InvalidatePhysicsData();
		Mesh->GetBodySetup()->CreatePhysicsMeshes();
		FAssetRegistryModule::AssetCreated(Mesh);
		return Save(Mesh) ? Mesh : nullptr;
	}
}

UAshboundWorldCommandlet::UAshboundWorldCommandlet()
{
	IsClient = false; IsServer = false; IsEditor = true; LogToConsole = true;
}

int32 UAshboundWorldCommandlet::Main(const FString& Params)
{
	using namespace AshboundWorld;
	const FString File = FPackageName::LongPackageNameToFilename(MapPath, FPackageName::GetMapPackageExtension());
	if (Params.Contains(TEXT("RefineGatesAndSky")))
	{
		UPackage* Package=LoadPackage(nullptr,*MapPath,LOAD_None);
		if (!Package) { return 1; }
		Package->FullyLoad();
		UWorld* World=UWorld::FindWorldInPackage(Package);
		if (!World) { return 1; }
		AAshboundWorldScenery* Scenery=nullptr;
		for (TActorIterator<AAshboundWorldScenery> It(World); It; ++It) { Scenery=*It; break; }
		if (!Scenery) { return 1; }
		if (Scenery->ActorHasTag(TEXT("GatesRefined"))) { return 0; }
		UStaticMesh* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterial* Red=LoadObject<UMaterial>(nullptr,TEXT("/Game/Ashbound/World/M_World_M_ToriiCrimson"));
		UMaterial* Stone=LoadObject<UMaterial>(nullptr,TEXT("/Game/Ashbound/World/M_World_M_StoneFloor"));
		UMaterial* Roof=LoadObject<UMaterial>(nullptr,TEXT("/Game/Ashbound/World/M_World_M_RoofSlate"));
		if (!Cube || !Cylinder || !Red || !Stone || !Roof) { return 1; }
		TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Components(Scenery);
		for (UHierarchicalInstancedStaticMeshComponent* C : Components)
		{
			if (C->GetStaticMesh() && C->GetStaticMesh()->GetName() == TEXT("SM_AshboundTorii"))
			{ C->Modify(); C->ClearInstances(); }
		}
		TArray<FTransform> Posts, Bases, Beams, Caps;
		const TPair<FVector, FRotator> Gates[] = {
			{FVector(Refuge.X+3000,Refuge.Y,0),FRotator::ZeroRotator},
			{FVector(Grove.X+4800,Grove.Y,450),FRotator(0,-42,0)}
		};
		for (const auto& G : Gates)
		{
			const FQuat Rot=G.Value.Quaternion();
			auto Part=[&](TArray<FTransform>& List,FVector Local,FVector Size)
			{ List.Add(FTransform(Rot,G.Key+Rot.RotateVector(Local),Size/100.0)); };
			for (float Y : {-360.f,360.f})
			{
				Part(Bases,FVector(0,Y,55),FVector(165,165,110));
				Part(Posts,FVector(0,Y,390),FVector(95,95,680));
			}
			Part(Beams,FVector(0,0,540),FVector(100,1010,95));
			Part(Beams,FVector(0,0,730),FVector(125,1120,125));
			Part(Caps,FVector(0,0,815),FVector(170,1200,70));
		}
		Scenery->AddCluster(Cylinder,Red,Posts,true);
		Scenery->AddCluster(Cylinder,Stone,Bases,true);
		Scenery->AddCluster(Cube,Red,Beams,false);
		Scenery->AddCluster(Cube,Roof,Caps,false);
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
		{
			It->GetComponent()->Modify(); It->GetComponent()->SetFogDensity(0.0015f);
			It->GetComponent()->SetFogHeightFalloff(0.12f); It->GetComponent()->SetStartDistance(1500);
		}
		Scenery->Tags.Add(TEXT("GatesRefined")); Scenery->MarkPackageDirty();
		return Save(World,true) ? 0 : 1;
	}
	if (Params.Contains(TEXT("DetailLandmarks")))
	{
		UPackage* Package = LoadPackage(nullptr, *MapPath, LOAD_None);
		if (!Package) { return 1; }
		Package->FullyLoad();
		UWorld* World = UWorld::FindWorldInPackage(Package);
		if (!World) { return 1; }
		AAshboundWorldScenery* Scenery = nullptr;
		for (TActorIterator<AAshboundWorldScenery> It(World); It; ++It) { Scenery=*It; break; }
		if (!Scenery) { return 1; }
		if (Scenery->ActorHasTag(TEXT("LandmarksDetailed"))) { return 0; }
		UStaticMesh* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UMaterial* Roof=LoadObject<UMaterial>(nullptr,TEXT("/Game/Ashbound/World/M_World_M_RoofSlate"));
		UMaterial* Wood=LoadObject<UMaterial>(nullptr,TEXT("/Game/Ashbound/World/M_World_M_DarkTimber"));
		UMaterial* Stone=LoadObject<UMaterial>(nullptr,TEXT("/Game/Ashbound/World/M_World_M_StoneFloor"));
		UMaterial* Red=LoadObject<UMaterial>(nullptr,TEXT("/Game/Ashbound/World/M_World_M_ToriiCrimson"));
		UMaterial* Ember=LoadObject<UMaterial>(nullptr,TEXT("/Game/Ashbound/Materials/M_IdolEmber"));
		if (!Cube || !Sphere || !Roof || !Wood || !Stone || !Red || !Ember) { return 1; }
		TArray<FTransform> Roofs, Timbers, Foundations, RedTrim, Towers, TowerCaps, Lamps;
		auto Box = [](TArray<FTransform>& List, FVector Center, FVector Size, FRotator Rotation = FRotator::ZeroRotator)
		{ List.Add(FTransform(Rotation, Center, Size / 100.0)); };
		for (float Side : {-1.0f, 1.0f}) for (int32 I=0; I<3; ++I)
		{
			const FVector C(Refuge.X-2600+I*1800, Refuge.Y+Side*2100, 0);
			Box(Foundations,C+FVector(0,0,20),FVector(1250,950,100));
			for (float PitchSide : {-1.0f,1.0f})
			{
				Box(Roofs,C+FVector(0,PitchSide*290,900),FVector(1430,660,70),FRotator(0,0,-PitchSide*18));
			}
			Box(Timbers,C+FVector(0,0,1010),FVector(1460,90,90));
			const float Front=-Side*438;
			Box(Timbers,C+FVector(0,Front,205),FVector(185,35,370));
			for (float X : {-390.f,390.f})
			{
				Box(RedTrim,C+FVector(X,Front,325),FVector(200,38,185));
				Box(Timbers,C+FVector(X,Front-Side*22,325),FVector(24,24,195));
				Box(Timbers,C+FVector(X,Front-Side*22,325),FVector(205,24,20));
			}
			for (float X : {-540.f,540.f})
			{
				Box(Timbers,C+FVector(X,Front,290),FVector(65,55,520));
				Lamps.Add(FTransform(FRotator::ZeroRotator,C+FVector(X,Front-Side*45,470),FVector(0.65,0.65,0.85)));
			}
		}
		// Tall rear towers establish a skyline above the citadel court.
		for (const FVector2D Offset : {FVector2D(6500,2500), FVector2D(2500,6500), FVector2D(6500,6500)})
		{
			const FVector C(Citadel.X+Offset.X,Citadel.Y+Offset.Y,750);
			Box(Foundations,C+FVector(0,0,100),FVector(1650,1650,400));
			Box(Towers,C+FVector(0,0,1350),FVector(1250,1250,2400));
			Box(TowerCaps,C+FVector(0,0,2620),FVector(1540,1540,220));
			Box(TowerCaps,C+FVector(0,0,2810),FVector(1100,1100,180));
			for (float X : {-500.f,0.f,500.f}) for (float Y : {-500.f,500.f})
			{ Box(RedTrim,C+FVector(X,Y,2950),FVector(150,150,210)); }
		}
		// Cross beams frame the grove's standing stones.
		for (int32 I=0; I<6; ++I)
		{
			const float A=(I+0.5f)*2*PI/6;
			const FVector C(Grove.X+FMath::Cos(A)*4800,Grove.Y+FMath::Sin(A)*4800,450);
			Box(RedTrim,C+FVector(0,0,90),FVector(570,570,180));
		}
		Scenery->AddCluster(Cube,Roof,Roofs,false);
		Scenery->AddCluster(Cube,Wood,Timbers,false);
		Scenery->AddCluster(Cube,Stone,Foundations,true);
		Scenery->AddCluster(Cube,Red,RedTrim,false);
		Scenery->AddCluster(Cube,Stone,Towers,true);
		Scenery->AddCluster(Cube,Roof,TowerCaps,true);
		// The ember material is used only on ordinary static meshes.
		for (const FTransform& T : Lamps)
		{
			if (AStaticMeshActor* Lamp = World->SpawnActor<AStaticMeshActor>(T.GetLocation(),T.Rotator()))
			{
				UStaticMeshComponent* C=Lamp->GetStaticMeshComponent(); C->SetMobility(EComponentMobility::Movable);
				C->SetStaticMesh(Sphere); C->SetMaterial(0,Ember); C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Lamp->SetActorScale3D(T.GetScale3D()); C->SetMobility(EComponentMobility::Static); C->SetCastShadow(false);
			}
		}
		Scenery->Tags.Add(TEXT("LandmarksDetailed")); Scenery->MarkPackageDirty();
		return Save(World,true) ? 0 : 1;
	}
	if (Params.Contains(TEXT("RefineSurface")))
	{
		UTexture2D* Detail = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/World/T_WorldGroundDetail"));
		UMaterial* Mat = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/World/M_WorldGround"));
		UPackage* Package = LoadPackage(nullptr, *MapPath, LOAD_None);
		if (!Detail || !Mat || !Package) { return 1; }
		Package->FullyLoad();
		UWorld* World = UWorld::FindWorldInPackage(Package);
		if (!World) { return 1; }
		constexpr int32 N = 256;
		TArray<FColor> Pixels; Pixels.SetNumUninitialized(N*N);
		auto Hash = [](int32 X, int32 Y, int32 Period)
		{
			uint32 H = HashCombine(GetTypeHash((X+Period)%Period), GetTypeHash((Y+Period)%Period));
			H ^= H >> 16; H *= 0x7feb352du; H ^= H >> 15; H *= 0x846ca68bu; H ^= H >> 16;
			return (H & 65535) / 65535.0f;
		};
		for (int32 Y=0; Y<N; ++Y) for (int32 X=0; X<N; ++X)
		{
			float Sum=0, Weight=0;
			for (int32 Period=4; Period<=128; Period*=2)
			{
				const float GX = X*float(Period)/N, GY = Y*float(Period)/N;
				const int32 IX=FMath::FloorToInt(GX), IY=FMath::FloorToInt(GY);
				const float FX=FMath::SmoothStep(0.f,1.f,GX-IX), FY=FMath::SmoothStep(0.f,1.f,GY-IY);
				const float A=FMath::Lerp(Hash(IX,IY,Period),Hash(IX+1,IY,Period),FX);
				const float B=FMath::Lerp(Hash(IX,IY+1,Period),Hash(IX+1,IY+1,Period),FX);
				const float W=4.0f/Period; Sum += FMath::Lerp(A,B,FY)*W; Weight += W;
			}
			const uint8 V = FMath::Clamp(FMath::RoundToInt(255*Sum/Weight),0,255);
			Pixels[Y*N+X] = FColor(V,V,V,255);
		}
		Detail->Modify(); Detail->Source.Init(N,N,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(Pixels.GetData()));
		Detail->PostEditChange();
		Mat->Modify();
		for (UMaterialExpression* E : Mat->GetExpressionCollection().Expressions)
		{
			if (UMaterialExpressionLinearInterpolate* L = Cast<UMaterialExpressionLinearInterpolate>(E))
			{ L->ConstA = 0.82f; L->ConstB = 1.15f; }
		}
		Mat->PostEditChange();
		AAshboundWorldScenery* Scenery = nullptr;
		for (TActorIterator<AAshboundWorldScenery> It(World); It; ++It) { Scenery=*It; break; }
		if (Scenery && !Scenery->ActorHasTag(TEXT("SignBoards")))
		{
			TArray<FTransform> Boards, Posts, DirectionMarks;
			TArray<ATextRenderActor*> LegacyText;
			for (TActorIterator<ATextRenderActor> It(World); It; ++It)
			{
				const FVector P=It->GetActorLocation(), Facing=It->GetActorForwardVector();
				Boards.Add(FTransform(It->GetActorRotation(), P-Facing*28, FVector(0.25,10,2.2)));
				Posts.Add(FTransform(FRotator::ZeroRotator, P-FVector(0,0,150)-Facing*28, FVector(0.5,0.5,2)));
				const FVector Side(-Facing.Y, Facing.X, 0);
				DirectionMarks.Add(FTransform(FRotator(0, It->GetActorRotation().Yaw + 35, 0), P-Facing*28+Facing*75+Side*55, FVector(1.4,0.35,0.35)));
				DirectionMarks.Add(FTransform(FRotator(0, It->GetActorRotation().Yaw - 35, 0), P-Facing*28+Facing*75-Side*55, FVector(1.4,0.35,0.35)));
				LegacyText.Add(*It);
			}
			UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			UMaterial* Timber = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/World/M_World_M_DarkTimber"));
			Scenery->AddCluster(Cube, Timber, Boards, false);
			Scenery->AddCluster(Cylinder, Timber, Posts, false);
			Scenery->AddCluster(Cube, Timber, DirectionMarks, false);
			for (ATextRenderActor* Text : LegacyText) { if (IsValid(Text)) { World->DestroyActor(Text); } }
			Scenery->Tags.Add(TEXT("SignBoards")); Scenery->MarkPackageDirty();
		}
		// Earlier world builds used free-standing text. Remove it even if the boards
		// were already added by a previous RefineSurface run.
		TArray<ATextRenderActor*> LegacyText;
		for (TActorIterator<ATextRenderActor> It(World); It; ++It) { LegacyText.Add(*It); }
		for (ATextRenderActor* Text : LegacyText) { if (IsValid(Text)) { World->DestroyActor(Text); } }
		return Save(Detail) && Save(Mat) && Save(World, true) ? 0 : 1;
	}
	if (Params.Contains(TEXT("FixGroundMaterial")))
	{
		UMaterial* Mat = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/World/M_WorldGround"));
		if (!Mat) { return 1; }
		Mat->Modify();
		for (UMaterialExpression* Expr : Mat->GetExpressionCollection().Expressions)
		{
			if (UMaterialExpressionTextureSample* Sample = Cast<UMaterialExpressionTextureSample>(Expr);
				Sample && Sample->Texture && Sample->Texture->GetName() == TEXT("T_WorldGroundDetail"))
			{ Sample->SamplerType = SAMPLERTYPE_LinearGrayscale; }
		}
		Mat->PostEditChange();
		return Save(Mat) ? 0 : 1;
	}
	if (Params.Contains(TEXT("FinishWorld")))
	{
		UPackage* Package = LoadPackage(nullptr, *MapPath, LOAD_None);
		if (!Package) { return 1; }
		Package->FullyLoad();
		UWorld* World = UWorld::FindWorldInPackage(Package);
		if (!World) { return 1; }
		AAshboundWorldScenery* Scenery = nullptr;
		for (TActorIterator<AAshboundWorldScenery> It(World); It; ++It) { Scenery = *It; break; }
		if (!Scenery) { return 1; }
		if (Scenery->ActorHasTag(TEXT("WorldFinished"))) { return 0; }
		UMaterial* Rim = MakeRimMaterial();
		UStaticMesh* Grass = MakeGrass();
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterial* Stone = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/World/M_World_M_StoneFloor"));
		UMaterial* Red = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/World/M_World_M_ToriiCrimson"));
		if (!Rim || !Grass || !Cube || !Cylinder || !Stone || !Red) { return 1; }
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			if (UStaticMeshComponent* C = It->GetStaticMeshComponent(); C && C->GetStaticMesh() && C->GetStaticMesh()->GetName() == TEXT("SM_AshboundTerrain"))
			{ C->Modify(); C->SetCastShadow(false); }
		}
		for (TActorIterator<AAshboundBossCharacter> It(World); It; ++It)
		{
			It->Modify(); It->GuardianRimMaterial = Rim;
			const FVector P = It->GetActorLocation();
			It->GuardianRimColor = P.X < 0 ? FLinearColor(0.09f, 0.30f, 0.12f) :
				(P.Y < 0 ? FLinearColor(0.34f, 0.12f, 0.035f) : FLinearColor(0.18f, 0.10f, 0.35f));
		}
		FRandomStream Random(90217);
		TArray<FTransform> GrassInstances;
		for (const FVector2D Site : {Refuge, Junction, Grove, Foundry, Citadel})
		for (int32 I = 0; I < 1800; ++I)
		{
			const float A = Random.FRandRange(0, 2 * PI), R = FMath::Sqrt(Random.FRand()) * 6500;
			const FVector2D P = Site + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
			if (TrailDistance(P) < 1000 || Random.FRand() < 0.15f) { continue; }
			const float S = Random.FRandRange(0.65f, 1.35f);
			GrassInstances.Add(FTransform(FRotator(0, Random.FRandRange(0,360), 0), FVector(P.X, P.Y, SurfaceHeight(P)-12), FVector(S)));
		}
		Scenery->AddCluster(Grass, nullptr, GrassInstances, false, false);
		TArray<FTransform> StoneBlocks, Pillars, Caps;
		const FVector2D Destinations[] = {Refuge, Grove, Foundry, Citadel};
		for (int32 I = 0; I < UE_ARRAY_COUNT(Destinations); ++I)
		{
			const FVector2D D = Destinations[I] - Junction;
			const FVector2D Side = FVector2D(-D.Y, D.X).GetSafeNormal();
			const FVector2D P = Junction + D * (0.43 + I * 0.035) + Side * 2600;
			const float Z = SurfaceHeight(P);
			auto Box = [&](TArray<FTransform>& List, FVector2D Q, float Bottom, FVector Size, float Yaw = 0)
			{ List.Add(FTransform(FRotator(0,Yaw,0), FVector(Q.X,Q.Y,Bottom+Size.Z*0.5f), Size / 100.0)); };
			Box(StoneBlocks, P, Z-180, FVector(900, 800, 260));
			Box(Pillars, P + FVector2D(-290,0), Z+80, FVector(150,150,560));
			Box(Pillars, P + FVector2D(290,0), Z+80, FVector(150,150,560));
			Box(Caps, P, Z+640, FVector(820,210,110));
			// Rest points mark the paths between the crossroads and the courts.
			World->SpawnActor<ASculptorsIdol>(FVector(P.X, P.Y + 580, SurfaceHeight(P + FVector2D(0,580))), FRotator::ZeroRotator);
		}
		Scenery->AddCluster(Cube, Stone, StoneBlocks, true);
		Scenery->AddCluster(Cylinder, Stone, Pillars, true);
		Scenery->AddCluster(Cube, Red, Caps, true);
		Scenery->Tags.Add(TEXT("WorldFinished")); Scenery->MarkPackageDirty();
		const bool bSaved = Save(World, true);
		UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Finished world with %d grass instances and four waystones, save=%d"), GrassInstances.Num(), bSaved);
		return bSaved ? 0 : 1;
	}
	if (Params.Contains(TEXT("FinalizeNavigation")))
	{
		UPackage* Package = LoadPackage(nullptr, *MapPath, LOAD_None);
		if (!Package) { return 1; }
		Package->FullyLoad();
		UWorld* World = UWorld::FindWorldInPackage(Package);
		if (!World) { return 1; }
		TArray<ARecastNavMesh*> Data;
		for (TActorIterator<ARecastNavMesh> It(World); It; ++It)
		{
			Data.Add(*It);
			UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Nav data %s mode=%d"), *It->GetName(), int32(It->GetRuntimeGenerationMode()));
		}
		if (Data.IsEmpty()) { return 1; }
		Data.Sort([](const ARecastNavMesh& A, const ARecastNavMesh& B) { return A.GetName() < B.GetName(); });
		ARecastNavMesh* Keep = Data[0];
		for (int32 I = 1; I < Data.Num(); ++I) { World->DestroyActor(Data[I]); }
		if (FEnumProperty* P = FindFProperty<FEnumProperty>(Keep->GetClass(), TEXT("RuntimeGeneration")))
		{ P->GetUnderlyingProperty()->SetIntPropertyValue(P->ContainerPtrToValuePtr<void>(Keep), static_cast<int64>(ERuntimeGenerationType::Dynamic)); }
		if (FBoolProperty* P = FindFProperty<FBoolProperty>(Keep->GetClass(), TEXT("bForceRebuildOnLoad"))) { P->SetPropertyValue_InContainer(Keep, true); }
		Keep->MarkPackageDirty();
		UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Keeping %s mode=%d"), *Keep->GetName(), int32(Keep->GetRuntimeGenerationMode()));
		return Save(World, true) ? 0 : 1;
	}
	if (Params.Contains(TEXT("RepairWorldNavigation")))
	{
		UPackage* Package = LoadPackage(nullptr, *MapPath, LOAD_None);
		if (!Package) { return 1; }
		Package->FullyLoad();
		UWorld* World = UWorld::FindWorldInPackage(Package);
		if (!World || !World->GetWorldSettings()) { return 1; }
		AWorldSettings* Settings = World->GetWorldSettings();
		FObjectProperty* ConfigProperty = FindFProperty<FObjectProperty>(AWorldSettings::StaticClass(), TEXT("NavigationSystemConfig"));
		if (!ConfigProperty) { return 1; }
		UNavigationSystemModuleConfig* Config = Cast<UNavigationSystemModuleConfig>(Settings->GetNavigationSystemConfig());
		if (!Config) { Config = NewObject<UNavigationSystemModuleConfig>(Settings, NAME_None, RF_Transactional); }
		Config->NavigationSystemClass = FSoftClassPath(TEXT("/Script/NavigationSystem.NavigationSystemV1"));
		Settings->Modify();
		ConfigProperty->SetObjectPropertyValue_InContainer(Settings, Config);
		if (!World->IsInitialized()) { World->InitWorld(); }
		if (!FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{ FNavigationSystem::AddNavigationSystemToWorld(*World, FNavigationSystemRunMode::EditorMode, Config); }
		const FVector CourtCenters[] = { FVector(Grove.X, Grove.Y, 950), FVector(Foundry.X, Foundry.Y, 300), FVector(Citadel.X, Citadel.Y, 1250) };
		int32 Volumes = 0;
		for (TActorIterator<ANavMeshBoundsVolume> It(World); It; ++It)
		{
			SetCourtBrush(*It);
			if (Volumes < UE_ARRAY_COUNT(CourtCenters))
			{
				It->GetBrushComponent()->SetMobility(EComponentMobility::Movable);
				It->SetActorLocation(CourtCenters[Volumes]);
				It->GetBrushComponent()->UpdateComponentToWorld();
				It->GetBrushComponent()->SetMobility(EComponentMobility::Static);
			}
			++Volumes;
			UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Court nav actor=%s bounds=%s"), *It->GetActorLocation().ToString(), *It->GetComponentsBoundingBox(true).ToString());
			if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)) { Nav->OnNavigationBoundsUpdated(*It); }
		}
		if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			ANavigationData* Data = Nav->GetDefaultNavDataInstance(FNavigationSystem::Create);
			UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Default navigation data: %s"), *GetNameSafe(Data));
			if (Data)
			{
				if (FEnumProperty* P = FindFProperty<FEnumProperty>(Data->GetClass(), TEXT("RuntimeGeneration")))
				{ P->GetUnderlyingProperty()->SetIntPropertyValue(P->ContainerPtrToValuePtr<void>(Data), static_cast<int64>(ERuntimeGenerationType::Dynamic)); }
				Data->MarkPackageDirty();
			}
			Nav->Tick(0); FNavigationSystem::Build(*World);
		}
		for (TActorIterator<ARecastNavMesh> It(World); It; ++It)
		{
			if (FEnumProperty* P = FindFProperty<FEnumProperty>(ARecastNavMesh::StaticClass(), TEXT("RuntimeGeneration")))
			{ P->GetUnderlyingProperty()->SetIntPropertyValue(P->ContainerPtrToValuePtr<void>(*It), static_cast<int64>(ERuntimeGenerationType::Dynamic)); }
			if (FBoolProperty* P = FindFProperty<FBoolProperty>(ARecastNavMesh::StaticClass(), TEXT("bForceRebuildOnLoad")))
			{ P->SetPropertyValue_InContainer(*It, true); }
			It->MarkPackageDirty();
		}
		const bool bSaved = Save(World, true);
		UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Navigation config saved, volumes=%d save=%d"), Volumes, bSaved);
		return bSaved && Volumes == 3 ? 0 : 1;
	}
	if (Params.Contains(TEXT("PolishWorld")))
	{
		UPackage* Package = LoadPackage(nullptr, *MapPath, LOAD_None);
		if (!Package) { return 1; }
		Package->FullyLoad();
		UWorld* World = UWorld::FindWorldInPackage(Package);
		if (!World) { return 1; }
		UMaterial* GroundMat = MakeGroundMaterial();
		if (!GroundMat) { return 1; }
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			UStaticMeshComponent* C = It->GetStaticMeshComponent();
			if (C && C->GetStaticMesh() && C->GetStaticMesh()->GetName() == TEXT("SM_AshboundTerrain"))
			{ C->Modify(); C->SetMaterial(0, GroundMat); }
		}
		for (TActorIterator<AAshboundWorldScenery> It(World); It; ++It)
		{
			TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Components(*It);
			for (UHierarchicalInstancedStaticMeshComponent* C : Components)
			{
				UMaterial* Original = Cast<UMaterial>(C->GetMaterial(0));
				if (Original && Original->GetPathName().StartsWith(TEXT("/Game/Ashbound/Materials/")))
				{
					if (UMaterial* Copy = MakeInstancedMaterial(Original)) { C->Modify(); C->SetMaterial(0, Copy); }
				}
			}
		}
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent()))
			{
				Sun->Modify(); Sun->SetAtmosphereSunLight(true); Sun->SetIntensity(6.0f);
				Sun->SetLightColor(FLinearColor(1.0f, 0.83f, 0.66f), false);
			}
		}
		for (TActorIterator<ASkyLight> It(World); It; ++It)
		{
			It->GetLightComponent()->SetLightColor(FLinearColor(0.8f, 0.88f, 1.0f));
			It->GetLightComponent()->SetIntensity(1.5f);
		}
		const bool bSaved = Save(World, true);
		UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Polished ground, scenery materials and daylight; save=%d"), bSaved);
		return bSaved ? 0 : 1;
	}
	if (Params.Contains(TEXT("EnrichExisting")))
	{
		UPackage* Package = LoadPackage(nullptr, *MapPath, LOAD_None);
		if (!Package) { return 1; }
		Package->FullyLoad();
		UWorld* Existing = UWorld::FindWorldInPackage(Package);
		if (!Existing) { return 1; }
		bool bHasNavBounds = false;
		for (TActorIterator<ANavMeshBoundsVolume> It(Existing); It; ++It) { bHasNavBounds = true; break; }
		if (!Existing->IsInitialized()) { Existing->InitWorld(); }
		if (!bHasNavBounds)
		{
			const TPair<FVector2D, float> Courts[] = { {Grove, 450}, {Foundry, -200}, {Citadel, 750} };
			for (const auto& Court : Courts)
			{
				ANavMeshBoundsVolume* Nav = Existing->SpawnActor<ANavMeshBoundsVolume>(FVector(Court.Key.X, Court.Key.Y, Court.Value + 500), FRotator::ZeroRotator);
				if (!Nav) { return 1; }
				Nav->Brush = NewObject<UModel>(Nav, NAME_None, RF_Transactional);
				Nav->Brush->Initialize(Nav, true);
				UCubeBuilder* Builder = NewObject<UCubeBuilder>();
				Builder->X = 15000; Builder->Y = 15000; Builder->Z = 5000;
				Builder->Build(Existing, Nav);
				Nav->GetBrushComponent()->Brush = Nav->Brush;
				Nav->GetBrushComponent()->BuildSimpleBrushCollision();
				Nav->GetBrushComponent()->UpdateBounds();
				Nav->PostEditChange();
			}
		}
		struct FSign { FVector2D P; float Z; FVector2D Facing; };
		const FSign Signs[] = {
			{Refuge + FVector2D(800,-700), 0, FVector2D(-1,0)},
			{Junction + FVector2D(-900,-900), 200, Refuge - Junction},
			{Grove + FVector2D(4700,-500), 450, Junction - Grove},
			{Foundry + FVector2D(-4700,-500), -200, Junction - Foundry},
			{Citadel + FVector2D(-4700,-500), 750, Junction - Citadel}
		};
		TArray<ATextRenderActor*> LegacyText;
		for (TActorIterator<ATextRenderActor> It(Existing); It; ++It) { LegacyText.Add(*It); }
		for (ATextRenderActor* Text : LegacyText) { if (IsValid(Text)) { Existing->DestroyActor(Text); } }
		AAshboundWorldScenery* ExistingScenery = nullptr;
		for (TActorIterator<AAshboundWorldScenery> It(Existing); It; ++It) { ExistingScenery = *It; break; }
		if (ExistingScenery && !ExistingScenery->ActorHasTag(TEXT("SignBoards")))
		{
			UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			UMaterial* Timber = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/World/M_World_M_DarkTimber"));
			if (Cube && Cylinder && Timber)
			{
				TArray<FTransform> Boards, Posts, ArrowMarks;
				for (const FSign& S : Signs)
				{
					const FVector2D Direction = S.Facing.GetSafeNormal();
					const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
					const FVector2D Tip = S.P + Direction * 480.0f;
					const FVector2D Side(-Direction.Y, Direction.X);
					Posts.Add(FTransform(FRotator::ZeroRotator, FVector(S.P.X, S.P.Y, S.Z + 125), FVector(.55,.55,2.5)));
					Boards.Add(FTransform(FRotator(0, Yaw, 0), FVector(S.P.X + Direction.X * 150, S.P.Y + Direction.Y * 150, S.Z + 220), FVector(6.2,.8,1.65)));
					ArrowMarks.Add(FTransform(FRotator(0, Yaw + 35, 0), FVector(Tip.X + Side.X*55, Tip.Y + Side.Y*55, S.Z + 220), FVector(1.4,.35,.35)));
					ArrowMarks.Add(FTransform(FRotator(0, Yaw - 35, 0), FVector(Tip.X - Side.X*55, Tip.Y - Side.Y*55, S.Z + 220), FVector(1.4,.35,.35)));
				}
				ExistingScenery->AddCluster(Cylinder, Timber, Posts, false);
				ExistingScenery->AddCluster(Cube, Timber, Boards, false);
				ExistingScenery->AddCluster(Cube, Timber, ArrowMarks, false);
				ExistingScenery->Tags.Add(TEXT("SignBoards")); ExistingScenery->MarkPackageDirty();
			}
		}
		if (ExistingScenery && !ExistingScenery->ActorHasTag(TEXT("MarketStalls")))
		{
			UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			UMaterial* Timber = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/World/M_World_M_DarkTimber"));
			UMaterial* Roof = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/World/M_World_M_RoofSlate"));
			UMaterial* Red = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/World/M_World_M_ToriiCrimson"));
			if (Cube && Cylinder && Timber && Roof && Red)
			{
				TArray<FTransform> Counters, CounterTops, Posts, Canopies, CanopiesAlt, CanopyTrim, Crates, Barrels;
				for (int32 Stall = 0; Stall < 2; ++Stall)
				{
					const FVector P(Refuge.X - 900 + Stall * 1900, Refuge.Y + 4150, 0);
					const FRotator Rotation(0, Stall == 0 ? -8.0f : 7.0f, 0);
					auto Box = [&](TArray<FTransform>& Items, FVector LocalCenter, FVector Size)
					{
						Items.Add(FTransform(Rotation, P + Rotation.RotateVector(LocalCenter), Size / 100.0));
					};
					Box(Counters, FVector(0, 0, 85), FVector(920, 230, 170));
					Box(CounterTops, FVector(0, 0, 177), FVector(1000, 300, 30));
					for (float X : {-390.0f, 390.0f})
					for (float Y : {-180.0f, 180.0f})
					{
						Box(Posts, FVector(X, Y, 335), FVector(48, 48, 360));
					}
					Box(Stall == 0 ? Canopies : CanopiesAlt, FVector(0, 0, 560), FVector(1120, 600, 70));
					Box(CanopyTrim, FVector(-285, 0, 600), FVector(48, 610, 22));
					Box(CanopyTrim, FVector(285, 0, 600), FVector(48, 610, 22));
					for (int32 Crate = 0; Crate < 3; ++Crate)
					{
						const float X = -250.0f + Crate * 250.0f;
						Box(Crates, FVector(X, 305, 90), FVector(190, 190, 180));
					}
					for (float X : {-470.0f, 470.0f})
					{
						Barrels.Add(FTransform(Rotation, P + Rotation.RotateVector(FVector(X, 310, 95)), FVector(1.05, 1.05, 1.9)));
					}
				}
				ExistingScenery->AddCluster(Cube, Timber, Counters, true);
				ExistingScenery->AddCluster(Cube, Roof, CounterTops, false);
				ExistingScenery->AddCluster(Cube, Timber, Posts, false);
				ExistingScenery->AddCluster(Cube, Red, Canopies, false);
				ExistingScenery->AddCluster(Cube, Roof, CanopiesAlt, false);
				ExistingScenery->AddCluster(Cube, Red, CanopyTrim, false);
				ExistingScenery->AddCluster(Cube, Timber, Crates, true);
				ExistingScenery->AddCluster(Cylinder, Timber, Barrels, true);
				ExistingScenery->Tags.Add(TEXT("MarketStalls")); ExistingScenery->MarkPackageDirty();
			}
		}
		if (!bHasNavBounds) if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Existing))
		{
			for (TActorIterator<ANavMeshBoundsVolume> It(Existing); It; ++It) { NavSys->OnNavigationBoundsUpdated(*It); }
			NavSys->Tick(0);
			FNavigationSystem::Build(*Existing);
		}
		for (TActorIterator<ARecastNavMesh> It(Existing); It; ++It)
		{
			if (FEnumProperty* P = FindFProperty<FEnumProperty>(ARecastNavMesh::StaticClass(), TEXT("RuntimeGeneration")))
			{ P->GetUnderlyingProperty()->SetIntPropertyValue(P->ContainerPtrToValuePtr<void>(*It), static_cast<int64>(ERuntimeGenerationType::Dynamic)); }
			It->MarkPackageDirty();
			UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Navigation tiles: %d"), It->GetNavMeshTilesCount());
		}
		const bool bSaved = Save(Existing, true);
		UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Enrichment save result %d"), bSaved);
		return bSaved ? 0 : 1;
	}
	if (FPaths::FileExists(File))
	{
		UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Map already exists. Preserving it."));
		return 0;
	}
	UStaticMesh* Terrain = MakeTerrain();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UBlueprint* BossBP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundBoss.BP_AshboundBoss"));
	UBlueprint* GameMode = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundGameMode.BP_AshboundGameMode"));
	if (!Terrain || !Cube || !Cylinder || !BossBP || !BossBP->GeneratedClass || !GameMode || !GameMode->GeneratedClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[AshboundWorld] Required assets unavailable."));
		return 1;
	}
	UPackage* Pkg = CreatePackage(*MapPath);
	UWorldFactory* Factory = NewObject<UWorldFactory>();
	Factory->bInformEngineOfWorld = false;
	Factory->bCreateWorldPartition = false;
	Factory->WorldType = EWorldType::Editor;
	UWorld* World = Cast<UWorld>(Factory->FactoryCreateNew(UWorld::StaticClass(), Pkg, TEXT("L_AshboundWorld"), RF_Public | RF_Standalone, nullptr, GWarn));
	if (!World) { return 1; }
	if (AWorldSettings* Settings = World->GetWorldSettings())
	{
		if (FObjectProperty* P = FindFProperty<FObjectProperty>(AWorldSettings::StaticClass(), TEXT("NavigationSystemConfig")))
		{
			UNavigationSystemModuleConfig* Config = NewObject<UNavigationSystemModuleConfig>(Settings, TEXT("WorldNavigationConfig"), RF_Transactional);
			Config->NavigationSystemClass = FSoftClassPath(TEXT("/Script/NavigationSystem.NavigationSystemV1"));
			P->SetObjectPropertyValue_InContainer(Settings, Config);
			if (!FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
			{ FNavigationSystem::AddNavigationSystemToWorld(*World, FNavigationSystemRunMode::EditorMode, Config); }
		}
	}
	AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>();
	if (!Ground) { return 1; }
	Ground->SetActorLabel(TEXT("World terrain"));
	Ground->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Ground->GetStaticMeshComponent()->SetStaticMesh(Terrain);
	if (UMaterial* GroundMaterial = MakeGroundMaterial()) { Ground->GetStaticMeshComponent()->SetMaterial(0, GroundMaterial); }
	Ground->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
	Ground->GetStaticMeshComponent()->SetMobility(EComponentMobility::Static);

	AAshboundWorldScenery* Scenery = World->SpawnActor<AAshboundWorldScenery>();
	struct FGroup { UStaticMesh* Mesh; UMaterialInterface* Mat; bool bCollision; TArray<FTransform> Items; };
	TArray<FGroup> Groups;
	auto Instance = [&](UStaticMesh* Mesh, UMaterialInterface* Mat, FVector Pos, FVector Size, float Yaw, bool bCollision)
	{
		if (!Mesh) { return; }
		int32 Index = Groups.IndexOfByPredicate([&](const FGroup& G) { return G.Mesh == Mesh && G.Mat == Mat && G.bCollision == bCollision; });
		if (Index == INDEX_NONE) { Index = Groups.Add({Mesh, Mat, bCollision, {}}); }
		const FBox Box = Mesh->GetBoundingBox();
		const FVector Ext = Box.GetSize();
		if (Ext.GetMin() <= 0) { return; }
		const FVector Scale = Size / Ext;
		const FQuat Rot = FRotator(0, Yaw, 0).Quaternion();
		const FVector Offset = Rot.RotateVector(FVector(Box.GetCenter().X * Scale.X, Box.GetCenter().Y * Scale.Y, Box.Min.Z * Scale.Z));
		Groups[Index].Items.Add(FTransform(Rot, Pos - Offset, Scale));
	};
	auto Mat = [](const TCHAR* Path) -> UMaterialInterface* { return MakeInstancedMaterial(LoadObject<UMaterial>(nullptr, Path)); };
	UMaterialInterface* Stone = Mat(TEXT("/Game/Ashbound/Materials/M_StoneFloor.M_StoneFloor"));
	UMaterialInterface* Wall = Mat(TEXT("/Game/Ashbound/Materials/M_TempleWall.M_TempleWall"));
	UMaterialInterface* Timber = Mat(TEXT("/Game/Ashbound/Materials/M_DarkTimber.M_DarkTimber"));
	UMaterialInterface* Roof = Mat(TEXT("/Game/Ashbound/Materials/M_RoofSlate.M_RoofSlate"));
	UMaterialInterface* Red = Mat(TEXT("/Game/Ashbound/Materials/M_ToriiCrimson.M_ToriiCrimson"));
	UStaticMesh* Torii = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/Blender/SM_AshboundTorii.SM_AshboundTorii"));
	UStaticMesh* Pine = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/Blender/SM_PineTree.SM_PineTree"));
	UStaticMesh* Maple = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/Blender/SM_MapleTree.SM_MapleTree"));
	UStaticMesh* GroveHouse = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/OriginalWorld/Grove/SM_Grove_House.SM_Grove_House"));
	UStaticMesh* FoundryHouse = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/OriginalWorld/Foundry/SM_Foundry_House.SM_Foundry_House"));
	UStaticMesh* CitadelHouse = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/OriginalWorld/Citadel/SM_Citadel_House.SM_Citadel_House"));
	auto Place = [&](UStaticMesh* M, UMaterialInterface* Material, FVector2D P, float Z, FVector Size, float Yaw = 0, bool Collision = true)
	{
		Instance(M, Material, FVector(P.X, P.Y, Z), Size, Yaw, Collision);
	};
	// Refuge houses use three authored facades and palettes so the village reads as
	// a place instead of six copies of one blockout. Keep a blockout fallback for
	// projects that have not imported the optional original house art yet.
	for (float Side : {-1.0f, 1.0f})
	for (int32 I = 0; I < 3; ++I)
	{
		const FVector2D P = Refuge + FVector2D(-2600 + I * 1800, Side * 2100);
		const int32 Variant = (I + (Side < 0 ? 1 : 0)) % 3;
		UStaticMesh* House = Variant == 0 ? GroveHouse : (Variant == 1 ? FoundryHouse : CitadelHouse);
		const float HouseYaw = Side > 0 ? 0.0f : 180.0f;
		if (House)
		{
			Place(House, nullptr, P, 0, FVector(1350, 980, 1120), HouseYaw, true);
		}
		else
		{
			Place(Cube, Wall, P, 0, FVector(1150, 850, 550));
			Place(Cube, Roof, P, 550, FVector(1300, 1000, 150));
			Place(Cube, Roof, P, 700, FVector(1050, 650, 140));
		}
	}
	// Two small market stalls give the road edge a human scale and a reason to
	// pause. Their canopies, counters, crate stacks and hanging lamps vary by bay.
	UStaticMesh* MarketSphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* ToroLantern = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/Blender/SM_ToroLantern.SM_ToroLantern"));
	for (int32 Stall = 0; Stall < 2; ++Stall)
	{
		const FVector2D P = Refuge + FVector2D(-900 + Stall * 1900, 4150);
		const float Yaw = Stall == 0 ? -8.0f : 7.0f;
		Place(Cube, Timber, P, 110, FVector(920, 230, 90), Yaw, true);
		Place(Cube, Roof, P + FVector2D(0, 20), 160, FVector(1010, 300, 35), Yaw, false);
		for (float X : {-390.0f, 390.0f})
		for (float Y : {-170.0f, 170.0f})
		{
			const FVector2D Post = P + FVector2D(X, Y).GetRotated(Yaw);
			Place(Cylinder, Timber, Post, 150, FVector(34, 34, 340), Yaw, false);
		}
		Place(Cube, Stall == 0 ? Red : Roof, P + FVector2D(0, 0), 460, FVector(1080, 560, 70), Yaw, false);
		Place(Cube, Timber, P + FVector2D(-230, -265).GetRotated(Yaw), 485, FVector(540, 55, 65), Yaw, false);
		Place(Cube, Timber, P + FVector2D(230, -265).GetRotated(Yaw), 485, FVector(540, 55, 65), Yaw, false);
		for (int32 Crate = 0; Crate < 3; ++Crate)
		{
			const float X = -260.0f + Crate * 230.0f;
			Place(Cube, Timber, P + FVector2D(X, 285).GetRotated(Yaw), 0, FVector(190, 190, 180), Yaw, true);
			Place(Cube, Roof, P + FVector2D(X, 285).GetRotated(Yaw), 180, FVector(200, 200, 24), Yaw, false);
		}
		if (ToroLantern)
		{
			const FVector2D LampPos = P + FVector2D(0, -200).GetRotated(Yaw);
			Place(ToroLantern, nullptr, LampPos, 450, FVector(90, 90, 180), Yaw, false);
		}
		else if (MarketSphere)
		{
			Place(MarketSphere, Red, P + FVector2D(0, -200).GetRotated(Yaw), 455, FVector(45, 45, 45), Yaw, false);
		}
	}
	Place(Torii, Red, Refuge + FVector2D(3000, 0), 0, FVector(1100, 450, 850), 90, false);
	// Grove shrine and a ring of standing stones.
	for (int32 I = 0; I < 12; ++I)
	{
		const float A = I * 2 * PI / 12;
		const FVector2D P = Grove + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 4300;
		Place(Cylinder, Stone, P, 0, FVector(380, 380, 850 + (I % 3) * 220));
	}
	Place(Torii, Red, Grove + FVector2D(4800, 0), 0, FVector(1400, 500, 1050), 90, false);
	// Foundry: broken industrial terraces and tall chimneys.
	for (int32 I = 0; I < 8; ++I)
	{
		const float A = (I + 0.5f) * 2 * PI / 8;
		const FVector2D P = Foundry + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 4900;
		Place(Cube, Wall, P, 0, FVector(1100, 1100, 650), FMath::RadiansToDegrees(A));
		Place(Cylinder, Timber, P, 650, FVector(470, 470, 1600 + (I % 3) * 450));
	}
	// Citadel: a broken outer court and a stepped skyline.
	for (int32 I = 0; I < 12; ++I)
	{
		const float A = (I + 0.5f) * 2 * PI / 12;
		const FVector2D P = Citadel + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 5100;
		Place(Cube, Stone, P, 0, FVector(800, 800, 1100), FMath::RadiansToDegrees(A));
		Place(Cube, Roof, P, 1100, FVector(920, 920, 220), FMath::RadiansToDegrees(A));
		if (I % 3 == 0)
		{
			Place(Cube, Wall, P, 1320, FVector(620, 620, 1050));
			Place(Cube, Roof, P, 2370, FVector(760, 760, 180));
		}
	}
	// A central waystone makes the route junction visible from a distance.
	Place(Cylinder, Stone, Junction + FVector2D(0, 2700), 200, FVector(700, 700, 1800));
	Place(Cube, Red, Junction + FVector2D(0, 2700), 2000, FVector(900, 900, 200));

	auto Sign = [&](FVector2D P, float Z, FVector2D Facing)
	{
		const FVector2D Direction = Facing.GetSafeNormal();
		const FVector2D Side(-Direction.Y, Direction.X);
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
		const FVector2D BoardCenter = P + Direction * 150.0f;
		const FVector2D ArrowTip = P + Direction * 500.0f;
		Place(Cylinder, Timber, P, Z, FVector(62, 62, 300), 0, false);
		Place(Cube, Timber, BoardCenter, Z + 150, FVector(640, 90, 165), Yaw, false);
		Place(Cube, Roof, BoardCenter + Side * 35.0f, Z + 295, FVector(560, 16, 20), Yaw, false);
		Place(Cube, Roof, ArrowTip + Side * 55.0f, Z + 205, FVector(150, 34, 30), Yaw + 38, false);
		Place(Cube, Roof, ArrowTip - Side * 55.0f, Z + 205, FVector(150, 34, 30), Yaw - 38, false);
	};
	Sign(Refuge + FVector2D(800, -700), 0, FVector2D(-1, 0));
	Sign(Junction + FVector2D(-900, -900), 200, Refuge - Junction);
	Sign(Grove + FVector2D(4700, -500), 450, Junction - Grove);
	Sign(Foundry + FVector2D(-4700, -500), -200, Junction - Foundry);
	Sign(Citadel + FVector2D(-4700, -500), 750, Junction - Citadel);

	FRandomStream Random(73821);
	for (int32 I = 0; I < 2100; ++I)
	{
		const FVector2D P(Random.FRandRange(-105000, 105000), Random.FRandRange(-105000, 105000));
		if (TrailDistance(P) < 4200 || FVector2D::Distance(P, Refuge) < 8500 || FVector2D::Distance(P, Grove) < 6500 ||
			FVector2D::Distance(P, Foundry) < 7000 || FVector2D::Distance(P, Citadel) < 7000 || P.Size() < 6000) { continue; }
		const float H = Height(P) - 80;
		const float Tall = Random.FRandRange(550, 1450);
		Place(I % 3 == 0 ? Maple : Pine, nullptr, P, H, FVector(Tall * 0.65f, Tall * 0.65f, Tall), Random.FRandRange(0, 360), false);
	}
	if (Scenery)
	{
		for (const FGroup& G : Groups) { Scenery->AddCluster(G.Mesh, G.Mat, G.Items, G.bCollision); }
		Scenery->Tags.Add(TEXT("SignBoards"));
		Scenery->Tags.Add(TEXT("MarketStalls"));
		Scenery->MarkPackageDirty();
	}
	ADirectionalLight* SunActor = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 4000), FRotator(-35, -45, 0));
	World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, -500), FRotator::ZeroRotator);
	ConfigureAshboundTrialLighting(World);
	if (SunActor)
	{
		if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(SunActor->GetLightComponent()))
		{ Sun->SetAtmosphereSunLight(true); Sun->SetIntensity(6); Sun->SetLightColor(FLinearColor(1, 0.83f, 0.66f), false); }
	}
	World->SpawnActor<APlayerStart>(FVector(Refuge.X - 1800, Refuge.Y, 120), FRotator::ZeroRotator);
	auto Idol = [&](FVector2D P, float Z) { World->SpawnActor<ASculptorsIdol>(FVector(P.X, P.Y, Z), FRotator::ZeroRotator); };
	Idol(Refuge + FVector2D(-1000, -700), 0);
	Idol(Junction + FVector2D(-800, -700), 200);
	struct FSite { FVector2D P; float Z; const TCHAR* Id; const TCHAR* Name; ECombatAIStyle Style; float Scale; float Health; int32 Bonus; };
	const FSite Sites[] = {
		{Grove, 450, TEXT("GroveGuardian"), TEXT("VAEL, WARDEN OF THE HOLLOW"), ECombatAIStyle::Duelist, 0.96f, 360, 500},
		{Foundry, -200, TEXT("FoundryGuardian"), TEXT("ORUN, THE CINDER KEEPER"), ECombatAIStyle::Aggressor, 1.10f, 460, 900},
		{Citadel, 750, TEXT("CitadelGuardian"), TEXT("ITHREN, THE HOLLOW REGENT"), ECombatAIStyle::Sentinel, 1.20f, 540, 1400}
	};
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FSite& Site : Sites)
	{
		Idol(Site.P + FVector2D(-3400, -1400), Site.Z);
		AAshboundBossCharacter* Boss = World->SpawnActor<AAshboundBossCharacter>(BossBP->GeneratedClass,
			FVector(Site.P.X, Site.P.Y, Site.Z + 125), FRotator(0, 180, 0), Spawn);
		if (!Boss) { UE_LOG(LogTemp, Error, TEXT("[AshboundWorld] Guardian spawn failed")); return 1; }
		Boss->SetActorLabel(Site.Name);
		Boss->SetActorScale3D(FVector(Site.Scale));
		Boss->BossDisplayName = FText::FromString(Site.Name);
		Boss->bUseArenaStoryEffects = false;
		if (UPostureComponent* P = Boss->GetPostureComponent()) { P->MaxHealth = Site.Health; }
		if (UCombatAIComponent* AI = Boss->GetCombatAIComponent()) { AI->CombatStyle = Site.Style; AI->bAwaitEncounterActivation = true; }
		AAshboundWorldEncounter* Encounter = World->SpawnActor<AAshboundWorldEncounter>(FVector(Site.P.X, Site.P.Y, Site.Z + 100), FRotator::ZeroRotator, Spawn);
		if (!Encounter) { return 1; }
		Encounter->LinkedGuardian = Boss;
		Encounter->GuardianId = Site.Id;
		Encounter->BonusAsh = Site.Bonus;
		// Restrict navigation generation to each encounter court.
		if (ANavMeshBoundsVolume* Nav = World->SpawnActor<ANavMeshBoundsVolume>(FVector(Site.P.X, Site.P.Y, Site.Z + 500), FRotator::ZeroRotator))
		{
			SetCourtBrush(Nav);
			Nav->GetBrushComponent()->SetMobility(EComponentMobility::Movable);
			Nav->SetActorLocation(FVector(Site.P.X, Site.P.Y, Site.Z + 500));
			Nav->GetBrushComponent()->SetMobility(EComponentMobility::Static);
			if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
			{ NavSys->OnNavigationBoundsUpdated(Nav); }
		}
	}
	FNavigationSystem::Build(*World);
	for (TActorIterator<ARecastNavMesh> It(World); It; ++It)
	{
		if (FEnumProperty* P = FindFProperty<FEnumProperty>(ARecastNavMesh::StaticClass(), TEXT("RuntimeGeneration")))
		{ P->GetUnderlyingProperty()->SetIntPropertyValue(P->ContainerPtrToValuePtr<void>(*It), static_cast<int64>(ERuntimeGenerationType::Dynamic)); }
		It->MarkPackageDirty();
		UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Navigation tiles: %d"), It->GetNavMeshTilesCount());
	}
	// The mountain rim provides a visual boundary. These supports prevent escape at the edge.
	AddAshboundFloorSupport(World, FVector(-119500, 0, 12000), FVector(500, 120000, 30000));
	AddAshboundFloorSupport(World, FVector(119500, 0, 12000), FVector(500, 120000, 30000));
	AddAshboundFloorSupport(World, FVector(0, -119500, 12000), FVector(120000, 500, 30000));
	AddAshboundFloorSupport(World, FVector(0, 119500, 12000), FVector(120000, 500, 30000));
	World->GetWorldSettings()->DefaultGameMode = GameMode->GeneratedClass;
	FAssetRegistryModule::AssetCreated(World);
	const bool bSaved = Save(World, true);
	World->DestroyWorld(false);
	UE_LOG(LogTemp, Display, TEXT("[AshboundWorld] Save result %d"), bSaved);
	return bSaved ? 0 : 1;
}
