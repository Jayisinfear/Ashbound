#include "AshboundSetupCommandlet.h"

#include "AshboundCharacter.h"
#include "AshboundGameMode.h"
#include "AshboundPlayerController.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/AshboundEnemy.h"
#include "AI/CombatAIComponent.h"
#include "Animation/AshboundAnimInstance.h"
#include "Animation/AshboundAnimNotifies.h"
#include "Combat/AshboundCameraShake.h"
#include "Combat/AshboundCombatTypes.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/WeaponTraceComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "UI/AshboundHUDWidget.h"
#include "World/BossArenaGate.h"
#include "World/AshboundExplorationReward.h"
#include "AshboundMapFloorHelpers.h"
#include "World/GrapplePoint.h"
#include "World/SculptorsIdol.h"

#include "AI/NavigationSystemBase.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimTypes.h"
#include "Animation/BlendSpace.h"
#include "Animation/Skeleton.h"
#include "AnimationGraph.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_Inertialization.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_RetargetPoseFromMesh.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_Slot.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AutomatedAssetImportData.h"
#include "BlendSpaceController.h"
#include "BlueprintNodeBinder.h"
#include "BlueprintVariableNodeSpawner.h"
#include "Blueprint/WidgetTree.h"
#include "Builders/CubeBuilder.h"
#include "Components/Border.h"
#include "Components/BrushComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/ProgressBar.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "EdGraph/EdGraphSchema.h"
#include "EdGraphSchema_K2.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Atmosphere/AtmosphericFog.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Factories/AnimBlueprintFactory.h"
#include "Factories/AnimMontageFactory.h"
#include "Factories/BlendSpaceFactoryNew.h"
#include "Factories/FbxAnimSequenceImportData.h"
#include "Factories/FbxFactory.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxSkeletalMeshImportData.h"
#include "Factories/WorldFactory.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionClamp.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDotProduct.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNoise.h"
#include "Materials/MaterialExpressionOneMinus.h"
#include "Materials/MaterialExpressionParticleColor.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Engine/TextureCube.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "ObjectTools.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "RetargetEditor/IKRetargetBatchOperation.h"
#include "RetargetEditor/IKRetargeterController.h"
#include "Retargeter/RetargetOps/PelvisMotionOp.h"
#include "Retargeter/IKRetargeter.h"
#include "Rig/IKRigDefinition.h"
#include "RigEditor/IKRigController.h"
#include "Sound/SoundWave.h"
#include "StaticMeshAttributes.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"

DEFINE_LOG_CATEGORY_STATIC(LogAshboundSetup, Log, All);

namespace
{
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

	bool SavePackageAsset(UObject* Asset)
	{
		if (!Asset)
		{
			return false;
		}
		UPackage* Pkg = Asset->GetOutermost();
		if (!Pkg)
		{
			return false;
		}
		Pkg->MarkPackageDirty();
		const FString Filename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), Pkg->ContainsMap() ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension());
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);

		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		SaveArgs.SaveFlags = SAVE_NoError;
		const bool bSaved = UPackage::SavePackage(Pkg, Asset, *Filename, SaveArgs);
		if (!bSaved)
		{
			UE_LOG(LogAshboundSetup, Error, TEXT("Failed to save %s -> %s"), *Pkg->GetName(), *Filename);
		}
		return bSaved;
	}

	UPackage* PreparePackage(const FString& PackagePath)
	{
		UPackage* Pkg = CreatePackage(*PackagePath);
		if (Pkg)
		{
			Pkg->FullyLoad();
		}
		return Pkg;
	}

	template <typename TAsset>
	TAsset* LoadOrNull(const FString& ObjectPath)
	{
		return Cast<TAsset>(StaticLoadObject(TAsset::StaticClass(), nullptr, *ObjectPath));
	}

	void AddBoxTriangles(
		FMeshDescription& MeshDesc,
		FStaticMeshAttributes& Attrs,
		FPolygonGroupID PG,
		const FVector3f& Min,
		const FVector3f& Max)
	{
		TVertexAttributesRef<FVector3f> Positions = Attrs.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attrs.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attrs.GetVertexInstanceUVs();

		const FVector3f Corners[8] = {
			FVector3f(Min.X, Min.Y, Min.Z),
			FVector3f(Max.X, Min.Y, Min.Z),
			FVector3f(Max.X, Max.Y, Min.Z),
			FVector3f(Min.X, Max.Y, Min.Z),
			FVector3f(Min.X, Min.Y, Max.Z),
			FVector3f(Max.X, Min.Y, Max.Z),
			FVector3f(Max.X, Max.Y, Max.Z),
			FVector3f(Min.X, Max.Y, Max.Z)
		};

		FVertexID Verts[8];
		for (int32 i = 0; i < 8; ++i)
		{
			Verts[i] = MeshDesc.CreateVertex();
			Positions[Verts[i]] = Corners[i];
		}

		auto EmitQuad = [&](int32 A, int32 B, int32 C, int32 D, const FVector3f& N)
		{
			auto MakeVI = [&](int32 CornerIdx, float U, float V)
			{
				const FVertexInstanceID VI = MeshDesc.CreateVertexInstance(Verts[CornerIdx]);
				Normals[VI] = N;
				UVs.Set(VI, 0, FVector2f(U, V));
				return VI;
			};
			const FVertexInstanceID V0 = MakeVI(A, 0.f, 0.f);
			const FVertexInstanceID V1 = MakeVI(B, 1.f, 0.f);
			const FVertexInstanceID V2 = MakeVI(C, 1.f, 1.f);
			const FVertexInstanceID V3 = MakeVI(D, 0.f, 1.f);
			MeshDesc.CreateTriangle(PG, { V0, V1, V2 });
			MeshDesc.CreateTriangle(PG, { V0, V2, V3 });
		};

		EmitQuad(0, 3, 2, 1, FVector3f(0, 0, -1));
		EmitQuad(4, 5, 6, 7, FVector3f(0, 0, 1));
		EmitQuad(0, 1, 5, 4, FVector3f(0, -1, 0));
		EmitQuad(2, 3, 7, 6, FVector3f(0, 1, 0));
		EmitQuad(1, 2, 6, 5, FVector3f(1, 0, 0));
		EmitQuad(3, 0, 4, 7, FVector3f(-1, 0, 0));
	}

	UMaterial* CreatePbrMaterial(
		const FString& DestFolder,
		const FString& MatName,
		const FLinearColor& BaseColor,
		float Roughness,
		float Metallic,
		const FLinearColor& EmissiveColor = FLinearColor::Black,
		float Opacity = 1.0f,
		bool bUseProceduralNoise = false,
		const FLinearColor& SecondaryColor = FLinearColor::Black,
		float NoiseScale = 0.035f,
		float RoughnessMax = 0.85f)
	{
		const FString PkgPath = DestFolder / MatName;
		UPackage* Pkg = PreparePackage(PkgPath);
		UMaterial* Mat = FindObject<UMaterial>(Pkg, *MatName);
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(Pkg, FName(*MatName), RF_Public | RF_Standalone);
		}
		UMaterialEditorOnlyData* EdData = Mat->GetEditorOnlyData();
		if (!EdData)
		{
			return Mat;
		}
		EdData->ExpressionCollection.Expressions.Empty();
		EdData->BaseColor.Expression = nullptr;
		EdData->Roughness.Expression = nullptr;
		EdData->Metallic.Expression = nullptr;
		EdData->EmissiveColor.Expression = nullptr;
		EdData->Opacity.Expression = nullptr;

		if (bUseProceduralNoise)
		{
			auto* WorldPos = NewObject<UMaterialExpressionWorldPosition>(Mat);
			Mat->GetExpressionCollection().AddExpression(WorldPos);

			auto* Noise = NewObject<UMaterialExpressionNoise>(Mat);
			Noise->Scale = NoiseScale;
			Noise->Quality = 2;
			Noise->NoiseFunction = NOISEFUNCTION_GradientTex;
			Noise->bTurbulence = false;
			Noise->Levels = 4;
			Noise->OutputMin = 0.0f;
			Noise->OutputMax = 1.0f;
			Noise->LevelScale = 2.0f;
			Noise->Position.Connect(0, WorldPos);
			Mat->GetExpressionCollection().AddExpression(Noise);

			auto* ColA = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			ColA->Constant = BaseColor;
			Mat->GetExpressionCollection().AddExpression(ColA);

			auto* ColB = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			ColB->Constant = SecondaryColor;
			Mat->GetExpressionCollection().AddExpression(ColB);

			auto* ColLerp = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
			ColLerp->A.Connect(0, ColA);
			ColLerp->B.Connect(0, ColB);
			ColLerp->Alpha.Connect(0, Noise);
			Mat->GetExpressionCollection().AddExpression(ColLerp);
			EdData->BaseColor.Connect(0, ColLerp);

			auto* RoughLerp = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
			RoughLerp->ConstA = Roughness;
			RoughLerp->ConstB = RoughnessMax;
			RoughLerp->Alpha.Connect(0, Noise);
			Mat->GetExpressionCollection().AddExpression(RoughLerp);
			EdData->Roughness.Connect(0, RoughLerp);
		}
		else
		{
			auto* ColExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			ColExpr->Constant = BaseColor;
			Mat->GetExpressionCollection().AddExpression(ColExpr);
			EdData->BaseColor.Connect(0, ColExpr);

			auto* RoughExpr = NewObject<UMaterialExpressionConstant>(Mat);
			RoughExpr->R = Roughness;
			Mat->GetExpressionCollection().AddExpression(RoughExpr);
			EdData->Roughness.Connect(0, RoughExpr);
		}

		auto* MetExpr = NewObject<UMaterialExpressionConstant>(Mat);
		MetExpr->R = Metallic;
		Mat->GetExpressionCollection().AddExpression(MetExpr);
		EdData->Metallic.Connect(0, MetExpr);

		if (!EmissiveColor.Equals(FLinearColor::Black, 0.001f))
		{
			auto* EmExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			EmExpr->Constant = EmissiveColor;
			Mat->GetExpressionCollection().AddExpression(EmExpr);
			EdData->EmissiveColor.Connect(0, EmExpr);
		}

		if (Opacity < 0.99f)
		{
			Mat->BlendMode = BLEND_Translucent;
			Mat->SetShadingModel(MSM_Unlit);
			Mat->TwoSided = true;
			auto* OpExpr = NewObject<UMaterialExpressionConstant>(Mat);
			OpExpr->R = Opacity;
			Mat->GetExpressionCollection().AddExpression(OpExpr);
			EdData->Opacity.Connect(0, OpExpr);
		}
		else
		{
			Mat->BlendMode = BLEND_Opaque;
			Mat->SetShadingModel(MSM_DefaultLit);
			Mat->TwoSided = false;
		}
		Mat->bUsedWithSkeletalMesh = true;
		Mat->PostEditChange();
		FAssetRegistryModule::AssetCreated(Mat);
		SavePackageAsset(Mat);
		return Mat;
	}

	UMaterial* CreateTexturedWorldStoneMaterial(
		const FString& DestFolder,
		const FString& MatName,
		const FString& PolyhavenSlug,
		const FLinearColor& AlbedoTint,
		float TileSizeCm,
		float RoughMin,
		float RoughMax,
		float Metallic,
		bool bVerticalWalls,
		const FLinearColor& FallbackBase,
		float FallbackRough,
		const FLinearColor& FallbackSecondary)
	{
		const FString BasePath = FString::Printf(TEXT("/Game/Ashbound/Imported/Polyhaven/%s/T_%s_"), *PolyhavenSlug, *PolyhavenSlug);
		UTexture2D* DiffTex = LoadOrNull<UTexture2D>(BasePath + TEXT("Diffuse_1k.T_") + PolyhavenSlug + TEXT("_Diffuse_1k"));
		UTexture2D* NormTex = LoadOrNull<UTexture2D>(BasePath + TEXT("nor_gl_1k.T_") + PolyhavenSlug + TEXT("_nor_gl_1k"));
		UTexture2D* RoughTex = LoadOrNull<UTexture2D>(BasePath + TEXT("Rough_1k.T_") + PolyhavenSlug + TEXT("_Rough_1k"));
		if (!DiffTex || !NormTex || !RoughTex)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("Polyhaven set %s incomplete for %s; using procedural fallback."), *PolyhavenSlug, *MatName);
			return CreatePbrMaterial(DestFolder, MatName + TEXT("_Fallback"), FallbackBase, FallbackRough, Metallic, FLinearColor::Black, 1.0f, true, FallbackSecondary, 0.032f, RoughMax);
		}

		const FString PkgPath = DestFolder / MatName;
		UPackage* Pkg = PreparePackage(PkgPath);
		UMaterial* Mat = FindObject<UMaterial>(Pkg, *MatName);
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(Pkg, FName(*MatName), RF_Public | RF_Standalone);
		}
		UMaterialEditorOnlyData* EdData = Mat->GetEditorOnlyData();
		if (!EdData)
		{
			return Mat;
		}
		EdData->ExpressionCollection.Expressions.Empty();
		EdData->BaseColor.Expression = nullptr;
		EdData->Roughness.Expression = nullptr;
		EdData->Metallic.Expression = nullptr;
		EdData->Normal.Expression = nullptr;
		EdData->EmissiveColor.Expression = nullptr;
		EdData->Opacity.Expression = nullptr;

		auto* WorldPos = NewObject<UMaterialExpressionWorldPosition>(Mat);
		Mat->GetExpressionCollection().AddExpression(WorldPos);

		auto* ScaleConst = NewObject<UMaterialExpressionConstant>(Mat);
		ScaleConst->R = (TileSizeCm > 1.0f) ? (1.0f / TileSizeCm) : (1.0f / 260.0f);
		Mat->GetExpressionCollection().AddExpression(ScaleConst);

		UMaterialExpression* UVSource = nullptr;
		if (bVerticalWalls)
		{
			auto* MaskXZ = NewObject<UMaterialExpressionComponentMask>(Mat);
			MaskXZ->R = 1; MaskXZ->G = 0; MaskXZ->B = 1; MaskXZ->A = 0;
			MaskXZ->Input.Connect(0, WorldPos);
			Mat->GetExpressionCollection().AddExpression(MaskXZ);

			auto* MaskYZ = NewObject<UMaterialExpressionComponentMask>(Mat);
			MaskYZ->R = 0; MaskYZ->G = 1; MaskYZ->B = 1; MaskYZ->A = 0;
			MaskYZ->Input.Connect(0, WorldPos);
			Mat->GetExpressionCollection().AddExpression(MaskYZ);

			auto* NormWS = NewObject<UMaterialExpressionVertexNormalWS>(Mat);
			Mat->GetExpressionCollection().AddExpression(NormWS);

			auto* MaskNX = NewObject<UMaterialExpressionComponentMask>(Mat);
			MaskNX->R = 1; MaskNX->G = 0; MaskNX->B = 0; MaskNX->A = 0;
			MaskNX->Input.Connect(0, NormWS);
			Mat->GetExpressionCollection().AddExpression(MaskNX);

			auto* AbsNX = NewObject<UMaterialExpressionAbs>(Mat);
			AbsNX->Input.Connect(0, MaskNX);
			Mat->GetExpressionCollection().AddExpression(AbsNX);

			auto* WallUVLerp = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
			WallUVLerp->A.Connect(0, MaskXZ);
			WallUVLerp->B.Connect(0, MaskYZ);
			WallUVLerp->Alpha.Connect(0, AbsNX);
			Mat->GetExpressionCollection().AddExpression(WallUVLerp);
			UVSource = WallUVLerp;
		}
		else
		{
			auto* MaskXY = NewObject<UMaterialExpressionComponentMask>(Mat);
			MaskXY->R = 1; MaskXY->G = 1; MaskXY->B = 0; MaskXY->A = 0;
			MaskXY->Input.Connect(0, WorldPos);
			Mat->GetExpressionCollection().AddExpression(MaskXY);
			UVSource = MaskXY;
		}

		auto* ScaledUV = NewObject<UMaterialExpressionMultiply>(Mat);
		ScaledUV->A.Connect(0, UVSource);
		ScaledUV->B.Connect(0, ScaleConst);
		Mat->GetExpressionCollection().AddExpression(ScaledUV);

		auto* DiffSample = NewObject<UMaterialExpressionTextureSample>(Mat);
		DiffSample->Texture = DiffTex;
		DiffSample->SamplerType = SAMPLERTYPE_Color;
		DiffSample->Coordinates.Connect(0, ScaledUV);
		Mat->GetExpressionCollection().AddExpression(DiffSample);

		auto* TintExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		TintExpr->Constant = AlbedoTint;
		Mat->GetExpressionCollection().AddExpression(TintExpr);

		auto* TintedColor = NewObject<UMaterialExpressionMultiply>(Mat);
		TintedColor->A.Connect(0, DiffSample);
		TintedColor->B.Connect(0, TintExpr);
		Mat->GetExpressionCollection().AddExpression(TintedColor);
		EdData->BaseColor.Connect(0, TintedColor);

		auto* NormSample = NewObject<UMaterialExpressionTextureSample>(Mat);
		NormSample->Texture = NormTex;
		NormSample->SamplerType = SAMPLERTYPE_Normal;
		NormSample->Coordinates.Connect(0, ScaledUV);
		Mat->GetExpressionCollection().AddExpression(NormSample);
		EdData->Normal.Connect(0, NormSample);

		auto* RoughSample = NewObject<UMaterialExpressionTextureSample>(Mat);
		RoughSample->Texture = RoughTex;
		RoughSample->SamplerType = SAMPLERTYPE_LinearGrayscale;
		RoughSample->Coordinates.Connect(0, ScaledUV);
		Mat->GetExpressionCollection().AddExpression(RoughSample);

		auto* RoughLerp = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
		RoughLerp->ConstA = RoughMin;
		RoughLerp->ConstB = RoughMax;
		RoughLerp->Alpha.Connect(0, RoughSample);
		Mat->GetExpressionCollection().AddExpression(RoughLerp);
		EdData->Roughness.Connect(0, RoughLerp);

		auto* MetExpr = NewObject<UMaterialExpressionConstant>(Mat);
		MetExpr->R = Metallic;
		Mat->GetExpressionCollection().AddExpression(MetExpr);
		EdData->Metallic.Connect(0, MetExpr);

		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_DefaultLit);
		Mat->TwoSided = false;
		Mat->PostEditChange();
		FAssetRegistryModule::AssetCreated(Mat);
		SavePackageAsset(Mat);
		return Mat;
	}

	UMaterial* CreateParticleMaterial(const FString& MatName, const FLinearColor& EmissiveColor, float RadialPower = 2.6f)
	{
		const FString PkgPath = TEXT("/Game/Ashbound/Materials") / MatName;
		UPackage* Pkg = PreparePackage(PkgPath);
		UMaterial* Mat = FindObject<UMaterial>(Pkg, *MatName);
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(Pkg, FName(*MatName), RF_Public | RF_Standalone);
		}
		UMaterialEditorOnlyData* EdData = Mat->GetEditorOnlyData();
		if (EdData)
		{
			EdData->ExpressionCollection.Expressions.Empty();
			EdData->EmissiveColor.Expression = nullptr;
			EdData->Opacity.Expression = nullptr;

			auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
			UV->CoordinateIndex = 0;
			Mat->GetExpressionCollection().AddExpression(UV);

			auto* Center = NewObject<UMaterialExpressionConstant2Vector>(Mat);
			Center->R = 0.5f;
			Center->G = 0.5f;
			Mat->GetExpressionCollection().AddExpression(Center);

			auto* Delta = NewObject<UMaterialExpressionSubtract>(Mat);
			Delta->A.Connect(0, UV);
			Delta->B.Connect(0, Center);
			Mat->GetExpressionCollection().AddExpression(Delta);

			auto* DistSq = NewObject<UMaterialExpressionDotProduct>(Mat);
			DistSq->A.Connect(0, Delta);
			DistSq->B.Connect(0, Delta);
			Mat->GetExpressionCollection().AddExpression(DistSq);

			auto* NormSq = NewObject<UMaterialExpressionMultiply>(Mat);
			NormSq->A.Connect(0, DistSq);
			NormSq->ConstB = 4.0f;
			Mat->GetExpressionCollection().AddExpression(NormSq);

			auto* ClampedSq = NewObject<UMaterialExpressionClamp>(Mat);
			ClampedSq->Input.Connect(0, NormSq);
			ClampedSq->MinDefault = 0.0f;
			ClampedSq->MaxDefault = 1.0f;
			Mat->GetExpressionCollection().AddExpression(ClampedSq);

			auto* OneMinus = NewObject<UMaterialExpressionOneMinus>(Mat);
			OneMinus->Input.Connect(0, ClampedSq);
			Mat->GetExpressionCollection().AddExpression(OneMinus);

			auto* RadialMask = NewObject<UMaterialExpressionPower>(Mat);
			RadialMask->Base.Connect(0, OneMinus);
			RadialMask->ConstExponent = RadialPower;
			Mat->GetExpressionCollection().AddExpression(RadialMask);

			auto* EmExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			EmExpr->Constant = EmissiveColor;
			Mat->GetExpressionCollection().AddExpression(EmExpr);

			auto* MaskedEm = NewObject<UMaterialExpressionMultiply>(Mat);
			MaskedEm->A.Connect(0, EmExpr);
			MaskedEm->B.Connect(0, RadialMask);
			Mat->GetExpressionCollection().AddExpression(MaskedEm);

			EdData->EmissiveColor.Connect(0, MaskedEm);
			EdData->Opacity.Connect(0, RadialMask);
		}
		Mat->BlendMode = BLEND_Additive;
		Mat->SetShadingModel(MSM_Unlit);
		Mat->bUsedWithNiagaraSprites = true;
		Mat->bUsedWithNiagaraRibbons = true;
		Mat->bUsedWithNiagaraMeshParticles = true;
		Mat->PostEditChange();
		FAssetRegistryModule::AssetCreated(Mat);
		SavePackageAsset(Mat);
		return Mat;
	}

	void CustomizeNiagaraSystem(UNiagaraSystem* Sys, UMaterialInterface* ParticleMat, bool bDisableRibbons)
	{
		if (!Sys || !ParticleMat)
		{
			return;
		}
		TArray<FNiagaraEmitterHandle>& Handles = Sys->GetEmitterHandles();
		for (FNiagaraEmitterHandle& Handle : Handles)
		{
			const FString HandleName = Handle.GetName().ToString();
			const bool bIsRibbon = HandleName.Contains(TEXT("Ribbon"), ESearchCase::IgnoreCase);
			if (bDisableRibbons && bIsRibbon)
			{
				Handle.SetIsEnabled(false, *Sys, false);
				continue;
			}
			Handle.SetIsEnabled(true, *Sys, false);
			if (FVersionedNiagaraEmitterData* EmitterData = Handle.GetEmitterData())
			{
				for (UNiagaraRendererProperties* Renderer : EmitterData->GetRenderers())
				{
					if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderer))
					{
						Sprite->Material = ParticleMat;
					}
					else if (UNiagaraRibbonRendererProperties* Ribbon = Cast<UNiagaraRibbonRendererProperties>(Renderer))
					{
						Ribbon->Material = ParticleMat;
					}
				}
			}
		}
		Sys->RequestCompile(false);
		Sys->PostEditChange();
		SavePackageAsset(Sys);
	}

	bool BakeMixamoRootToPelvis(UAnimSequence* Seq)
	{
		if (!Seq || !Seq->GetSkeleton())
		{
			return false;
		}
		const IAnimationDataModel* Model = Seq->GetDataModel();
		if (!Model || !Model->IsValidBoneTrackName(TEXT("root")) || !Model->IsValidBoneTrackName(TEXT("pelvis")))
		{
			return false;
		}
		TArray<FTransform> RootKeys;
		TArray<FTransform> PelvisKeys;
		Model->GetBoneTrackTransforms(TEXT("root"), RootKeys);
		Model->GetBoneTrackTransforms(TEXT("pelvis"), PelvisKeys);
		if (RootKeys.Num() == 0 || PelvisKeys.Num() == 0)
		{
			return false;
		}

		const FTransform& R0 = RootKeys[0];
		const bool bNeedsBake = (R0.GetLocation().Z > 15.0f) || (!R0.GetRotation().Equals(FQuat::Identity, 0.02f));
		if (!bNeedsBake)
		{
			return false;
		}

		const int32 NumKeys = PelvisKeys.Num();
		TArray<FVector> PelvisPos;
		TArray<FQuat> PelvisRot;
		TArray<FVector> PelvisScale;
		TArray<FVector> RootPos;
		TArray<FQuat> RootRot;
		TArray<FVector> RootScale;
		PelvisPos.Reserve(NumKeys);
		PelvisRot.Reserve(NumKeys);
		PelvisScale.Reserve(NumKeys);
		RootPos.Reserve(NumKeys);
		RootRot.Reserve(NumKeys);
		RootScale.Reserve(NumKeys);

		for (int32 i = 0; i < NumKeys; ++i)
		{
			const FTransform& Rk = RootKeys[FMath::Min(i, RootKeys.Num() - 1)];
			// Preserve root vertical height and hip facing while stripping horizontal root travel so clips stay centered in-capsule.
			const FTransform CleanRoot(Rk.GetRotation(), FVector(0.0f, 0.0f, Rk.GetLocation().Z), FVector::OneVector);
			const FTransform NewPelvis = PelvisKeys[i] * CleanRoot;
			PelvisPos.Add(NewPelvis.GetLocation());
			PelvisRot.Add(NewPelvis.GetRotation().GetNormalized());
			PelvisScale.Add(NewPelvis.GetScale3D());

			RootPos.Add(FVector::ZeroVector);
			RootRot.Add(FQuat::Identity);
			RootScale.Add(FVector::OneVector);
		}

		IAnimationDataController& DataCtrl = Seq->GetController();
		DataCtrl.OpenBracket(FText::FromString(TEXT("Bake Mixamo Root To Pelvis")), false);
		DataCtrl.SetBoneTrackKeys(TEXT("pelvis"), PelvisPos, PelvisRot, PelvisScale, false);
		DataCtrl.SetBoneTrackKeys(TEXT("root"), RootPos, RootRot, RootScale, false);
		DataCtrl.CloseBracket(false);

		Seq->bEnableRootMotion = false;
		Seq->bForceRootLock = true;
		Seq->PostEditChange();
		SavePackageAsset(Seq);
		return true;
	}

	bool EnsureMannyWeaponSockets()
	{
		USkeleton* Skeleton = LoadOrNull<USkeleton>(TEXT("/Game/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin"));
		if (!Skeleton)
		{
			UE_LOG(LogAshboundSetup, Error, TEXT("Missing Manny skeleton at /Game/Characters/Mannequins/Meshes/SK_Mannequin"));
			return false;
		}

		auto EnsureSocket = [&](FName SocketName, FName BoneName, const FVector& RelLoc, const FRotator& RelRot)
		{
			USkeletalMeshSocket* Socket = Skeleton->FindSocket(SocketName);
			if (!Socket)
			{
				Socket = NewObject<USkeletalMeshSocket>(Skeleton, SocketName, RF_Transactional);
				Skeleton->Sockets.Add(Socket);
			}
			Socket->SocketName = SocketName;
			Socket->BoneName = BoneName;
			Socket->RelativeLocation = RelLoc;
			Socket->RelativeRotation = RelRot;
			Socket->RelativeScale = FVector::OneVector;
		};

		// Verified via UE5 Python across great_sword idle/block/slash: Component (-0.35, +0.62, +0.70) points forward-up-diagonal from hand_r.
		const FRotator GripRot(0.0f, -56.37f, -63.96f);
		const FVector BaseLoc(-2.0f, 2.5f, 0.0f);
		const FVector TipOffset = GripRot.RotateVector(FVector(0.0f, 0.0f, 102.0f));
		EnsureSocket(TEXT("weapon_base"), TEXT("hand_r"), BaseLoc, GripRot);
		EnsureSocket(TEXT("weapon_tip"), TEXT("hand_r"), BaseLoc + TipOffset, GripRot);

		Skeleton->MarkPackageDirty();
		return SavePackageAsset(Skeleton);
	}

	void AddTaperedQuadRing(
		FMeshDescription& MeshDesc,
		FStaticMeshAttributes& Attrs,
		FPolygonGroupID PG,
		const TArray<FVector3f>& RingA,
		const TArray<FVector3f>& RingB,
		bool bFlip = false)
	{
		TVertexAttributesRef<FVector3f> Positions = Attrs.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attrs.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attrs.GetVertexInstanceUVs();
		const int32 N = FMath::Min(RingA.Num(), RingB.Num());
		if (N < 3)
		{
			return;
		}
		TArray<FVertexID> VA, VB;
		VA.SetNum(N);
		VB.SetNum(N);
		for (int32 i = 0; i < N; ++i)
		{
			VA[i] = MeshDesc.CreateVertex();
			Positions[VA[i]] = RingA[i];
			VB[i] = MeshDesc.CreateVertex();
			Positions[VB[i]] = RingB[i];
		}
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Next = (i + 1) % N;
			const FVector3f E1 = RingA[Next] - RingA[i];
			const FVector3f E2 = RingB[i] - RingA[i];
			FVector3f Nrm = FVector3f::CrossProduct(E2, E1).GetSafeNormal();
			if (bFlip)
			{
				Nrm = -Nrm;
			}
			const float U0 = static_cast<float>(i) / static_cast<float>(N);
			const float U1 = static_cast<float>(i + 1) / static_cast<float>(N);
			auto MakeVI = [&](FVertexID V, float U, float VCoord)
			{
				const FVertexInstanceID VI = MeshDesc.CreateVertexInstance(V);
				Normals[VI] = Nrm;
				UVs.Set(VI, 0, FVector2f(U, VCoord));
				return VI;
			};
			const FVertexInstanceID I0 = MakeVI(VA[i], U0, 0.f);
			const FVertexInstanceID I1 = MakeVI(VA[Next], U1, 0.f);
			const FVertexInstanceID I2 = MakeVI(VB[Next], U1, 1.f);
			const FVertexInstanceID I3 = MakeVI(VB[i], U0, 1.f);
			if (bFlip)
			{
				MeshDesc.CreateTriangle(PG, { I0, I1, I2 });
				MeshDesc.CreateTriangle(PG, { I0, I2, I3 });
			}
			else
			{
				MeshDesc.CreateTriangle(PG, { I0, I2, I1 });
				MeshDesc.CreateTriangle(PG, { I0, I3, I2 });
			}
		}
	}

	UStaticMesh* FinalizeProceduralMesh(const FString& PkgPath, const FString& AssetName, FMeshDescription& MeshDesc, const TArray<FStaticMaterial>& Mats)
	{
		UPackage* Pkg = PreparePackage(PkgPath);
		UStaticMesh* Mesh = FindObject<UStaticMesh>(Pkg, *AssetName);
		if (!Mesh)
		{
			Mesh = NewObject<UStaticMesh>(Pkg, FName(*AssetName), RF_Public | RF_Standalone);
		}
		TArray<const FMeshDescription*> Descs = { &MeshDesc };
		Mesh->GetStaticMaterials().Reset();
		for (const FStaticMaterial& M : Mats)
		{
			Mesh->GetStaticMaterials().Add(M);
		}
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bFastBuild = true;
		Params.bAllowCpuAccess = true;
		Mesh->BuildFromMeshDescriptions(Descs, Params);
		FAssetRegistryModule::AssetCreated(Mesh);
		SavePackageAsset(Mesh);
		return Mesh;
	}

	UStaticMesh* CreateKatanaMeshAsset()
	{
		FMeshDescription MeshDesc;
		FStaticMeshAttributes Attrs(MeshDesc);
		Attrs.Register();

		const FPolygonGroupID BladePG = MeshDesc.CreatePolygonGroup();
		Attrs.GetPolygonGroupMaterialSlotNames()[BladePG] = TEXT("KatanaSteel");
		const FPolygonGroupID HiltPG = MeshDesc.CreatePolygonGroup();
		Attrs.GetPolygonGroupMaterialSlotNames()[HiltPG] = TEXT("KatanaHilt");
		const FPolygonGroupID GoldPG = MeshDesc.CreatePolygonGroup();
		Attrs.GetPolygonGroupMaterialSlotNames()[GoldPG] = TEXT("KatanaGold");

		// Wrapped Tsuka hilt (oval 8-sided tapered grip along -Z)
		TArray<FVector3f> PrevHilt;
		for (int32 s = 0; s <= 4; ++s)
		{
			const float u = s / 4.0f;
			const float z = -25.0f + u * 25.0f;
			const float curveY = -0.7f * (1.0f - u) * (1.0f - u);
			TArray<FVector3f> Ring;
			for (int32 k = 0; k < 8; ++k)
			{
				const float a = (k / 8.0f) * UE_TWO_PI;
				Ring.Add(FVector3f(FMath::Cos(a) * 1.1f, curveY + FMath::Sin(a) * 1.85f, z));
			}
			if (PrevHilt.Num() > 0)
			{
				AddTaperedQuadRing(MeshDesc, Attrs, HiltPG, PrevHilt, Ring);
			}
			PrevHilt = MoveTemp(Ring);
		}
		// Kashira pommel & Bronze Habaki blade collar
		AddBoxTriangles(MeshDesc, Attrs, GoldPG, FVector3f(-1.25f, -2.65f, -26.2f), FVector3f(1.25f, 1.35f, -24.5f));
		AddBoxTriangles(MeshDesc, Attrs, GoldPG, FVector3f(-0.75f, -1.75f, 1.2f), FVector3f(0.75f, 1.75f, 4.2f));
		// Round 16-sided ornate Tsuba guard
		TArray<FVector3f> TsubaBot, TsubaTop;
		for (int32 k = 0; k < 16; ++k)
		{
			const float a = (k / 16.0f) * UE_TWO_PI;
			TsubaBot.Add(FVector3f(FMath::Cos(a) * 4.4f, FMath::Sin(a) * 4.8f, 0.0f));
			TsubaTop.Add(FVector3f(FMath::Cos(a) * 4.4f, FMath::Sin(a) * 4.8f, 1.15f));
		}
		AddTaperedQuadRing(MeshDesc, Attrs, GoldPG, TsubaBot, TsubaTop);

		// Sculpted 12-segment curved & beveled diamond Katana blade (+Z to 108cm)
		TArray<FVector3f> PrevBlade;
		const int32 Segs = 12;
		for (int32 s = 0; s <= Segs; ++s)
		{
			const float u = static_cast<float>(s) / static_cast<float>(Segs);
			const float z = 1.2f + u * 106.8f;
			const float soriY = 4.6f * (u * u); // authentic graceful upward sori curve
			const float halfWidth = FMath::Lerp(1.65f, 0.95f, FMath::Pow(u, 1.3f)) * ((u > 0.92f) ? (1.0f - (u - 0.92f) / 0.08f * 0.92f) : 1.0f);
			const float halfThick = FMath::Lerp(0.46f, 0.16f, u);
			TArray<FVector3f> Ring = {
				FVector3f(0.0f, soriY + halfWidth, z),          // sharp ha edge
				FVector3f(halfThick, soriY + halfWidth * 0.12f, z), // right shinogi ridge
				FVector3f(0.0f, soriY - halfWidth * 0.85f, z),  // mune spine
				FVector3f(-halfThick, soriY + halfWidth * 0.12f, z) // left shinogi ridge
			};
			if (PrevBlade.Num() > 0)
			{
				AddTaperedQuadRing(MeshDesc, Attrs, BladePG, PrevBlade, Ring);
			}
			PrevBlade = MoveTemp(Ring);
		}

		UMaterial* BladeMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_KatanaBlade"), FLinearColor(0.84f, 0.87f, 0.94f), 0.14f, 0.96f, FLinearColor(0.06f, 0.07f, 0.09f));
		UMaterial* HiltMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_KatanaHilt"), FLinearColor(0.06f, 0.05f, 0.05f), 0.72f, 0.10f);
		UMaterial* GoldMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_TempleGold"), FLinearColor(0.58f, 0.40f, 0.14f), 0.24f, 0.90f);

		return FinalizeProceduralMesh(
			TEXT("/Game/Ashbound/Meshes/SM_AshboundKatana"), TEXT("SM_AshboundKatana"), MeshDesc,
			{ FStaticMaterial(BladeMat, TEXT("KatanaSteel")), FStaticMaterial(HiltMat, TEXT("KatanaHilt")), FStaticMaterial(GoldMat, TEXT("KatanaGold")) });
	}

	void CreateSamuraiGearMeshes(
		UStaticMesh*& OutSaya,
		UStaticMesh*& OutSedgeHat,
		UStaticMesh*& OutKabuto,
		UStaticMesh*& OutHeadband,
		UStaticMesh*& OutSode,
		UStaticMesh*& OutScarf,
		UStaticMesh*& OutMantle)
	{
		UMaterial* DarkLacquerMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_DarkLacquer"), FLinearColor(0.04f, 0.035f, 0.04f), 0.30f, 0.25f);
		UMaterial* GoldMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_TempleGold"), FLinearColor(0.58f, 0.40f, 0.14f), 0.24f, 0.90f);
		UMaterial* StrawMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_BambooStraw"), FLinearColor(0.24f, 0.18f, 0.10f), 0.85f, 0.0f);
		UMaterial* IronMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_ShinobiArmor"), FLinearColor(0.10f, 0.11f, 0.14f), 0.34f, 0.80f);
		UMaterial* BossCrimsonMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_BossArmor"), FLinearColor(0.32f, 0.03f, 0.03f), 0.28f, 0.84f, FLinearColor(0.03f, 0.005f, 0.005f));
		UMaterial* ScarfRedMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_ScarfCrimson"), FLinearColor(0.14f, 0.015f, 0.018f), 0.88f, 0.0f);
		for (UMaterial* TwoSidedMat : { DarkLacquerMat, GoldMat, StrawMat, IronMat, BossCrimsonMat, ScarfRedMat })
		{
			if (TwoSidedMat)
			{
				TwoSidedMat->TwoSided = true;
				TwoSidedMat->PostEditChange();
				SavePackageAsset(TwoSidedMat);
			}
		}

		// 1. Curved Scabbard (Saya)
		{
			FMeshDescription MD; FStaticMeshAttributes A(MD); A.Register();
			auto PG = MD.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[PG] = TEXT("SayaBody");
			TArray<FVector3f> Prev;
			for (int32 s = 0; s <= 6; ++s)
			{
				const float u = s / 6.0f;
				const float z = -42.0f + u * 86.0f;
				const float cy = 3.2f * u * u;
				TArray<FVector3f> R;
				for (int32 k = 0; k < 8; ++k)
				{
					const float ang = (k / 8.0f) * UE_TWO_PI;
					R.Add(FVector3f(FMath::Cos(ang) * 1.4f, cy + FMath::Sin(ang) * 2.3f, z));
				}
				if (Prev.Num() > 0) AddTaperedQuadRing(MD, A, PG, Prev, R);
				Prev = MoveTemp(R);
			}
			OutSaya = FinalizeProceduralMesh(TEXT("/Game/Ashbound/Meshes/SM_AshboundSaya"), TEXT("SM_AshboundSaya"), MD, { FStaticMaterial(DarkLacquerMat, TEXT("SayaBody")) });
		}
		// 2. Wide Conical Ronin Bamboo Sedge Hat (Jingasa)
		{
			FMeshDescription MD; FStaticMeshAttributes A(MD); A.Register();
			auto PG = MD.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[PG] = TEXT("Straw");
			TArray<FVector3f> Prev;
			const float Radii[4] = { 29.0f, 19.5f, 10.0f, 1.4f };
			const float Heights[4] = { -1.5f, 5.2f, 10.2f, 13.8f };
			for (int32 s = 0; s < 4; ++s)
			{
				TArray<FVector3f> R;
				for (int32 k = 0; k < 20; ++k)
				{
					const float ang = (k / 20.0f) * UE_TWO_PI;
					R.Add(FVector3f(FMath::Cos(ang) * Radii[s], FMath::Sin(ang) * Radii[s], Heights[s]));
				}
				if (Prev.Num() > 0) AddTaperedQuadRing(MD, A, PG, Prev, R);
				Prev = MoveTemp(R);
			}
			OutSedgeHat = FinalizeProceduralMesh(TEXT("/Game/Ashbound/Meshes/SM_SedgeHat"), TEXT("SM_SedgeHat"), MD, { FStaticMaterial(StrawMat, TEXT("Straw")) });
		}
		// 3. Boss Ornate Horned Kabuto Helmet
		{
			FMeshDescription MD; FStaticMeshAttributes A(MD); A.Register();
			auto HelmetPG = MD.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[HelmetPG] = TEXT("KabutoMetal");
			auto HornPG = MD.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[HornPG] = TEXT("KabutoGold");
			TArray<FVector3f> Prev;
			const float Radii[5] = { 18.5f, 15.0f, 12.8f, 9.5f, 2.8f };
			const float Heights[5] = { -4.5f, 2.5f, 9.0f, 14.5f, 17.5f };
			for (int32 s = 0; s < 5; ++s)
			{
				TArray<FVector3f> R;
				for (int32 k = 0; k < 16; ++k)
				{
					const float ang = (k / 16.0f) * UE_TWO_PI;
					const float flare = (s == 0 && FMath::Sin(ang) < 0.15f) ? 1.32f : 1.0f;
					R.Add(FVector3f(FMath::Cos(ang) * Radii[s] * flare, FMath::Sin(ang) * Radii[s] * flare, Heights[s]));
				}
				if (Prev.Num() > 0) AddTaperedQuadRing(MD, A, HelmetPG, Prev, R);
				Prev = MoveTemp(R);
			}
			// Twin golden crescent Kuwagata horns (+Y forward brow)
			for (float Side : {-1.0f, 1.0f})
			{
				AddBoxTriangles(MD, A, HornPG, FVector3f(Side * 2.5f - 1.2f, 11.5f, 8.0f), FVector3f(Side * 2.5f + 1.2f, 13.8f, 15.0f));
				AddBoxTriangles(MD, A, HornPG, FVector3f(Side * 8.5f - 2.6f, 12.2f, 14.5f), FVector3f(Side * 8.5f + 2.6f, 14.0f, 24.5f));
				AddBoxTriangles(MD, A, HornPG, FVector3f(Side * 15.0f - 1.8f, 12.0f, 23.0f), FVector3f(Side * 15.0f + 1.8f, 13.6f, 34.5f));
			}
			AddBoxTriangles(MD, A, HornPG, FVector3f(-2.6f, 12.5f, 9.0f), FVector3f(2.6f, 14.8f, 14.2f));
			OutKabuto = FinalizeProceduralMesh(TEXT("/Game/Ashbound/Meshes/SM_KabutoHelmet"), TEXT("SM_KabutoHelmet"), MD, { FStaticMaterial(BossCrimsonMat, TEXT("KabutoMetal")), FStaticMaterial(GoldMat, TEXT("KabutoGold")) });
		}
		// 4. Shinobi Brow Band + Iron Crest
		{
			FMeshDescription MD; FStaticMeshAttributes A(MD); A.Register();
			auto ClothPG = MD.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[ClothPG] = TEXT("BandCloth");
			auto MetalPG = MD.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[MetalPG] = TEXT("BandCrest");
			TArray<FVector3f> Bot, Top;
			for (int32 k = 0; k < 16; ++k)
			{
				const float ang = (k / 16.0f) * UE_TWO_PI;
				Bot.Add(FVector3f(FMath::Cos(ang) * 11.4f, FMath::Sin(ang) * 12.2f, -1.8f));
				Top.Add(FVector3f(FMath::Cos(ang) * 11.4f, FMath::Sin(ang) * 12.2f, 3.0f));
			}
			AddTaperedQuadRing(MD, A, ClothPG, Bot, Top);
			AddBoxTriangles(MD, A, MetalPG, FVector3f(-4.5f, 11.8f, -1.2f), FVector3f(4.5f, 13.0f, 2.4f));
			OutHeadband = FinalizeProceduralMesh(TEXT("/Game/Ashbound/Meshes/SM_ShinobiHeadband"), TEXT("SM_ShinobiHeadband"), MD, { FStaticMaterial(ScarfRedMat, TEXT("BandCloth")), FStaticMaterial(IronMat, TEXT("BandCrest")) });
		}
		// 5. Layered Curved Samurai Shoulder Pauldron (Sode)
		{
			FMeshDescription MD; FStaticMeshAttributes A(MD); A.Register();
			auto PG = MD.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[PG] = TEXT("SodeArmor");
			AddBoxTriangles(MD, A, PG, FVector3f(-7.5f, -7.2f, -1.5f), FVector3f(7.5f, 7.2f, 2.6f));
			AddBoxTriangles(MD, A, PG, FVector3f(-8.8f, -6.5f, -6.5f), FVector3f(8.8f, 6.5f, -1.2f));
			AddBoxTriangles(MD, A, PG, FVector3f(-9.5f, -5.8f, -11.5f), FVector3f(9.5f, 5.8f, -6.0f));
			OutSode = FinalizeProceduralMesh(TEXT("/Game/Ashbound/Meshes/SM_ShoulderSode"), TEXT("SM_ShoulderSode"), MD, { FStaticMaterial(IronMat, TEXT("SodeArmor")) });
		}
		// 6. Flowing Shinobi Collar Scarf
		{
			FMeshDescription MD; FStaticMeshAttributes A(MD); A.Register();
			auto PG = MD.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[PG] = TEXT("Scarf");
			TArray<FVector3f> Bot, Top;
			for (int32 k = 0; k < 14; ++k)
			{
				const float ang = (k / 14.0f) * UE_TWO_PI;
				Bot.Add(FVector3f(FMath::Cos(ang) * 14.5f, FMath::Sin(ang) * 13.5f, -4.0f));
				Top.Add(FVector3f(FMath::Cos(ang) * 12.0f, FMath::Sin(ang) * 11.0f, 7.5f));
			}
			AddTaperedQuadRing(MD, A, PG, Bot, Top);
			// Trailing fluttering scarf ribbon behind neck/back (-Y backward)
			AddBoxTriangles(MD, A, PG, FVector3f(-6.5f, -22.0f, -20.0f), FVector3f(5.5f, -10.5f, 2.5f));
			AddBoxTriangles(MD, A, PG, FVector3f(-8.5f, -34.0f, -38.0f), FVector3f(3.0f, -20.0f, -18.0f));
			OutScarf = FinalizeProceduralMesh(TEXT("/Game/Ashbound/Meshes/SM_ShinobiScarf"), TEXT("SM_ShinobiScarf"), MD, { FStaticMaterial(ScarfRedMat, TEXT("Scarf")) });
		}
		// 7. Boss Haori Cloak Mantle
		{
			FMeshDescription MD; FStaticMeshAttributes A(MD); A.Register();
			auto PG = MD.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[PG] = TEXT("Mantle");
			AddBoxTriangles(MD, A, PG, FVector3f(-22.0f, -16.0f, -6.0f), FVector3f(22.0f, 10.0f, 6.0f));
			AddBoxTriangles(MD, A, PG, FVector3f(-26.0f, -26.0f, -38.0f), FVector3f(26.0f, -12.0f, -4.0f));
			AddBoxTriangles(MD, A, PG, FVector3f(-30.0f, -34.0f, -68.0f), FVector3f(30.0f, -20.0f, -36.0f));
			OutMantle = FinalizeProceduralMesh(TEXT("/Game/Ashbound/Meshes/SM_BossMantle"), TEXT("SM_BossMantle"), MD, { FStaticMaterial(DarkLacquerMat, TEXT("Mantle")) });
		}
	}

	void ImportAudioAssets(TMap<FString, USoundWave*>& OutSounds)
	{
		const FString AudioSrcDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("SourceArt/Audio"));
		TArray<FString> WavFiles;
		IFileManager::Get().FindFiles(WavFiles, *(AudioSrcDir / TEXT("*.wav")), true, false);
		if (WavFiles.Num() == 0)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("No WAV files found in %s"), *AudioSrcDir);
			return;
		}

		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->bReplaceExisting = true;
		ImportData->DestinationPath = TEXT("/Game/Ashbound/Audio");
		for (const FString& File : WavFiles)
		{
			ImportData->Filenames.Add(AudioSrcDir / File);
		}

		IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
		TArray<UObject*> Imported = AssetTools.ImportAssetsAutomated(ImportData);
		for (UObject* Obj : Imported)
		{
			if (USoundWave* SW = Cast<USoundWave>(Obj))
			{
				SavePackageAsset(SW);
				OutSounds.Add(SW->GetName(), SW);
			}
		}
	}

	UNiagaraSystem* DuplicateNiagaraSystem(const FString& SrcPath, const FString& DestFolder, const FString& DestName, bool bForceRecreate = false)
	{
		const FString DestPkgName = DestFolder / DestName;
		const FString DestObjPath = DestPkgName + TEXT(".") + DestName;
		if (bForceRecreate && !FindPackage(nullptr, *DestPkgName))
		{
			const FString ExistingFile = FPackageName::LongPackageNameToFilename(DestPkgName, FPackageName::GetAssetPackageExtension());
			if (FPaths::FileExists(ExistingFile))
			{
				IFileManager::Get().Delete(*ExistingFile, false, true);
			}
		}
		if (UNiagaraSystem* Existing = LoadOrNull<UNiagaraSystem>(DestObjPath))
		{
			return Existing;
		}
		UNiagaraSystem* Src = LoadOrNull<UNiagaraSystem>(SrcPath);
		if (!Src)
		{
			return nullptr;
		}
		IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
		if (UObject* Duplicated = AssetTools.DuplicateAsset(DestName, DestFolder, Src))
		{
			FAssetRegistryModule::AssetCreated(Duplicated);
			SavePackageAsset(Duplicated);
			return Cast<UNiagaraSystem>(Duplicated);
		}
		return nullptr;
	}

	FString NormalizeClipKey(const FString& RawName)
	{
		FString Key = RawName.ToLower();
		Key.ReplaceInline(TEXT("rtg_"), TEXT(""));
		Key.ReplaceInline(TEXT("great_sword_"), TEXT("gs_"));
		Key.ReplaceInline(TEXT("draw_a_great_sword_"), TEXT("gs_draw_"));
		Key.ReplaceInline(TEXT("two_handed_sword_"), TEXT("gs_"));
		Key.ReplaceInline(TEXT("sword_and_shield_"), TEXT("ss_"));
		Key.ReplaceInline(TEXT(" "), TEXT("_"));
		Key.ReplaceInline(TEXT("("), TEXT("_"));
		Key.ReplaceInline(TEXT(")"), TEXT("_"));
		return Key;
	}

	bool IsClipInPlace(const UAnimSequence* Seq, const USkeleton* Skeleton)
	{
		if (!Seq || !Skeleton)
		{
			return false;
		}
		const float Len = Seq->GetPlayLength();
		if (Len <= 0.05f)
		{
			return false;
		}

		auto CheckBoneDrift = [&](FName BoneName) -> float
		{
			const int32 BoneIdx = Skeleton->GetReferenceSkeleton().FindBoneIndex(BoneName);
			if (BoneIdx == INDEX_NONE)
			{
				return 0.0f;
			}
			FTransform TStart = FTransform::Identity;
			FTransform TEnd = FTransform::Identity;
			FAnimExtractContext CtxStart(0.0);
			FAnimExtractContext CtxEnd(static_cast<double>(Len));
			Seq->GetBoneTransform(TStart, FSkeletonPoseBoneIndex(BoneIdx), CtxStart, true);
			Seq->GetBoneTransform(TEnd, FSkeletonPoseBoneIndex(BoneIdx), CtxEnd, true);
			return (TEnd.GetTranslation() - TStart.GetTranslation()).Size2D();
		};

		const float RootDrift = CheckBoneDrift(TEXT("root"));
		const float PelvisDrift = CheckBoneDrift(TEXT("pelvis"));
		return Seq->bForceRootLock ? (PelvisDrift < 45.0f) : ((RootDrift < 35.0f) && (PelvisDrift < 40.0f));
	}

	void ImportAndRetargetSinglePack(
		const FString& MixamoDir,
		const FString& MeshFbxFilename,
		const FString& MeshAssetName,
		const FString& RigTag,
		const FString& AnimImportDest,
		const FString& RetargetDest,
		const FString& KeyPrefix,
		USkeletalMesh* MannyMesh,
		UIKRigDefinition* MannyRig,
		TMap<FString, UAnimSequence*>& OutRetargetedAnims)
	{
		const FString MeshPath = MixamoDir / MeshFbxFilename;
		if (!FPaths::FileExists(MeshPath))
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("Mixamo mesh %s not found at %s; skipping pack."), *MeshFbxFilename, *MeshPath);
			return;
		}

		IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();

		// Fast path: if this pack was already retargeted onto Manny, reuse existing AnimSequences cleanly
		IAssetRegistry& AssetReg = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		AssetReg.ScanPathsSynchronous({ RetargetDest }, false);
		TArray<FAssetData> ExistingRetargeted;
		AssetReg.GetAssetsByPath(FName(*RetargetDest), ExistingRetargeted, false);
		int32 CachedCount = 0;
		for (const FAssetData& Data : ExistingRetargeted)
		{
			if (Data.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName())
			{
				if (UAnimSequence* Seq = Cast<UAnimSequence>(Data.GetAsset()))
				{
					if (MannyMesh && Seq->GetSkeleton() != MannyMesh->GetSkeleton())
					{
						continue;
					}
					const bool bBaked = BakeMixamoRootToPelvis(Seq);
					if (!bBaked && (Seq->bEnableRootMotion || !Seq->bForceRootLock))
					{
						Seq->bEnableRootMotion = false;
						Seq->bForceRootLock = true;
						Seq->PostEditChange();
						SavePackageAsset(Seq);
					}
					const FString Normalized = NormalizeClipKey(Seq->GetName());
					const FString MapKey = Normalized.StartsWith(KeyPrefix) ? Normalized : (KeyPrefix + Normalized);
					OutRetargetedAnims.Add(MapKey, Seq);
					OutRetargetedAnims.Add(Seq->GetName(), Seq);
					++CachedCount;
				}
			}
		}
		if (CachedCount >= 40 && !FParse::Param(FCommandLine::Get(), TEXT("ForceReimport")))
		{
			UE_LOG(LogAshboundSetup, Log, TEXT("Reused %d existing retargeted Mixamo clips from %s."), CachedCount, *RetargetDest);
			return;
		}

		const FString MeshObjectPath = FString::Printf(TEXT("/Game/Ashbound/Mixamo/%s.%s"), *MeshAssetName, *MeshAssetName);
		USkeletalMesh* MixamoMesh = LoadOrNull<USkeletalMesh>(MeshObjectPath);
		if (!MixamoMesh || !MixamoMesh->GetSkeleton())
		{
			UFbxFactory* MeshFactory = NewObject<UFbxFactory>();
			MeshFactory->ImportUI = NewObject<UFbxImportUI>(MeshFactory);
			MeshFactory->ImportUI->bImportAsSkeletal = true;
			MeshFactory->ImportUI->bImportMesh = true;
			MeshFactory->ImportUI->bImportAnimations = false;
			MeshFactory->ImportUI->bImportMaterials = false;
			MeshFactory->ImportUI->bImportTextures = false;
			MeshFactory->ImportUI->MeshTypeToImport = FBXIT_SkeletalMesh;

			UAutomatedAssetImportData* MeshImport = NewObject<UAutomatedAssetImportData>();
			MeshImport->bReplaceExisting = true;
			MeshImport->DestinationPath = TEXT("/Game/Ashbound/Mixamo");
			MeshImport->Factory = MeshFactory;
			MeshImport->Filenames.Add(MeshPath);
			TArray<UObject*> Imported = AssetTools.ImportAssetsAutomated(MeshImport);
			for (UObject* Obj : Imported)
			{
				SavePackageAsset(Obj);
				if (USkeletalMesh* SKM = Cast<USkeletalMesh>(Obj))
				{
					MixamoMesh = SKM;
				}
			}
		}

		USkeleton* MixamoSkeleton = MixamoMesh ? MixamoMesh->GetSkeleton() : nullptr;
		if (MixamoSkeleton)
		{
			SavePackageAsset(MixamoSkeleton);
		}
		if (!MixamoMesh || !MixamoSkeleton)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("Could not obtain Mixamo mesh/skeleton for %s."), *MeshFbxFilename);
			return;
		}

		TArray<FString> FoundFbxFiles;
		IFileManager::Get().FindFiles(FoundFbxFiles, *(MixamoDir / TEXT("*.fbx")), true, false);
		FoundFbxFiles.Sort();

		TArray<FAssetData> SourceAnimsToRetarget;
		UFbxFactory* AnimFactory = NewObject<UFbxFactory>();
		AnimFactory->ImportUI = NewObject<UFbxImportUI>(AnimFactory);
		AnimFactory->ImportUI->bImportAsSkeletal = false;
		AnimFactory->ImportUI->bImportMesh = false;
		AnimFactory->ImportUI->bImportAnimations = true;
		AnimFactory->ImportUI->MeshTypeToImport = FBXIT_Animation;
		AnimFactory->ImportUI->Skeleton = MixamoSkeleton;
		if (AnimFactory->ImportUI->AnimSequenceImportData)
		{
			AnimFactory->ImportUI->AnimSequenceImportData->bSnapToClosestFrameBoundary = true;
		}

		UAutomatedAssetImportData* AnimImport = NewObject<UAutomatedAssetImportData>();
		AnimImport->bReplaceExisting = true;
		AnimImport->DestinationPath = AnimImportDest;
		AnimImport->Factory = AnimFactory;

		for (const FString& FileName : FoundFbxFiles)
		{
			if (FileName.Equals(MeshFbxFilename, ESearchCase::IgnoreCase) ||
				FileName.Equals(TEXT("X Bot.fbx"), ESearchCase::IgnoreCase) ||
				FileName.Equals(TEXT("Ch24_nonPBR.fbx"), ESearchCase::IgnoreCase))
			{
				continue;
			}
			AnimImport->Filenames.Add(MixamoDir / FileName);
		}

		if (AnimImport->Filenames.Num() > 0)
		{
			TArray<UObject*> ImportedAnims = AssetTools.ImportAssetsAutomated(AnimImport);
			for (UObject* Obj : ImportedAnims)
			{
				if (UAnimSequence* Seq = Cast<UAnimSequence>(Obj))
				{
					SavePackageAsset(Seq);
					SourceAnimsToRetarget.Add(FAssetData(Seq));
				}
			}
		}

		if (SourceAnimsToRetarget.Num() == 0 || !MannyMesh || !MannyRig)
		{
			return;
		}

		const FString RigPkgPath = FString::Printf(TEXT("/Game/Ashbound/Mixamo/IK_%s"), *RigTag);
		UPackage* RigPkg = PreparePackage(RigPkgPath);
		const FString RigName = FPackageName::GetShortName(RigPkgPath);
		UIKRigDefinition* MixamoRig = FindObject<UIKRigDefinition>(RigPkg, *RigName);
		if (!MixamoRig)
		{
			MixamoRig = NewObject<UIKRigDefinition>(RigPkg, FName(*RigName), RF_Public | RF_Standalone);
		}
		UIKRigController* Ctrl = UIKRigController::GetController(MixamoRig);
		if (!Ctrl)
		{
			UE_LOG(LogAshboundSetup, Error, TEXT("Could not obtain IK Rig controller for %s."), *RigName);
			return;
		}
		Ctrl->SetSkeletalMesh(MixamoMesh);
		Ctrl->ApplyAutoGeneratedRetargetDefinition();
		FAssetRegistryModule::AssetCreated(MixamoRig);
		SavePackageAsset(MixamoRig);

		const FString RtgName = FString::Printf(TEXT("RTG_%s_ToManny"), *RigTag);
		const FString RtgPkgPath = FString::Printf(TEXT("/Game/Ashbound/Mixamo/%s"), *RtgName);
		UPackage* RtgPkg = PreparePackage(RtgPkgPath);
		UIKRetargeter* Retargeter = FindObject<UIKRetargeter>(RtgPkg, *RtgName);
		if (!Retargeter)
		{
			Retargeter = NewObject<UIKRetargeter>(RtgPkg, FName(*RtgName), RF_Public | RF_Standalone);
		}
		UIKRetargeterController* RtgCtrl = UIKRetargeterController::GetController(Retargeter);
		if (!RtgCtrl)
		{
			UE_LOG(LogAshboundSetup, Error, TEXT("Could not obtain IK Retargeter controller for %s."), *RtgName);
			return;
		}
		RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Source, MixamoRig);
		RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Target, MannyRig);
		RtgCtrl->RemoveAllOps();
		RtgCtrl->AddDefaultOps();
		RtgCtrl->AutoMapChains(EAutoMapChainType::Fuzzy, true);
		RtgCtrl->AutoAlignAllBones(ERetargetSourceOrTarget::Source, ERetargetAutoAlignMethod::ChainToChain);
		for (int32 OpIdx = 0; OpIdx < RtgCtrl->GetNumRetargetOps(); ++OpIdx)
		{
			if (UIKRetargetPelvisMotionController* PelvisCtrl = Cast<UIKRetargetPelvisMotionController>(RtgCtrl->GetOpController(OpIdx)))
			{
				FIKRetargetPelvisMotionOpSettings PelvisSettings = PelvisCtrl->GetSettings();
				PelvisSettings.ScaleHorizontal = 0.0;
				PelvisSettings.AffectIKHorizontal = 0.0;
				PelvisCtrl->SetSettings(PelvisSettings);
			}
		}
		FAssetRegistryModule::AssetCreated(Retargeter);
		SavePackageAsset(Retargeter);

		FIKRetargetBatchOperationInputs BatchInputs;
		BatchInputs.AssetsToRetarget = SourceAnimsToRetarget;
		BatchInputs.SourceMesh = MixamoMesh;
		BatchInputs.TargetMesh = MannyMesh;
		BatchInputs.IKRetargetAsset = Retargeter;
		BatchInputs.TargetPath = RetargetDest;
		BatchInputs.bOverwriteExistingFiles = true;
		BatchInputs.bIncludeReferencedAssets = false;

		int32 RetargetCount = 0;
		const TArray<FIKRetargetBatchAssetResult> Results = UIKRetargetBatchOperation::RunBatchRetargetWithResults(BatchInputs);
		for (const FIKRetargetBatchAssetResult& Res : Results)
		{
			if (Res.Status == EIKRetargetBatchAssetStatus::Retargeted)
			{
				if (UAnimSequence* RetSeq = Cast<UAnimSequence>(Res.RetargetedAsset.GetAsset()))
				{
					if (!BakeMixamoRootToPelvis(RetSeq))
					{
						RetSeq->bEnableRootMotion = false;
						RetSeq->bForceRootLock = true;
						RetSeq->PostEditChange();
						SavePackageAsset(RetSeq);
					}
					const FString Normalized = NormalizeClipKey(RetSeq->GetName());
					const FString MapKey = Normalized.StartsWith(KeyPrefix) ? Normalized : (KeyPrefix + Normalized);
					OutRetargetedAnims.Add(MapKey, RetSeq);
					OutRetargetedAnims.Add(RetSeq->GetName(), RetSeq);
					++RetargetCount;
				}
			}
		}
		UE_LOG(LogAshboundSetup, Log, TEXT("Retargeted %d Mixamo clips from %s onto Manny."), RetargetCount, *MixamoDir);
	}

	void ImportAndRetargetMixamoPack(TMap<FString, UAnimSequence*>& OutRetargetedAnims)
	{
		USkeletalMesh* MannyMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
		if (!MannyMesh)
		{
			return;
		}

		UPackage* MannyRigPkg = PreparePackage(TEXT("/Game/Ashbound/Mixamo/IK_Manny"));
		UIKRigDefinition* MannyRig = FindObject<UIKRigDefinition>(MannyRigPkg, TEXT("IK_Manny"));
		if (!MannyRig)
		{
			MannyRig = NewObject<UIKRigDefinition>(MannyRigPkg, TEXT("IK_Manny"), RF_Public | RF_Standalone);
		}
		UIKRigController* MannyCtrl = UIKRigController::GetController(MannyRig);
		if (!MannyCtrl)
		{
			UE_LOG(LogAshboundSetup, Error, TEXT("Could not obtain IK Rig controller for IK_Manny."));
			return;
		}
		MannyCtrl->SetSkeletalMesh(MannyMesh);
		MannyCtrl->ApplyAutoGeneratedRetargetDefinition();
		FAssetRegistryModule::AssetCreated(MannyRig);
		SavePackageAsset(MannyRig);

		// Pack 1: Two-Handed Great Sword (Katana) Pack — prioritized first
		ImportAndRetargetSinglePack(
			FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("SourceArt/Mixamo/GreatSwordPack")),
			TEXT("Ch24_nonPBR.fbx"),
			TEXT("Ch24_nonPBR"),
			TEXT("MixamoGS"),
			TEXT("/Game/Ashbound/Mixamo/Anims/GreatSword"),
			TEXT("/Game/Ashbound/Animations/Retargeted/GreatSword"),
			TEXT("gs_"),
			MannyMesh,
			MannyRig,
			OutRetargetedAnims);

		// Pack 2: Sword & Shield Pack (block idle, crouches, extra slashes/impacts/deaths)
		ImportAndRetargetSinglePack(
			FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("SourceArt/Mixamo/SwordAndShieldPack")),
			TEXT("X Bot.fbx"),
			TEXT("X_Bot"),
			TEXT("MixamoSS"),
			TEXT("/Game/Ashbound/Mixamo/Anims"),
			TEXT("/Game/Ashbound/Animations/Retargeted"),
			TEXT("ss_"),
			MannyMesh,
			MannyRig,
			OutRetargetedAnims);
	}

	UAnimSequence* FindRetargetedClip(const TMap<FString, UAnimSequence*>& RetargetedAnims, const FString& ClipKey)
	{
		if (ClipKey.IsEmpty())
		{
			return nullptr;
		}
		if (UAnimSequence* Exact = RetargetedAnims.FindRef(ClipKey))
		{
			return Exact;
		}
		TArray<FString> SortedKeys;
		RetargetedAnims.GetKeys(SortedKeys);
		SortedKeys.Sort();
		for (const FString& Key : SortedKeys)
		{
			if (Key.Equals(ClipKey, ESearchCase::IgnoreCase) || NormalizeClipKey(Key).Equals(NormalizeClipKey(ClipKey), ESearchCase::IgnoreCase))
			{
				return RetargetedAnims.FindRef(Key);
			}
		}
		return nullptr;
	}

	UAnimSequence* CreateNonRootMotionDodgeSequence(UAnimSequence* SourceDash)
	{
		if (!SourceDash)
		{
			return nullptr;
		}
		const FString DestPkgPath = TEXT("/Game/Ashbound/Animations/AS_Ashbound_Dodge");
		if (UAnimSequence* Existing = LoadOrNull<UAnimSequence>(DestPkgPath + TEXT(".AS_Ashbound_Dodge")))
		{
			Existing->bEnableRootMotion = false;
			Existing->bForceRootLock = true;
			Existing->PostEditChange();
			SavePackageAsset(Existing);
			return Existing;
		}

		IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
		UAnimSequence* Dupe = Cast<UAnimSequence>(AssetTools.DuplicateAsset(TEXT("AS_Ashbound_Dodge"), TEXT("/Game/Ashbound/Animations"), SourceDash));
		if (Dupe)
		{
			Dupe->bEnableRootMotion = false;
			Dupe->bForceRootLock = true;
			Dupe->PostEditChange();
			FAssetRegistryModule::AssetCreated(Dupe);
			SavePackageAsset(Dupe);
		}
		return Dupe;
	}

	UBlendSpace* CreateSwordLocomotionBlendSpace(
		USkeleton* MannySkeleton,
		USkeletalMesh* MannyMesh,
		const TMap<FString, UAnimSequence*>& RetargetedAnims)
	{
		if (!MannySkeleton)
		{
			return nullptr;
		}

		const FString BSPkgPath = TEXT("/Game/Ashbound/Animations/BS_Ashbound_SwordLocomotion");
		UBlendSpace* BlendSpace = LoadOrNull<UBlendSpace>(BSPkgPath + TEXT(".BS_Ashbound_SwordLocomotion"));
		if (!BlendSpace)
		{
			UPackage* Pkg = PreparePackage(BSPkgPath);
			UBlendSpaceFactoryNew* Factory = NewObject<UBlendSpaceFactoryNew>();
			Factory->TargetSkeleton = MannySkeleton;
			Factory->PreviewSkeletalMesh = MannyMesh;
			BlendSpace = Cast<UBlendSpace>(Factory->FactoryCreateNew(UBlendSpace::StaticClass(), Pkg, TEXT("BS_Ashbound_SwordLocomotion"), RF_Public | RF_Standalone, nullptr, GWarn));
		}
		if (BlendSpace && BlendSpace->GetSkeleton() != MannySkeleton)
		{
			BlendSpace->ClearFlags(RF_Public | RF_Standalone);
			BlendSpace->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
			UPackage* Pkg = PreparePackage(BSPkgPath);
			UBlendSpaceFactoryNew* Factory = NewObject<UBlendSpaceFactoryNew>();
			Factory->TargetSkeleton = MannySkeleton;
			Factory->PreviewSkeletalMesh = MannyMesh;
			BlendSpace = Cast<UBlendSpace>(Factory->FactoryCreateNew(UBlendSpace::StaticClass(), Pkg, TEXT("BS_Ashbound_SwordLocomotion"), RF_Public | RF_Standalone, nullptr, GWarn));
		}
		if (!BlendSpace)
		{
			return nullptr;
		}

		auto PickInPlaceLocomotion = [&](const TArray<FString>& MixamoCandidates, const FString& FallbackPath) -> UAnimSequence*
		{
			for (const FString& Key : MixamoCandidates)
			{
				if (UAnimSequence* Candidate = FindRetargetedClip(RetargetedAnims, Key))
				{
					if (Candidate->GetSkeleton() == MannySkeleton && IsClipInPlace(Candidate, MannySkeleton))
					{
						return Candidate;
					}
				}
			}
			UAnimSequence* Fallback = LoadOrNull<UAnimSequence>(FallbackPath);
			return (Fallback && Fallback->GetSkeleton() == MannySkeleton) ? Fallback : nullptr;
		};

		UAnimSequence* IdleSeq = PickInPlaceLocomotion(
			{ TEXT("gs_idle"), TEXT("ss_idle") },
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
		// Exact foot-travel-verified Mixamo Sword & Shield locomotion (Manny local space: +Y=Fwd, -Y=Bwd, +X=Left, -X=Right).
		// Walk row durations: 1.10s - 1.30s; Run row durations: 0.53s - 0.70s.
		UAnimSequence* WalkFwdSeq = PickInPlaceLocomotion(
			{ TEXT("ss_walk") },
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"));
		UAnimSequence* WalkBwdSeq = PickInPlaceLocomotion(
			{ TEXT("ss_walk__2_") },
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Bwd.MF_Unarmed_Walk_Bwd"));
		UAnimSequence* WalkLeftSeq = PickInPlaceLocomotion(
			{ TEXT("ss_strafe__2_") },
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Left.MF_Unarmed_Walk_Left"));
		UAnimSequence* WalkRightSeq = PickInPlaceLocomotion(
			{ TEXT("ss_strafe") },
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Right.MF_Unarmed_Walk_Right"));

		UAnimSequence* RunFwdSeq = PickInPlaceLocomotion(
			{ TEXT("ss_run") },
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"));
		UAnimSequence* RunBwdSeq = PickInPlaceLocomotion(
			{ TEXT("ss_run__2_") },
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Bwd.MF_Unarmed_Jog_Bwd"));
		UAnimSequence* RunLeftSeq = PickInPlaceLocomotion(
			{ TEXT("ss_strafe__3_") },
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Left.MF_Unarmed_Jog_Left"));
		UAnimSequence* RunRightSeq = PickInPlaceLocomotion(
			{ TEXT("ss_strafe__4_") },
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Right.MF_Unarmed_Jog_Right"));

		UBlendSpaceController* BSCtrl = UBlendSpaceController::Get(BlendSpace);
		if (BSCtrl)
		{
			BSCtrl->OpenBracket(FText::FromString(TEXT("Configure Ashbound Sword Locomotion BlendSpace")), false);
			BSCtrl->ClearSamples(false);

			FBlendParameter DirParam;
			DirParam.DisplayName = TEXT("Direction");
			DirParam.Min = -180.0f;
			DirParam.Max = 180.0f;
			DirParam.GridNum = 8;
			DirParam.bWrapInput = true;

			FBlendParameter SpeedParam;
			SpeedParam.DisplayName = TEXT("Speed");
			SpeedParam.Min = 0.0f;
			SpeedParam.Max = 750.0f;
			SpeedParam.GridNum = 4;
			SpeedParam.bWrapInput = false;

			BSCtrl->SetAxisParameter(0, DirParam, false);
			BSCtrl->SetAxisParameter(1, SpeedParam, false);

			auto SafeAddSample = [&](UAnimSequence* Seq, float Dir, float Speed)
			{
				if (Seq)
				{
					BSCtrl->AddAnimationSample(Seq, FVector(Dir, Speed, 0.0f), false);
				}
			};

			// Idle row (Speed = 0)
			SafeAddSample(IdleSeq, -180.0f, 0.0f);
			SafeAddSample(IdleSeq, -90.0f, 0.0f);
			SafeAddSample(IdleSeq, 0.0f, 0.0f);
			SafeAddSample(IdleSeq, 90.0f, 0.0f);
			SafeAddSample(IdleSeq, 180.0f, 0.0f);

			// Walk / Patrol / AI chase row (Speed = 380)
			SafeAddSample(WalkBwdSeq, -180.0f, 380.0f);
			SafeAddSample(WalkLeftSeq, -90.0f, 380.0f);
			SafeAddSample(WalkFwdSeq, 0.0f, 380.0f);
			SafeAddSample(WalkRightSeq, 90.0f, 380.0f);
			SafeAddSample(WalkBwdSeq, 180.0f, 380.0f);

			// Combat Run / Sprint row (Speed = 720)
			SafeAddSample(RunBwdSeq, -180.0f, 720.0f);
			SafeAddSample(RunLeftSeq, -90.0f, 720.0f);
			SafeAddSample(RunFwdSeq, 0.0f, 720.0f);
			SafeAddSample(RunRightSeq, 90.0f, 720.0f);
			SafeAddSample(RunBwdSeq, 180.0f, 720.0f);

			BSCtrl->CloseBracket(false);
		}

		BlendSpace->ValidateSampleData();
		BlendSpace->ResampleData();
		BlendSpace->PostEditChange();
		FAssetRegistryModule::AssetCreated(BlendSpace);
		SavePackageAsset(BlendSpace);
		UE_LOG(LogAshboundSetup, Log, TEXT("Configured BS_Ashbound_SwordLocomotion with Idle=%s WalkFwd=%s RunFwd=%s"),
			*GetNameSafe(IdleSeq), *GetNameSafe(WalkFwdSeq), *GetNameSafe(RunFwdSeq));
		return BlendSpace;
	}

	struct FMontageBuildSpec
	{
		FString MontageName;
		FName SectionName;
		FName AttackId;
		float PlayRate;
		float StartupSec;
		float TrackingWindowSec;
		float CommitSec;
		EPerilousType PerilousType;
		bool bAddWeaponTrace;
		bool bAddComboCancel;
		bool bAddDodgeIFrames;
		bool bAddDeathblowCollapse;
		FString PreferredMixamoClipKey;
		FString FallbackMannyAnimPath;
	};

	UAnimMontage* BuildMontageWithNotifies(
		const FMontageBuildSpec& Spec,
		USkeleton* MannySkeleton,
		USkeletalMesh* MannyMesh,
		const TMap<FString, UAnimSequence*>& RetargetedMixamoAnims)
	{
		UAnimSequence* SrcSeq = nullptr;
		if (!Spec.PreferredMixamoClipKey.IsEmpty())
		{
			SrcSeq = FindRetargetedClip(RetargetedMixamoAnims, Spec.PreferredMixamoClipKey);
		}
		if (!SrcSeq && !Spec.FallbackMannyAnimPath.IsEmpty())
		{
			SrcSeq = LoadOrNull<UAnimSequence>(Spec.FallbackMannyAnimPath);
		}
		if (SrcSeq && Spec.MontageName == TEXT("AM_Dodge"))
		{
			if (UAnimSequence* DodgeNoRM = CreateNonRootMotionDodgeSequence(SrcSeq))
			{
				SrcSeq = DodgeNoRM;
			}
		}
		if (!SrcSeq)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("No source anim found for %s"), *Spec.MontageName);
			return nullptr;
		}

		const FString PkgPath = TEXT("/Game/Ashbound/Animations/Montages") / Spec.MontageName;
		if (UAnimMontage* OldMontage = LoadOrNull<UAnimMontage>(PkgPath + TEXT(".") + Spec.MontageName))
		{
			OldMontage->ClearFlags(RF_Public | RF_Standalone);
			OldMontage->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
		}
		UPackage* Pkg = PreparePackage(PkgPath);

		UAnimMontageFactory* Factory = NewObject<UAnimMontageFactory>();
		Factory->TargetSkeleton = MannySkeleton;
		Factory->SourceAnimation = SrcSeq;
		Factory->PreviewSkeletalMesh = MannyMesh;

		UAnimMontage* Montage = Cast<UAnimMontage>(Factory->FactoryCreateNew(UAnimMontage::StaticClass(), Pkg, FName(*Spec.MontageName), RF_Public | RF_Standalone, nullptr, GWarn));
		if (!Montage)
		{
			return nullptr;
		}

		UAnimMontageFactory::EnsureStartingSection(Montage);
		if (Montage->CompositeSections.Num() > 0 && !Spec.SectionName.IsNone())
		{
			Montage->CompositeSections[0].SectionName = Spec.SectionName;
		}
		if (Montage->SlotAnimTracks.Num() > 0)
		{
			Montage->SlotAnimTracks[0].SlotName = TEXT("DefaultSlot");
		}
		// Smooth Inertialization-friendly blend timings for fluid Sekiro-like combo chains
		Montage->RateScale = Spec.bAddWeaponTrace ? 1.0f : Spec.PlayRate;
		Montage->BlendIn.SetBlendTime(0.08f);
		Montage->BlendIn.SetBlendOption(EAlphaBlendOption::Cubic);
		Montage->BlendOut.SetBlendTime(0.16f);
		Montage->BlendOut.SetBlendOption(EAlphaBlendOption::Cubic);
		Montage->bEnableAutoBlendOut = true;

		const float AnimLen = FMath::Max(0.35f, Montage->GetPlayLength());
		const float MaxNotifyTime = FMath::Max(0.02f, AnimLen - 0.05f);
		auto AddNotifyState = [&](UAnimNotifyState* StateObj, float StartTime, float Duration)
		{
			const float ClampedStart = FMath::Clamp(StartTime, 0.01f, MaxNotifyTime);
			FAnimNotifyEvent& Ev = Montage->Notifies.AddDefaulted_GetRef();
			Ev.NotifyName = FName(*StateObj->GetClass()->GetName());
			Ev.Link(Montage, ClampedStart);
			Ev.SetTime(ClampedStart);
			Ev.SetDuration(FMath::Clamp(Duration, 0.04f, FMath::Max(0.05f, AnimLen - ClampedStart)));
			Ev.NotifyStateClass = StateObj;
		};

		auto AddNotifyInstant = [&](UAnimNotify* NotifyObj, float Time)
		{
			const float ClampedTime = FMath::Clamp(Time, 0.01f, FMath::Max(0.02f, AnimLen - 0.02f));
			FAnimNotifyEvent& Ev = Montage->Notifies.AddDefaulted_GetRef();
			Ev.NotifyName = FName(*NotifyObj->GetClass()->GetName());
			Ev.Link(Montage, ClampedTime);
			Ev.SetTime(ClampedTime);
			Ev.Notify = NotifyObj;
		};

		if (Spec.bAddWeaponTrace)
		{
			UANS_AttackTracking* Tracking = NewObject<UANS_AttackTracking>(Montage);
			Tracking->TurnSpeedDegPerSec = 540.0f;
			AddNotifyState(Tracking, 0.01f, FMath::Max(0.08f, Spec.TrackingWindowSec));

			UAN_AttackCommit* Commit = NewObject<UAN_AttackCommit>(Montage);
			Commit->PerilousType = Spec.PerilousType;
			AddNotifyInstant(Commit, FMath::Max(0.02f, Spec.CommitSec));

			UANS_WeaponTrace* Trace = NewObject<UANS_WeaponTrace>(Montage);
			Trace->AttackId = Spec.AttackId;
			// Start trace 0.04s early and cover 0.28s across peak swing so fast blades connect reliably.
			const float TraceStart = FMath::Max(0.03f, Spec.StartupSec - 0.04f);
			AddNotifyState(Trace, TraceStart, FMath::Clamp(0.28f, 0.16f, FMath::Max(0.16f, AnimLen - TraceStart - 0.04f)));
		}

		if (Spec.bAddComboCancel)
		{
			UANS_ComboCancelWindow* ComboCancel = NewObject<UANS_ComboCancelWindow>(Montage);
			// Open combo cancel cleanly right after blade impact so mashing LMB chains seamlessly without dead-tail stalls.
			const float CancelStart = FMath::Clamp(Spec.StartupSec + 0.16f, 0.24f, AnimLen * 0.72f);
			AddNotifyState(ComboCancel, CancelStart, FMath::Max(0.20f, AnimLen - CancelStart - 0.03f));
		}

		if (Spec.bAddDodgeIFrames)
		{
			UANS_IFrameWindow* IFrames = NewObject<UANS_IFrameWindow>(Montage);
			IFrames->bEnableMikiriWindow = false;
			// Exact Elden Ring medium-load roll i-frames: ~0.433s (13 frames @ 30 FPS / 26 @ 60 FPS), scaled to unscaled sequence time.
			const float SafeRate = FMath::Max(0.1f, Spec.PlayRate);
			AddNotifyState(IFrames, 0.005f, FMath::Min(0.433f * SafeRate, AnimLen * 0.75f));
		}

		if (Spec.bAddDeathblowCollapse)
		{
			UAN_DeathblowCollapse* Collapse = NewObject<UAN_DeathblowCollapse>(Montage);
			AddNotifyInstant(Collapse, AnimLen * 0.45f);
		}

		Montage->SortNotifies();
		Montage->PostEditChange();
		FAssetRegistryModule::AssetCreated(Montage);
		SavePackageAsset(Montage);
		return Montage;
	}

	UAnimBlueprint* CreateAshboundAnimBlueprint(
		USkeleton* MannySkeleton,
		USkeletalMesh* MannyMesh,
		UBlendSpace* SwordLocomotionBS,
		const TMap<FString, UAnimSequence*>& RetargetedAnims)
	{
		const FString DestPath = TEXT("/Game/Ashbound/Animations/ABP_Ashbound");
		UAnimBlueprint* NewABP = LoadOrNull<UAnimBlueprint>(DestPath + TEXT(".ABP_Ashbound"));
		if (NewABP && NewABP->ParentClass != UAshboundAnimInstance::StaticClass())
		{
			if (UPackage* OldPkg = NewABP->GetOutermost())
			{
				TArray<UObject*> PkgObjects;
				GetObjectsWithPackage(OldPkg, PkgObjects, false);
				for (UObject* Obj : PkgObjects)
				{
					if (Obj)
					{
						Obj->ClearFlags(RF_Public | RF_Standalone);
						Obj->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
					}
				}
				ResetLoaders(OldPkg);
			}
			FString OldFilename;
			if (FPackageName::TryConvertLongPackageNameToFilename(DestPath, OldFilename, FPackageName::GetAssetPackageExtension()))
			{
				IFileManager::Get().Delete(*OldFilename, false, true);
			}
			NewABP = nullptr;
		}

		if (!NewABP)
		{
			UAnimBlueprint* SrcABP = LoadOrNull<UAnimBlueprint>(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed"));
			if (SrcABP)
			{
				IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
				NewABP = Cast<UAnimBlueprint>(AssetTools.DuplicateAsset(TEXT("ABP_Ashbound"), TEXT("/Game/Ashbound/Animations"), SrcABP));
			}
			else
			{
				UPackage* Pkg = PreparePackage(DestPath);
				UAnimBlueprintFactory* Factory = NewObject<UAnimBlueprintFactory>();
				Factory->BlueprintType = BPTYPE_Normal;
				Factory->ParentClass = UAshboundAnimInstance::StaticClass();
				Factory->TargetSkeleton = MannySkeleton;
				Factory->PreviewSkeletalMesh = MannyMesh;
				NewABP = Cast<UAnimBlueprint>(Factory->FactoryCreateNew(UAnimBlueprint::StaticClass(), Pkg, TEXT("ABP_Ashbound"), RF_Public | RF_Standalone, nullptr, GWarn));
			}
		}
		if (!NewABP)
		{
			return nullptr;
		}
		NewABP->TargetSkeleton = MannySkeleton;
		if (MannyMesh)
		{
			NewABP->SetPreviewMesh(MannyMesh);
		}
		// Wipe cloned EventGraph/Variables/SubGraphs before reparenting cleanly to UAshboundAnimInstance
		NewABP->NewVariables.Empty();
		for (UEdGraph* UG : NewABP->UbergraphPages)
		{
			if (UG)
			{
				TArray<UEdGraphNode*> OldNodes = UG->Nodes;
				for (UEdGraphNode* N : OldNodes)
				{
					if (N)
					{
						UG->RemoveNode(N);
					}
				}
			}
		}
		TArray<UEdGraph*> ExtraGraphs;
		for (UEdGraph* FG : NewABP->FunctionGraphs)
		{
			if (FG && !FG->IsA<UAnimationGraph>())
			{
				ExtraGraphs.Add(FG);
			}
			else if (FG)
			{
				FG->SubGraphs.Empty();
			}
		}
		for (UEdGraph* EG : ExtraGraphs)
		{
			FBlueprintEditorUtils::RemoveGraph(NewABP, EG, EGraphRemoveFlags::None);
		}
		NewABP->DelegateSignatureGraphs.Empty();
		NewABP->ParentClass = UAshboundAnimInstance::StaticClass();
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(NewABP);
		FKismetEditorUtilities::CompileBlueprint(NewABP);
		UE_LOG(LogAshboundSetup, Log, TEXT("ABP_Ashbound ready: Parent=%s SkelClass=%s GenClass=%s"),
			*GetNameSafe(NewABP->ParentClass), *GetNameSafe(NewABP->SkeletonGeneratedClass), *GetNameSafe(NewABP->GeneratedClass));

		UEdGraph* AnimGraph = nullptr;
		for (UEdGraph* Graph : NewABP->FunctionGraphs)
		{
			if (Graph && Graph->IsA<UAnimationGraph>())
			{
				AnimGraph = Graph;
				break;
			}
		}

		if (AnimGraph)
		{
			UAnimGraphNode_Root* RootNode = FBlueprintEditorUtils::GetAnimGraphRoot(AnimGraph);
			if (RootNode)
			{
				TArray<UEdGraphNode*> ToRemove;
				for (UEdGraphNode* Node : AnimGraph->Nodes)
				{
					if (Node && Node != RootNode)
					{
						ToRemove.Add(Node);
					}
				}
				for (UEdGraphNode* Node : ToRemove)
				{
					AnimGraph->RemoveNode(Node);
				}

				auto FindPoseOutputPin = [](UEdGraphNode* Node) -> UEdGraphPin*
				{
					for (UEdGraphPin* Pin : Node->Pins)
					{
						if (Pin && Pin->Direction == EGPD_Output)
						{
							return Pin;
						}
					}
					return nullptr;
				};

				auto FindPoseInputPin = [](UEdGraphNode* Node, int32 TargetIdx) -> UEdGraphPin*
				{
					int32 Seen = 0;
					for (UEdGraphPin* Pin : Node->Pins)
					{
						if (Pin && Pin->Direction == EGPD_Input && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Struct)
						{
							if (Seen == TargetIdx)
							{
								return Pin;
							}
							++Seen;
						}
					}
					return nullptr;
				};

				const UEdGraphSchema* GraphSchema = AnimGraph->GetSchema();
				auto TryLink = [&](UEdGraphPin* OutPin, UEdGraphPin* InPin, const TCHAR* Desc)
				{
					if (!OutPin || !InPin)
					{
						UE_LOG(LogAshboundSetup, Warning, TEXT("Missing pin when wiring %s (Out=%s In=%s)"),
							Desc, OutPin ? *OutPin->PinName.ToString() : TEXT("null"), InPin ? *InPin->PinName.ToString() : TEXT("null"));
						return;
					}
					if (!GraphSchema->TryCreateConnection(OutPin, InPin))
					{
						UE_LOG(LogAshboundSetup, Warning, TEXT("Schema TryCreateConnection failed for %s (%s -> %s), falling back to MakeLinkTo"),
							Desc, *OutPin->PinName.ToString(), *InPin->PinName.ToString());
						OutPin->MakeLinkTo(InPin);
					}
				};

				auto SpawnVarGetter = [&](FName VarName, int32 X, int32 Y) -> UEdGraphPin*
				{
					FProperty* Prop = UAshboundAnimInstance::StaticClass()->FindPropertyByName(VarName);
					if (!Prop)
					{
						return nullptr;
					}
					UBlueprintVariableNodeSpawner* Spawner = UBlueprintVariableNodeSpawner::CreateFromMemberOrParam(
						UK2Node_VariableGet::StaticClass(), Prop, nullptr, UAshboundAnimInstance::StaticClass());
					if (!Spawner)
					{
						return nullptr;
					}
					UEdGraphNode* Spawned = Spawner->Invoke(AnimGraph, IBlueprintNodeBinder::FBindingSet(), FVector2D(X, Y));
					if (UK2Node_VariableGet* Getter = Cast<UK2Node_VariableGet>(Spawned))
					{
						return Getter->GetValuePin();
					}
					return nullptr;
				};

				// 1. BlendSpace Player (Idle / Walk / Run / Strafe)
				FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> BSCreator(*AnimGraph);
				UAnimGraphNode_BlendSpacePlayer* BSNode = BSCreator.CreateNode();
				BSNode->NodePosX = -1100;
				BSNode->NodePosY = 0;
				BSCreator.Finalize();
				BSNode->SetAnimationAsset(SwordLocomotionBS);

				TryLink(SpawnVarGetter(TEXT("MovementDirection"), -1350, 40), BSNode->FindPin(TEXT("X")), TEXT("MovementDirection->BS.X"));
				TryLink(SpawnVarGetter(TEXT("GroundSpeed"), -1350, 120), BSNode->FindPin(TEXT("Y")), TEXT("GroundSpeed->BS.Y"));

				FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*AnimGraph);
				UAnimGraphNode_Slot* SlotNode = SlotCreator.CreateNode();
				SlotNode->NodePosX = 40;
				SlotNode->NodePosY = -80;
				SlotNode->Node.SlotName = TEXT("DefaultSlot");
				SlotNode->Node.bAlwaysUpdateSourcePose = true;
				SlotCreator.Finalize();
				TryLink(FindPoseOutputPin(SlotNode), FindPoseInputPin(RootNode, 0), TEXT("DefaultSlot->Root"));

				// 2. Continuous Two-Handed Katana Guard Hold (layered upper-body over locomotion so you can walk/strafe while guarding!)
				// great_sword_blocking__2_ is the steady 0.97s hold pose (hand_r steady within 0.2cm); great_sword_blocking was the 0.50s raise transition that looped!
				UAnimSequence* GuardSeq = FindRetargetedClip(RetargetedAnims, TEXT("gs_blocking__2_"));
				if (!GuardSeq)
				{
					GuardSeq = FindRetargetedClip(RetargetedAnims, TEXT("gs_idle"));
				}
				if (!GuardSeq)
				{
					GuardSeq = LoadOrNull<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
				}

				FGraphNodeCreator<UAnimGraphNode_SequencePlayer> GuardSeqCreator(*AnimGraph);
				UAnimGraphNode_SequencePlayer* GuardSeqNode = GuardSeqCreator.CreateNode();
				GuardSeqNode->NodePosX = -1320;
				GuardSeqNode->NodePosY = -260;
				GuardSeqCreator.Finalize();
				GuardSeqNode->SetAnimationAsset(GuardSeq);
				GuardSeqNode->Node.SetLoopAnimation(true);

				FGraphNodeCreator<UAnimGraphNode_LayeredBoneBlend> GuardLayerCreator(*AnimGraph);
				UAnimGraphNode_LayeredBoneBlend* GuardLayerNode = GuardLayerCreator.CreateNode();
				GuardLayerNode->NodePosX = -1040;
				GuardLayerNode->NodePosY = -220;
				GuardLayerNode->Node.bMeshSpaceRotationBlend = true;
				GuardLayerNode->Node.LayerSetup.SetNum(1);
				FBranchFilter SpineFilter;
				SpineFilter.BoneName = TEXT("spine_01");
				SpineFilter.BlendDepth = 2;
				GuardLayerNode->Node.LayerSetup[0].BranchFilters.Add(SpineFilter);
				GuardLayerCreator.Finalize();

				TryLink(FindPoseOutputPin(BSNode), GuardLayerNode->FindPin(TEXT("BasePose")), TEXT("BS->GuardLayer.BasePose"));
				TryLink(FindPoseOutputPin(GuardSeqNode), GuardLayerNode->FindPin(TEXT("BlendPoses_0")), TEXT("GuardSeq->GuardLayer.Pose0"));

				FGraphNodeCreator<UAnimGraphNode_BlendListByBool> GuardBlendCreator(*AnimGraph);
				UAnimGraphNode_BlendListByBool* GuardBlend = GuardBlendCreator.CreateNode();
				GuardBlend->NodePosX = -760;
				GuardBlend->NodePosY = -60;
				GuardBlendCreator.Finalize();
				if (UEdGraphPin* BT0 = GuardBlend->FindPin(TEXT("BlendTime_0")))
				{
					BT0->DefaultValue = TEXT("0.06");
				}
				if (UEdGraphPin* BT1 = GuardBlend->FindPin(TEXT("BlendTime_1")))
				{
					BT1->DefaultValue = TEXT("0.10");
				}

				TryLink(SpawnVarGetter(TEXT("bIsGuarding"), -960, 80), GuardBlend->FindPin(TEXT("bActiveValue")), TEXT("bIsGuarding->GuardBlend"));
				TryLink(FindPoseOutputPin(GuardLayerNode), FindPoseInputPin(GuardBlend, 0), TEXT("GuardLayer->GuardBlend.True"));
				TryLink(FindPoseOutputPin(BSNode), FindPoseInputPin(GuardBlend, 1), TEXT("BS->GuardBlend.False"));

				// 3. Airborne Fall Pose
				UAnimSequence* FallSeq = LoadOrNull<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop.MM_Fall_Loop"));
				if (!FallSeq)
				{
					FallSeq = FindRetargetedClip(RetargetedAnims, TEXT("gs_jump__2_"));
				}

				FGraphNodeCreator<UAnimGraphNode_SequencePlayer> FallSeqCreator(*AnimGraph);
				UAnimGraphNode_SequencePlayer* FallSeqNode = FallSeqCreator.CreateNode();
				FallSeqNode->NodePosX = -760;
				FallSeqNode->NodePosY = -280;
				FallSeqCreator.Finalize();
				FallSeqNode->SetAnimationAsset(FallSeq);
				FallSeqNode->Node.SetLoopAnimation(true);

				FGraphNodeCreator<UAnimGraphNode_BlendListByBool> AirBlendCreator(*AnimGraph);
				UAnimGraphNode_BlendListByBool* AirBlend = AirBlendCreator.CreateNode();
				AirBlend->NodePosX = -460;
				AirBlend->NodePosY = -80;
				AirBlendCreator.Finalize();

				TryLink(SpawnVarGetter(TEXT("bIsAirborne"), -660, 120), AirBlend->FindPin(TEXT("bActiveValue")), TEXT("bIsAirborne->AirBlend"));
				TryLink(FindPoseOutputPin(FallSeqNode), FindPoseInputPin(AirBlend, 0), TEXT("FallSeq->AirBlend.True"));
				TryLink(FindPoseOutputPin(GuardBlend), FindPoseInputPin(AirBlend, 1), TEXT("GuardBlend->AirBlend.False"));

				// 4. Death Pose (non-looping, holds corpse on ground after DeathMontage ends)
				UAnimSequence* DeathSeq = FindRetargetedClip(RetargetedAnims, TEXT("gs_death"));
				if (!DeathSeq)
				{
					DeathSeq = FindRetargetedClip(RetargetedAnims, TEXT("ss_death"));
				}
				if (!DeathSeq)
				{
					DeathSeq = LoadOrNull<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01"));
				}

				FGraphNodeCreator<UAnimGraphNode_SequencePlayer> DeathSeqCreator(*AnimGraph);
				UAnimGraphNode_SequencePlayer* DeathSeqNode = DeathSeqCreator.CreateNode();
				DeathSeqNode->NodePosX = -460;
				DeathSeqNode->NodePosY = -320;
				DeathSeqCreator.Finalize();
				DeathSeqNode->SetAnimationAsset(DeathSeq);
				DeathSeqNode->Node.SetLoopAnimation(false);
				if (UEdGraphPin* LoopPin = DeathSeqNode->FindPin(TEXT("bLoopAnimation")))
				{
					LoopPin->DefaultValue = TEXT("false");
				}

				FGraphNodeCreator<UAnimGraphNode_BlendListByBool> DeathBlendCreator(*AnimGraph);
				UAnimGraphNode_BlendListByBool* DeathBlend = DeathBlendCreator.CreateNode();
				DeathBlend->NodePosX = -200;
				DeathBlend->NodePosY = -120;
				DeathBlendCreator.Finalize();

				TryLink(SpawnVarGetter(TEXT("bIsDead"), -380, 140), DeathBlend->FindPin(TEXT("bActiveValue")), TEXT("bIsDead->DeathBlend"));
				TryLink(FindPoseOutputPin(DeathSeqNode), FindPoseInputPin(DeathBlend, 0), TEXT("DeathSeq->DeathBlend.True"));
				TryLink(FindPoseOutputPin(AirBlend), FindPoseInputPin(DeathBlend, 1), TEXT("AirBlend->DeathBlend.False"));

				// 5. Rewire DeathBlend -> DefaultSlot -> Inertialization -> Root (silky momentum-preserving blends!)
				if (UEdGraphPin* SlotSrc = FindPoseInputPin(SlotNode, 0))
				{
					SlotSrc->BreakAllPinLinks();
				}
				TryLink(FindPoseOutputPin(DeathBlend), FindPoseInputPin(SlotNode, 0), TEXT("DeathBlend->DefaultSlot"));

				FGraphNodeCreator<UAnimGraphNode_Inertialization> InertialCreator(*AnimGraph);
				UAnimGraphNode_Inertialization* InertialNode = InertialCreator.CreateNode();
				InertialNode->NodePosX = 240;
				InertialNode->NodePosY = -80;
				InertialCreator.Finalize();
				if (UEdGraphPin* RootSrc = FindPoseInputPin(RootNode, 0))
				{
					RootSrc->BreakAllPinLinks();
				}
				TryLink(FindPoseOutputPin(SlotNode), FindPoseInputPin(InertialNode, 0), TEXT("DefaultSlot->Inertialization"));
				TryLink(FindPoseOutputPin(InertialNode), FindPoseInputPin(RootNode, 0), TEXT("Inertialization->Root"));
			}
		}

		FBlueprintEditorUtils::MarkBlueprintAsModified(NewABP);
		FKismetEditorUtilities::CompileBlueprint(NewABP);
		FAssetRegistryModule::AssetCreated(NewABP);
		SavePackageAsset(NewABP);
		return NewABP;
	}

	UTexture2D* ImportTexturePng(const FString& FilePath, const FString& DestName, bool bIsNormal, bool bIsLinearMask)
	{
		if (!FPaths::FileExists(FilePath))
		{
			return nullptr;
		}
		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->bReplaceExisting = true;
		ImportData->DestinationPath = TEXT("/Game/Ashbound/Textures");
		ImportData->Filenames.Add(FilePath);
		TArray<UObject*> Imported = FAssetToolsModule::GetModule().Get().ImportAssetsAutomated(ImportData);
		UTexture2D* Tex = nullptr;
		for (UObject* Obj : Imported)
		{
			if (UTexture2D* T = Cast<UTexture2D>(Obj))
			{
				Tex = T;
				break;
			}
		}
		if (!Tex)
		{
			Tex = LoadOrNull<UTexture2D>(FString::Printf(TEXT("/Game/Ashbound/Textures/%s.%s"), *DestName, *DestName));
		}
		if (Tex)
		{
			if (bIsNormal)
			{
				Tex->CompressionSettings = TC_Normalmap;
				Tex->SRGB = false;
			}
			else if (bIsLinearMask)
			{
				Tex->CompressionSettings = TC_Grayscale;
				Tex->SRGB = false;
			}
			Tex->UpdateResource();
			SavePackageAsset(Tex);
		}
		return Tex;
	}

	UMaterial* CreateCh24HumanMaterial(const FString& MatName, UTexture2D* DiffTex, UTexture2D* NormTex, UTexture2D* RoughTex, const FLinearColor& ClothTint)
	{
		const FString PkgPath = TEXT("/Game/Ashbound/Materials") / MatName;
		UMaterial* Mat = LoadOrNull<UMaterial>(PkgPath + TEXT(".") + MatName);
		if (!Mat)
		{
			UPackage* Pkg = PreparePackage(PkgPath);
			Mat = NewObject<UMaterial>(Pkg, FName(*MatName), RF_Public | RF_Standalone);
		}
		if (!Mat || !DiffTex)
		{
			return Mat;
		}
		UMaterialEditorOnlyData* EO = Mat->GetEditorOnlyData();
		EO->ExpressionCollection.Expressions.Empty();
		Mat->bUsedWithSkeletalMesh = true;

		auto* DiffSample = NewObject<UMaterialExpressionTextureSample>(Mat);
		DiffSample->Texture = DiffTex;
		DiffSample->SamplerType = SAMPLERTYPE_Color;
		EO->ExpressionCollection.Expressions.Add(DiffSample);

		auto* TintExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		TintExpr->Constant = ClothTint;
		EO->ExpressionCollection.Expressions.Add(TintExpr);

		auto* MulExpr = NewObject<UMaterialExpressionMultiply>(Mat);
		MulExpr->A.Connect(0, DiffSample);
		MulExpr->B.Connect(0, TintExpr);
		EO->ExpressionCollection.Expressions.Add(MulExpr);
		EO->BaseColor.Connect(0, MulExpr);

		if (NormTex)
		{
			auto* NormSample = NewObject<UMaterialExpressionTextureSample>(Mat);
			NormSample->Texture = NormTex;
			NormSample->SamplerType = SAMPLERTYPE_Normal;
			EO->ExpressionCollection.Expressions.Add(NormSample);
			EO->Normal.Connect(0, NormSample);
		}
		if (RoughTex)
		{
			auto* RoughSample = NewObject<UMaterialExpressionTextureSample>(Mat);
			RoughSample->Texture = RoughTex;
			RoughSample->SamplerType = SAMPLERTYPE_LinearGrayscale;
			EO->ExpressionCollection.Expressions.Add(RoughSample);
			EO->Roughness.Connect(1, RoughSample);
		}
		else
		{
			auto* RC = NewObject<UMaterialExpressionConstant>(Mat);
			RC->R = 0.72f;
			EO->ExpressionCollection.Expressions.Add(RC);
			EO->Roughness.Connect(0, RC);
		}

		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		FAssetRegistryModule::AssetCreated(Mat);
		SavePackageAsset(Mat);
		return Mat;
	}

	UAnimBlueprint* CreateCh24RetargetAnimBP(USkeletalMesh* Ch24Mesh)
	{
		if (!Ch24Mesh)
		{
			return nullptr;
		}
		USkeleton* Ch24Skel = Ch24Mesh->GetSkeleton();
		UIKRigDefinition* MannyRig = LoadOrNull<UIKRigDefinition>(TEXT("/Game/Ashbound/Mixamo/IK_Manny.IK_Manny"));
		UIKRigDefinition* Ch24Rig = LoadOrNull<UIKRigDefinition>(TEXT("/Game/Ashbound/Mixamo/IK_MixamoGS.IK_MixamoGS"));
		if (!Ch24Skel || !MannyRig || !Ch24Rig)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("Missing Ch24Skeleton/IK_Manny/IK_MixamoGS for live human retarget BP."));
			return nullptr;
		}

		const FString RtgName = TEXT("RTG_Manny_ToMixamoGS");
		const FString RtgPkgPath = TEXT("/Game/Ashbound/Mixamo") / RtgName;
		UPackage* RtgPkg = PreparePackage(RtgPkgPath);
		UIKRetargeter* Retargeter = FindObject<UIKRetargeter>(RtgPkg, *RtgName);
		if (!Retargeter)
		{
			Retargeter = NewObject<UIKRetargeter>(RtgPkg, FName(*RtgName), RF_Public | RF_Standalone);
		}
		if (UIKRetargeterController* RtgCtrl = UIKRetargeterController::GetController(Retargeter))
		{
			RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Source, MannyRig);
			RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Target, Ch24Rig);
			RtgCtrl->RemoveAllOps();
			RtgCtrl->AddDefaultOps();
			RtgCtrl->AutoMapChains(EAutoMapChainType::Fuzzy, true);
			RtgCtrl->AutoAlignAllBones(ERetargetSourceOrTarget::Target, ERetargetAutoAlignMethod::ChainToChain);
			FAssetRegistryModule::AssetCreated(Retargeter);
			SavePackageAsset(Retargeter);
		}

		const FString DestPath = TEXT("/Game/Ashbound/Animations/ABP_Ch24_Retarget");
		UAnimBlueprint* RetargetABP = LoadOrNull<UAnimBlueprint>(DestPath + TEXT(".ABP_Ch24_Retarget"));
		if (!RetargetABP)
		{
			UPackage* Pkg = PreparePackage(DestPath);
			UAnimBlueprintFactory* Factory = NewObject<UAnimBlueprintFactory>();
			Factory->ParentClass = UAnimInstance::StaticClass();
			Factory->TargetSkeleton = Ch24Skel;
			Factory->PreviewSkeletalMesh = Ch24Mesh;
			RetargetABP = Cast<UAnimBlueprint>(Factory->FactoryCreateNew(UAnimBlueprint::StaticClass(), Pkg, TEXT("ABP_Ch24_Retarget"), RF_Public | RF_Standalone, nullptr, GWarn));
		}
		if (!RetargetABP)
		{
			return nullptr;
		}
		RetargetABP->TargetSkeleton = Ch24Skel;

		UEdGraph* AnimGraph = nullptr;
		for (UEdGraph* G : RetargetABP->FunctionGraphs)
		{
			if (G && G->GetFName() == TEXT("AnimGraph"))
			{
				AnimGraph = G;
				break;
			}
		}
		if (AnimGraph)
		{
			UAnimGraphNode_Root* RootNode = nullptr;
			for (UEdGraphNode* N : AnimGraph->Nodes)
			{
				if (UAnimGraphNode_Root* R = Cast<UAnimGraphNode_Root>(N))
				{
					RootNode = R;
					break;
				}
			}
			if (RootNode)
			{
				TArray<UEdGraphNode*> ToRemove;
				for (UEdGraphNode* N : AnimGraph->Nodes)
				{
					if (N && N != RootNode) ToRemove.Add(N);
				}
				for (UEdGraphNode* N : ToRemove)
				{
					N->BreakAllNodeLinks();
					AnimGraph->RemoveNode(N);
				}

				FGraphNodeCreator<UAnimGraphNode_RetargetPoseFromMesh> RetargetCreator(*AnimGraph);
				UAnimGraphNode_RetargetPoseFromMesh* RetargetNode = RetargetCreator.CreateNode();
				RetargetNode->NodePosX = -260;
				RetargetNode->NodePosY = -60;
				if (FStructProperty* NodeProp = FindFProperty<FStructProperty>(RetargetNode->GetClass(), TEXT("Node")))
				{
					void* NodePtr = NodeProp->ContainerPtrToValuePtr<void>(RetargetNode);
					if (FObjectPropertyBase* RtgProp = FindFProperty<FObjectPropertyBase>(NodeProp->Struct, TEXT("IKRetargeterAsset")))
					{
						RtgProp->SetObjectPropertyValue_InContainer(NodePtr, Retargeter);
					}
					if (FBoolProperty* WarnProp = FindFProperty<FBoolProperty>(NodeProp->Struct, TEXT("bSuppressWarnings")))
					{
						WarnProp->SetPropertyValue_InContainer(NodePtr, true);
					}
					if (FEnumProperty* ModeProp = FindFProperty<FEnumProperty>(NodeProp->Struct, TEXT("RetargetFrom")))
					{
						ModeProp->GetUnderlyingProperty()->SetIntPropertyValue(ModeProp->ContainerPtrToValuePtr<void>(NodePtr), static_cast<int64>(ERetargetSourceMode::ParentSkeletalMeshComponent));
					}
				}
				RetargetCreator.Finalize();

				if (UEdGraphPin* RootIn = RootNode->FindPin(TEXT("Result")))
				{
					RootIn->BreakAllPinLinks();
					if (UEdGraphPin* RtgOut = RetargetNode->FindPin(TEXT("Pose")))
					{
						RetargetNode->GetSchema()->TryCreateConnection(RtgOut, RootIn);
					}
				}
			}
		}

		FBlueprintEditorUtils::MarkBlueprintAsModified(RetargetABP);
		FKismetEditorUtilities::CompileBlueprint(RetargetABP);
		FAssetRegistryModule::AssetCreated(RetargetABP);
		SavePackageAsset(RetargetABP);
		return RetargetABP;
	}

	UAnimBlueprint* CreateParagonAnimBlueprint(
		const FString& DestFolder,
		const FString& AssetName,
		USkeleton* TargetSkeleton,
		USkeletalMesh* TargetMesh,
		UBlendSpace* LocomotionBS,
		UAnimSequence* FallSeq,
		UAnimSequence* DeathSeq)
	{
		if (!TargetSkeleton || !LocomotionBS)
		{
			return nullptr;
		}
		const FString DestPath = DestFolder / AssetName;
		UAnimBlueprint* NewABP = LoadOrNull<UAnimBlueprint>(DestPath + TEXT(".") + AssetName);
		if (NewABP && (NewABP->TargetSkeleton != TargetSkeleton || NewABP->ParentClass != UAshboundAnimInstance::StaticClass()))
		{
			if (UPackage* OldPkg = NewABP->GetOutermost())
			{
				TArray<UObject*> PkgObjects;
				GetObjectsWithPackage(OldPkg, PkgObjects, false);
				for (UObject* Obj : PkgObjects)
				{
					if (Obj)
					{
						Obj->ClearFlags(RF_Public | RF_Standalone);
						Obj->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
					}
				}
				ResetLoaders(OldPkg);
			}
			FString OldFilename;
			if (FPackageName::TryConvertLongPackageNameToFilename(DestPath, OldFilename, FPackageName::GetAssetPackageExtension()))
			{
				IFileManager::Get().Delete(*OldFilename, false, true);
			}
			NewABP = nullptr;
		}
		if (!NewABP)
		{
			UPackage* Pkg = PreparePackage(DestPath);
			UAnimBlueprintFactory* Factory = NewObject<UAnimBlueprintFactory>();
			Factory->BlueprintType = BPTYPE_Normal;
			Factory->ParentClass = UAshboundAnimInstance::StaticClass();
			Factory->TargetSkeleton = TargetSkeleton;
			Factory->PreviewSkeletalMesh = TargetMesh;
			NewABP = Cast<UAnimBlueprint>(Factory->FactoryCreateNew(UAnimBlueprint::StaticClass(), Pkg, FName(*AssetName), RF_Public | RF_Standalone, nullptr, GWarn));
		}
		if (!NewABP)
		{
			return nullptr;
		}
		NewABP->TargetSkeleton = TargetSkeleton;
		if (TargetMesh)
		{
			NewABP->SetPreviewMesh(TargetMesh);
		}
		NewABP->ParentClass = UAshboundAnimInstance::StaticClass();
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(NewABP);
		FKismetEditorUtilities::CompileBlueprint(NewABP);

		UEdGraph* AnimGraph = nullptr;
		for (UEdGraph* Graph : NewABP->FunctionGraphs)
		{
			if (Graph && Graph->IsA<UAnimationGraph>())
			{
				AnimGraph = Graph;
				break;
			}
		}
		if (AnimGraph)
		{
			if (UAnimGraphNode_Root* RootNode = FBlueprintEditorUtils::GetAnimGraphRoot(AnimGraph))
			{
				TArray<UEdGraphNode*> ToRemove;
				for (UEdGraphNode* Node : AnimGraph->Nodes)
				{
					if (Node && Node != RootNode)
					{
						ToRemove.Add(Node);
					}
				}
				for (UEdGraphNode* Node : ToRemove)
				{
					AnimGraph->RemoveNode(Node);
				}

				auto FindPoseOutputPin = [](UEdGraphNode* Node) -> UEdGraphPin*
				{
					for (UEdGraphPin* Pin : Node->Pins)
					{
						if (Pin && Pin->Direction == EGPD_Output) return Pin;
					}
					return nullptr;
				};
				auto FindPoseInputPin = [](UEdGraphNode* Node, int32 TargetIdx) -> UEdGraphPin*
				{
					int32 Seen = 0;
					for (UEdGraphPin* Pin : Node->Pins)
					{
						if (Pin && Pin->Direction == EGPD_Input && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Struct)
						{
							if (Seen == TargetIdx) return Pin;
							++Seen;
						}
					}
					return nullptr;
				};
				const UEdGraphSchema* GraphSchema = AnimGraph->GetSchema();
				auto TryLink = [&](UEdGraphPin* OutPin, UEdGraphPin* InPin, const TCHAR* Desc)
				{
					if (!OutPin || !InPin)
					{
						UE_LOG(LogAshboundSetup, Warning, TEXT("[%s] Missing pin wiring %s"), *AssetName, Desc);
						return;
					}
					if (!GraphSchema->TryCreateConnection(OutPin, InPin))
					{
						OutPin->MakeLinkTo(InPin);
					}
				};
				auto SpawnVarGetter = [&](FName VarName, int32 X, int32 Y) -> UEdGraphPin*
				{
					FProperty* Prop = UAshboundAnimInstance::StaticClass()->FindPropertyByName(VarName);
					if (!Prop) return nullptr;
					UBlueprintVariableNodeSpawner* Spawner = UBlueprintVariableNodeSpawner::CreateFromMemberOrParam(
						UK2Node_VariableGet::StaticClass(), Prop, nullptr, UAshboundAnimInstance::StaticClass());
					if (!Spawner) return nullptr;
					if (UK2Node_VariableGet* Getter = Cast<UK2Node_VariableGet>(Spawner->Invoke(AnimGraph, IBlueprintNodeBinder::FBindingSet(), FVector2D(X, Y))))
					{
						return Getter->GetValuePin();
					}
					return nullptr;
				};

				// Locomotion BlendSpace
				FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> BSCreator(*AnimGraph);
				UAnimGraphNode_BlendSpacePlayer* BSNode = BSCreator.CreateNode();
				BSNode->NodePosX = -920;
				BSNode->NodePosY = 0;
				BSCreator.Finalize();
				BSNode->SetAnimationAsset(LocomotionBS);
				TryLink(SpawnVarGetter(TEXT("MovementDirection"), -1180, 40), BSNode->FindPin(TEXT("X")), TEXT("Dir->BS.X"));
				TryLink(SpawnVarGetter(TEXT("GroundSpeed"), -1180, 120), BSNode->FindPin(TEXT("Y")), TEXT("Speed->BS.Y"));

				// Airborne Fall blend
				UEdGraphNode* CurPoseNode = BSNode;
				if (FallSeq)
				{
					FGraphNodeCreator<UAnimGraphNode_SequencePlayer> FallCreator(*AnimGraph);
					UAnimGraphNode_SequencePlayer* FallNode = FallCreator.CreateNode();
					FallNode->NodePosX = -760;
					FallNode->NodePosY = -260;
					FallCreator.Finalize();
					FallNode->SetAnimationAsset(FallSeq);
					FallNode->Node.SetLoopAnimation(true);

					FGraphNodeCreator<UAnimGraphNode_BlendListByBool> AirCreator(*AnimGraph);
					UAnimGraphNode_BlendListByBool* AirBlend = AirCreator.CreateNode();
					AirBlend->NodePosX = -480;
					AirBlend->NodePosY = -40;
					AirCreator.Finalize();
					TryLink(SpawnVarGetter(TEXT("bIsAirborne"), -680, 100), AirBlend->FindPin(TEXT("bActiveValue")), TEXT("Air->Blend"));
					TryLink(FindPoseOutputPin(FallNode), FindPoseInputPin(AirBlend, 0), TEXT("Fall->Air.True"));
					TryLink(FindPoseOutputPin(CurPoseNode), FindPoseInputPin(AirBlend, 1), TEXT("Loco->Air.False"));
					CurPoseNode = AirBlend;
				}

				// Non-looping Death hold blend
				if (DeathSeq)
				{
					FGraphNodeCreator<UAnimGraphNode_SequencePlayer> DeathCreator(*AnimGraph);
					UAnimGraphNode_SequencePlayer* DeathNode = DeathCreator.CreateNode();
					DeathNode->NodePosX = -480;
					DeathNode->NodePosY = -300;
					DeathCreator.Finalize();
					DeathNode->SetAnimationAsset(DeathSeq);
					DeathNode->Node.SetLoopAnimation(false);
					if (UEdGraphPin* LoopPin = DeathNode->FindPin(TEXT("bLoopAnimation")))
					{
						LoopPin->DefaultValue = TEXT("false");
					}

					FGraphNodeCreator<UAnimGraphNode_BlendListByBool> DeathBlendCreator(*AnimGraph);
					UAnimGraphNode_BlendListByBool* DeathBlend = DeathBlendCreator.CreateNode();
					DeathBlend->NodePosX = -220;
					DeathBlend->NodePosY = -80;
					DeathBlendCreator.Finalize();
					TryLink(SpawnVarGetter(TEXT("bIsDead"), -400, 120), DeathBlend->FindPin(TEXT("bActiveValue")), TEXT("Dead->Blend"));
					TryLink(FindPoseOutputPin(DeathNode), FindPoseInputPin(DeathBlend, 0), TEXT("Death->Blend.True"));
					TryLink(FindPoseOutputPin(CurPoseNode), FindPoseInputPin(DeathBlend, 1), TEXT("Prev->Blend.False"));
					CurPoseNode = DeathBlend;
				}

				// DefaultSlot -> Inertialization -> Root
				FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*AnimGraph);
				UAnimGraphNode_Slot* SlotNode = SlotCreator.CreateNode();
				SlotNode->NodePosX = 40;
				SlotNode->NodePosY = -80;
				SlotNode->Node.SlotName = TEXT("DefaultSlot");
				SlotNode->Node.bAlwaysUpdateSourcePose = true;
				SlotCreator.Finalize();
				TryLink(FindPoseOutputPin(CurPoseNode), FindPoseInputPin(SlotNode, 0), TEXT("Pose->Slot"));

				FGraphNodeCreator<UAnimGraphNode_Inertialization> InertialCreator(*AnimGraph);
				UAnimGraphNode_Inertialization* InertialNode = InertialCreator.CreateNode();
				InertialNode->NodePosX = 260;
				InertialNode->NodePosY = -80;
				InertialCreator.Finalize();
				if (UEdGraphPin* RootSrc = FindPoseInputPin(RootNode, 0))
				{
					RootSrc->BreakAllPinLinks();
				}
				TryLink(FindPoseOutputPin(SlotNode), FindPoseInputPin(InertialNode, 0), TEXT("Slot->Inertial"));
				TryLink(FindPoseOutputPin(InertialNode), FindPoseInputPin(RootNode, 0), TEXT("Inertial->Root"));
			}
		}

		FBlueprintEditorUtils::MarkBlueprintAsModified(NewABP);
		FKismetEditorUtilities::CompileBlueprint(NewABP);
		FAssetRegistryModule::AssetCreated(NewABP);
		SavePackageAsset(NewABP);
		UE_LOG(LogAshboundSetup, Log, TEXT("Configured Paragon AnimBP %s (Target=%s)"), *AssetName, *GetNameSafe(TargetSkeleton));
		return NewABP;
	}

	UBlendSpace* CreateParagonLocomotionBlendSpace(
		const FString& DestFolder,
		const FString& AssetName,
		USkeleton* TargetSkeleton,
		USkeletalMesh* TargetMesh,
		UAnimSequence* IdleSeq,
		UAnimSequence* JogFwd,
		UAnimSequence* JogBwd,
		UAnimSequence* JogLeft,
		UAnimSequence* JogRight,
		UAnimSequence* RunFwd,
		UAnimSequence* RunBwd,
		UAnimSequence* RunLeft,
		UAnimSequence* RunRight)
	{
		if (!TargetSkeleton || !IdleSeq)
		{
			return nullptr;
		}
		const FString BSPkgPath = DestFolder / AssetName;
		UBlendSpace* BlendSpace = LoadOrNull<UBlendSpace>(BSPkgPath + TEXT(".") + AssetName);
		if (BlendSpace && BlendSpace->GetSkeleton() != TargetSkeleton)
		{
			if (UPackage* OldPkg = BlendSpace->GetOutermost())
			{
				TArray<UObject*> PkgObjects;
				GetObjectsWithPackage(OldPkg, PkgObjects, false);
				for (UObject* Obj : PkgObjects)
				{
					if (Obj)
					{
						Obj->ClearFlags(RF_Public | RF_Standalone);
						Obj->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
					}
				}
				ResetLoaders(OldPkg);
			}
			FString OldFilename;
			if (FPackageName::TryConvertLongPackageNameToFilename(BSPkgPath, OldFilename, FPackageName::GetAssetPackageExtension()))
			{
				IFileManager::Get().Delete(*OldFilename, false, true);
			}
			BlendSpace = nullptr;
		}
		if (!BlendSpace)
		{
			UPackage* Pkg = PreparePackage(BSPkgPath);
			UBlendSpaceFactoryNew* Factory = NewObject<UBlendSpaceFactoryNew>();
			Factory->TargetSkeleton = TargetSkeleton;
			Factory->PreviewSkeletalMesh = TargetMesh;
			BlendSpace = Cast<UBlendSpace>(Factory->FactoryCreateNew(UBlendSpace::StaticClass(), Pkg, FName(*AssetName), RF_Public | RF_Standalone, nullptr, GWarn));
		}
		if (!BlendSpace)
		{
			return nullptr;
		}
		if (UBlendSpaceController* BSCtrl = UBlendSpaceController::Get(BlendSpace))
		{
			BSCtrl->OpenBracket(FText::FromString(TEXT("Configure Paragon Locomotion BlendSpace")), false);
			BSCtrl->ClearSamples(false);

			FBlendParameter DirParam;
			DirParam.DisplayName = TEXT("Direction");
			DirParam.Min = -180.0f;
			DirParam.Max = 180.0f;
			DirParam.GridNum = 8;
			DirParam.bWrapInput = true;

			FBlendParameter SpeedParam;
			SpeedParam.DisplayName = TEXT("Speed");
			SpeedParam.Min = 0.0f;
			SpeedParam.Max = 760.0f;
			SpeedParam.GridNum = 4;
			SpeedParam.bWrapInput = false;

			BSCtrl->SetAxisParameter(0, DirParam, false);
			BSCtrl->SetAxisParameter(1, SpeedParam, false);

			auto SafeAdd = [&](UAnimSequence* Seq, float Dir, float Speed)
			{
				if (Seq && Seq->GetSkeleton() == TargetSkeleton)
				{
					BSCtrl->AddAnimationSample(Seq, FVector(Dir, Speed, 0.0f), false);
				}
			};
			// Idle row
			SafeAdd(IdleSeq, -180.0f, 0.0f);
			SafeAdd(IdleSeq, -90.0f, 0.0f);
			SafeAdd(IdleSeq, 0.0f, 0.0f);
			SafeAdd(IdleSeq, 90.0f, 0.0f);
			SafeAdd(IdleSeq, 180.0f, 0.0f);
			// Combat jog row (420)
			SafeAdd(JogBwd ? JogBwd : JogFwd, -180.0f, 420.0f);
			SafeAdd(JogLeft ? JogLeft : JogFwd, -90.0f, 420.0f);
			SafeAdd(JogFwd ? JogFwd : IdleSeq, 0.0f, 420.0f);
			SafeAdd(JogRight ? JogRight : JogFwd, 90.0f, 420.0f);
			SafeAdd(JogBwd ? JogBwd : JogFwd, 180.0f, 420.0f);
			// Sprint / TravelMode row (740)
			SafeAdd(RunBwd ? RunBwd : (JogBwd ? JogBwd : RunFwd), -180.0f, 740.0f);
			SafeAdd(RunLeft ? RunLeft : (JogLeft ? JogLeft : RunFwd), -90.0f, 740.0f);
			SafeAdd(RunFwd ? RunFwd : JogFwd, 0.0f, 740.0f);
			SafeAdd(RunRight ? RunRight : (JogRight ? JogRight : RunFwd), 90.0f, 740.0f);
			SafeAdd(RunBwd ? RunBwd : (JogBwd ? JogBwd : RunFwd), 180.0f, 740.0f);

			BSCtrl->CloseBracket(false);
		}
		BlendSpace->ValidateSampleData();
		BlendSpace->ResampleData();
		BlendSpace->PostEditChange();
		FAssetRegistryModule::AssetCreated(BlendSpace);
		SavePackageAsset(BlendSpace);
		return BlendSpace;
	}

	UAnimMontage* BuildMontageFromDirectSequence(
		const FString& DestFolder,
		const FMontageBuildSpec& Spec,
		USkeleton* TargetSkeleton,
		USkeletalMesh* TargetMesh,
		UAnimSequence* SrcSeq)
	{
		if (!TargetSkeleton || !SrcSeq || SrcSeq->GetSkeleton() != TargetSkeleton)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("Missing or mismatched skeleton for %s (Target=%s, Src=%s)"),
				*Spec.MontageName, *GetNameSafe(TargetSkeleton), SrcSeq ? *GetNameSafe(SrcSeq->GetSkeleton()) : TEXT("null"));
			return nullptr;
		}
		const FString PkgPath = DestFolder / Spec.MontageName;
		if (UAnimMontage* OldMontage = LoadOrNull<UAnimMontage>(PkgPath + TEXT(".") + Spec.MontageName))
		{
			if (UPackage* OldPkg = OldMontage->GetOutermost())
			{
				TArray<UObject*> PkgObjects;
				GetObjectsWithPackage(OldPkg, PkgObjects, false);
				for (UObject* Obj : PkgObjects)
				{
					if (Obj)
					{
						Obj->ClearFlags(RF_Public | RF_Standalone);
						Obj->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
					}
				}
				ResetLoaders(OldPkg);
			}
			FString OldFilename;
			if (FPackageName::TryConvertLongPackageNameToFilename(PkgPath, OldFilename, FPackageName::GetAssetPackageExtension()))
			{
				IFileManager::Get().Delete(*OldFilename, false, true);
			}
		}
		UPackage* Pkg = PreparePackage(PkgPath);
		UAnimMontageFactory* Factory = NewObject<UAnimMontageFactory>();
		Factory->TargetSkeleton = TargetSkeleton;
		Factory->SourceAnimation = SrcSeq;
		Factory->PreviewSkeletalMesh = TargetMesh;

		UAnimMontage* Montage = Cast<UAnimMontage>(Factory->FactoryCreateNew(UAnimMontage::StaticClass(), Pkg, FName(*Spec.MontageName), RF_Public | RF_Standalone, nullptr, GWarn));
		if (!Montage)
		{
			return nullptr;
		}
		UAnimMontageFactory::EnsureStartingSection(Montage);
		if (Montage->CompositeSections.Num() > 0 && !Spec.SectionName.IsNone())
		{
			Montage->CompositeSections[0].SectionName = Spec.SectionName;
		}
		if (Montage->SlotAnimTracks.Num() > 0)
		{
			Montage->SlotAnimTracks[0].SlotName = TEXT("DefaultSlot");
		}
		Montage->RateScale = Spec.bAddWeaponTrace ? 1.0f : Spec.PlayRate;
		Montage->BlendIn.SetBlendTime(0.08f);
		Montage->BlendIn.SetBlendOption(EAlphaBlendOption::Cubic);
		Montage->BlendOut.SetBlendTime(0.16f);
		Montage->BlendOut.SetBlendOption(EAlphaBlendOption::Cubic);
		Montage->bEnableAutoBlendOut = true;

		const float AnimLen = FMath::Max(0.35f, Montage->GetPlayLength());
		const float MaxNotifyTime = FMath::Max(0.02f, AnimLen - 0.05f);
		auto AddNotifyState = [&](UAnimNotifyState* StateObj, float StartTime, float Duration)
		{
			const float ClampedStart = FMath::Clamp(StartTime, 0.01f, MaxNotifyTime);
			FAnimNotifyEvent& Ev = Montage->Notifies.AddDefaulted_GetRef();
			Ev.NotifyName = FName(*StateObj->GetClass()->GetName());
			Ev.Link(Montage, ClampedStart);
			Ev.SetTime(ClampedStart);
			Ev.SetDuration(FMath::Clamp(Duration, 0.04f, FMath::Max(0.05f, AnimLen - ClampedStart)));
			Ev.NotifyStateClass = StateObj;
		};
		auto AddNotifyInstant = [&](UAnimNotify* NotifyObj, float Time)
		{
			const float ClampedTime = FMath::Clamp(Time, 0.01f, FMath::Max(0.02f, AnimLen - 0.02f));
			FAnimNotifyEvent& Ev = Montage->Notifies.AddDefaulted_GetRef();
			Ev.NotifyName = FName(*NotifyObj->GetClass()->GetName());
			Ev.Link(Montage, ClampedTime);
			Ev.SetTime(ClampedTime);
			Ev.Notify = NotifyObj;
		};

		if (Spec.bAddWeaponTrace)
		{
			UANS_AttackTracking* Tracking = NewObject<UANS_AttackTracking>(Montage);
			Tracking->TurnSpeedDegPerSec = 540.0f;
			AddNotifyState(Tracking, 0.01f, FMath::Max(0.08f, Spec.TrackingWindowSec));

			UAN_AttackCommit* Commit = NewObject<UAN_AttackCommit>(Montage);
			Commit->PerilousType = Spec.PerilousType;
			AddNotifyInstant(Commit, FMath::Max(0.02f, Spec.CommitSec));

			UANS_WeaponTrace* Trace = NewObject<UANS_WeaponTrace>(Montage);
			Trace->AttackId = Spec.AttackId;
			const float TraceStart = FMath::Max(0.03f, Spec.StartupSec - 0.04f);
			AddNotifyState(Trace, TraceStart, FMath::Clamp(0.28f, 0.16f, FMath::Max(0.16f, AnimLen - TraceStart - 0.04f)));
		}
		if (Spec.bAddComboCancel)
		{
			UANS_ComboCancelWindow* ComboCancel = NewObject<UANS_ComboCancelWindow>(Montage);
			const float CancelStart = FMath::Clamp(Spec.StartupSec + 0.14f, 0.22f, AnimLen * 0.72f);
			AddNotifyState(ComboCancel, CancelStart, FMath::Max(0.18f, AnimLen - CancelStart - 0.03f));
		}
		if (Spec.bAddDodgeIFrames)
		{
			UANS_IFrameWindow* IFrames = NewObject<UANS_IFrameWindow>(Montage);
			IFrames->bEnableMikiriWindow = false;
			// Exact Elden Ring medium-load roll i-frames: ~0.433s (13 frames @ 30 FPS / 26 @ 60 FPS), scaled to unscaled sequence time.
			const float SafeRate = FMath::Max(0.1f, Spec.PlayRate);
			AddNotifyState(IFrames, 0.005f, FMath::Min(0.433f * SafeRate, AnimLen * 0.75f));
		}
		if (Spec.bAddDeathblowCollapse)
		{
			UAN_DeathblowCollapse* Collapse = NewObject<UAN_DeathblowCollapse>(Montage);
			AddNotifyInstant(Collapse, AnimLen * 0.45f);
		}
		Montage->SortNotifies();
		Montage->PostEditChange();
		FAssetRegistryModule::AssetCreated(Montage);
		SavePackageAsset(Montage);
		return Montage;
	}

	bool TrimAnimSequenceInPlace(UAnimSequence* Seq, float StartSec, float EndSec, const UAnimSequence* PelvisMotionSrc = nullptr)
	{
		if (!Seq || EndSec <= StartSec + 0.1f)
		{
			return false;
		}
		const IAnimationDataModel* Model = Seq->GetDataModel();
		if (!Model)
		{
			return false;
		}
		const float OrigLen = Seq->GetPlayLength();
		const float TargetLen = EndSec - StartSec;
		if (FMath::IsNearlyEqual(OrigLen, TargetLen, 0.08f))
		{
			return true;
		}
		if (OrigLen < TargetLen)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("Sequence %s (%.3fs) shorter than trim window (%.3fs)"), *Seq->GetName(), OrigLen, TargetLen);
			return false;
		}
		const int32 TotalFrames = Model->GetNumberOfKeys();
		if (TotalFrames < 4)
		{
			return false;
		}
		const double ModelRate = Model->GetFrameRate().AsDecimal();
		const double FrameRate = (ModelRate > 1.0) ? ModelRate : ((OrigLen > 0.01f) ? (static_cast<double>(TotalFrames - 1) / static_cast<double>(OrigLen)) : 30.0);
		const int32 StartIdx = FMath::Clamp(FMath::RoundToInt(StartSec * FrameRate), 0, TotalFrames - 2);
		const int32 EndIdx = FMath::Clamp(FMath::RoundToInt(EndSec * FrameRate), StartIdx + 2, TotalFrames - 1);
		const int32 NewKeyCount = EndIdx - StartIdx + 1;

		// Optional: transplant world-space pelvis somersault rotation & Z arc from source UEFN roll
		// because UE5.9 IKRetargetBatchOperation can leave Paragon pelvis rotation locked during full 360 flips.
		TArray<FTransform> SrcPelvisKeys;
		FQuat SrcPelvisStartRot = FQuat::Identity;
		if (PelvisMotionSrc && PelvisMotionSrc->GetDataModel() && PelvisMotionSrc->GetDataModel()->IsValidBoneTrackName(TEXT("pelvis")))
		{
			const IAnimationDataModel* SrcModel = PelvisMotionSrc->GetDataModel();
			SrcModel->GetBoneTrackTransforms(TEXT("pelvis"), SrcPelvisKeys);
			if (SrcPelvisKeys.Num() > 0)
			{
				const int32 SrcStartIdx = FMath::Clamp(FMath::RoundToInt(StartSec * SrcModel->GetFrameRate().AsDecimal()), 0, SrcPelvisKeys.Num() - 1);
				SrcPelvisStartRot = SrcPelvisKeys[SrcStartIdx].GetRotation().GetNormalized();
			}
		}
		const double SrcRate = (PelvisMotionSrc && PelvisMotionSrc->GetDataModel()) ? FMath::Max(1.0, PelvisMotionSrc->GetDataModel()->GetFrameRate().AsDecimal()) : FrameRate;

		TArray<FName> TrackNames;
		Model->GetBoneTrackNames(TrackNames);
		TMap<FName, TArray<FTransform>> SlicedTracks;
		SlicedTracks.Reserve(TrackNames.Num());
		for (const FName& BoneName : TrackNames)
		{
			TArray<FTransform> Keys;
			Model->GetBoneTrackTransforms(BoneName, Keys);
			if (Keys.Num() == 0)
			{
				continue;
			}
			TArray<FTransform> Slice;
			Slice.Reserve(NewKeyCount);
			const FTransform FirstT = Keys[FMath::Min(StartIdx, Keys.Num() - 1)];
			const FVector FirstLoc = FirstT.GetLocation();
			const FQuat FirstRot = FirstT.GetRotation().GetNormalized();
			const float PelvisLiftZ = (BoneName == TEXT("pelvis") && FirstLoc.Z < 60.0f) ? (96.0f - FirstLoc.Z) : 0.0f;
			for (int32 i = StartIdx; i <= EndIdx; ++i)
			{
				FTransform T = Keys[FMath::Min(i, Keys.Num() - 1)];
				if (BoneName == TEXT("root"))
				{
					T = FTransform::Identity;
				}
				else if (BoneName == TEXT("pelvis"))
				{
					// Strip horizontal XY travel so dodge velocity drives motion cleanly while preserving full roll Z arc & 360 rotation.
					FVector L = T.GetLocation();
					L.X = FirstLoc.X;
					L.Y = FirstLoc.Y;
					if (SrcPelvisKeys.Num() > 0)
					{
						const double SampleSec = StartSec + static_cast<double>(i - StartIdx) / FrameRate;
						const int32 SrcIdx = FMath::Clamp(FMath::RoundToInt(SampleSec * SrcRate), 0, SrcPelvisKeys.Num() - 1);
						const FTransform& SrcT = SrcPelvisKeys[SrcIdx];
						const FQuat SrcDeltaWorld = SrcT.GetRotation().GetNormalized() * SrcPelvisStartRot.Inverse();
						T.SetRotation((SrcDeltaWorld * FirstRot).GetNormalized());
						L.Z = FMath::Max(24.0f, SrcT.GetLocation().Z + 12.0f);
					}
					else
					{
						L.Z += PelvisLiftZ;
					}
					T.SetLocation(L);
				}
				Slice.Add(T);
			}
			SlicedTracks.Add(BoneName, MoveTemp(Slice));
		}

		IAnimationDataController& DataCtrl = Seq->GetController();
		DataCtrl.OpenBracket(FText::FromString(TEXT("Trim UEFN Ground Roll")), false);
		DataCtrl.SetNumberOfFrames(FFrameNumber(NewKeyCount - 1), false);
		for (const TPair<FName, TArray<FTransform>>& Pair : SlicedTracks)
		{
			TArray<FVector> Pos; TArray<FQuat> Rot; TArray<FVector> Scale;
			Pos.Reserve(NewKeyCount); Rot.Reserve(NewKeyCount); Scale.Reserve(NewKeyCount);
			for (const FTransform& T : Pair.Value)
			{
				Pos.Add(T.GetLocation());
				Rot.Add(T.GetRotation().GetNormalized());
				Scale.Add(T.GetScale3D());
			}
			DataCtrl.SetBoneTrackKeys(Pair.Key, Pos, Rot, Scale, false);
		}
		DataCtrl.CloseBracket(false);

		Seq->bEnableRootMotion = false;
		Seq->bForceRootLock = true;
		Seq->PostEditChange();
		SavePackageAsset(Seq);
		UE_LOG(LogAshboundSetup, Log, TEXT("Trimmed %s -> %.3fs (%d keys)"), *Seq->GetName(), Seq->GetPlayLength(), NewKeyCount);
		return true;
	}

	UAnimSequence* RetargetUEFNGroundRoll(
		USkeletalMesh* TargetMesh,
		const FString& TargetTag,
		const FString& DestFolder)
	{
		if (!TargetMesh)
		{
			return nullptr;
		}
		UAnimSequence* SrcRoll = LoadOrNull<UAnimSequence>(TEXT("/Game/Characters/UEFN_Mannequin/Animations/Jump/M_Neutral_Jump_F_Land_Roll_Lfoot.M_Neutral_Jump_F_Land_Roll_Lfoot"));
		USkeletalMesh* UEFNMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin.SKM_UEFN_Mannequin"));
		UIKRigDefinition* UEFNRig = LoadOrNull<UIKRigDefinition>(TEXT("/Game/Characters/UEFN_Mannequin/Rigs/IK_UEFN_Mannequin.IK_UEFN_Mannequin"));
		if (!SrcRoll || !UEFNMesh || !UEFNRig)
		{
			return nullptr;
		}

		const FString OutName = TEXT("M_Neutral_Jump_F_Land_Roll_Lfoot");
		const FString ExistingPath = DestFolder / OutName + TEXT(".") + OutName;
		if (UAnimSequence* Existing = LoadOrNull<UAnimSequence>(ExistingPath))
		{
			if (Existing->GetSkeleton() == TargetMesh->GetSkeleton() && FMath::IsNearlyEqual(Existing->GetPlayLength(), 1.15f, 0.08f))
			{
				return Existing;
			}
		}

		const FString RigName = FString::Printf(TEXT("IK_%s"), *TargetTag);
		const FString RigPkgPath = TEXT("/Game/Ashbound/Mixamo") / RigName;
		UPackage* RigPkg = PreparePackage(RigPkgPath);
		UIKRigDefinition* TargetRig = FindObject<UIKRigDefinition>(RigPkg, *RigName);
		if (!TargetRig)
		{
			TargetRig = NewObject<UIKRigDefinition>(RigPkg, FName(*RigName), RF_Public | RF_Standalone);
		}
		if (UIKRigController* Ctrl = UIKRigController::GetController(TargetRig))
		{
			Ctrl->SetSkeletalMesh(TargetMesh);
			Ctrl->ApplyAutoGeneratedRetargetDefinition();
			FAssetRegistryModule::AssetCreated(TargetRig);
			SavePackageAsset(TargetRig);
		}

		const FString RtgName = FString::Printf(TEXT("RTG_UEFN_To%s"), *TargetTag);
		const FString RtgPkgPath = TEXT("/Game/Ashbound/Mixamo") / RtgName;
		UPackage* RtgPkg = PreparePackage(RtgPkgPath);
		UIKRetargeter* Retargeter = FindObject<UIKRetargeter>(RtgPkg, *RtgName);
		if (!Retargeter)
		{
			Retargeter = NewObject<UIKRetargeter>(RtgPkg, FName(*RtgName), RF_Public | RF_Standalone);
		}
		if (UIKRetargeterController* RtgCtrl = UIKRetargeterController::GetController(Retargeter))
		{
			RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Source, UEFNRig);
			RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Target, TargetRig);
			RtgCtrl->RemoveAllOps();
			RtgCtrl->AddDefaultOps();
			RtgCtrl->AutoMapChains(EAutoMapChainType::Fuzzy, true);
			RtgCtrl->AutoAlignAllBones(ERetargetSourceOrTarget::Source, ERetargetAutoAlignMethod::ChainToChain);
			for (int32 OpIdx = 0; OpIdx < RtgCtrl->GetNumRetargetOps(); ++OpIdx)
			{
				if (UIKRetargetPelvisMotionController* PelvisCtrl = Cast<UIKRetargetPelvisMotionController>(RtgCtrl->GetOpController(OpIdx)))
				{
					FIKRetargetPelvisMotionOpSettings PelvisSettings = PelvisCtrl->GetSettings();
					PelvisSettings.SourcePelvisBone.BoneName = TEXT("pelvis");
					PelvisSettings.TargetPelvisBone.BoneName = TEXT("pelvis");
					PelvisSettings.RotationAlpha = 1.0;
					PelvisSettings.TranslationAlpha = 1.0;
					PelvisSettings.BlendToAbsoluteOffset = FVector(0.0, 0.0, 1.0);
					PelvisSettings.ScaleHorizontal = 0.0;
					PelvisSettings.AffectIKHorizontal = 0.0;
					PelvisCtrl->SetSettings(PelvisSettings);
				}
			}
			FAssetRegistryModule::AssetCreated(Retargeter);
			SavePackageAsset(Retargeter);
		}

		FIKRetargetBatchOperationInputs Inputs;
		Inputs.AssetsToRetarget = { FAssetData(SrcRoll) };
		Inputs.SourceMesh = UEFNMesh;
		Inputs.TargetMesh = TargetMesh;
		Inputs.IKRetargetAsset = Retargeter;
		Inputs.TargetPath = DestFolder;
		Inputs.bOverwriteExistingFiles = true;
		Inputs.bIncludeReferencedAssets = false;
		const TArray<FIKRetargetBatchAssetResult> Results = UIKRetargetBatchOperation::RunBatchRetargetWithResults(Inputs);
		for (const FIKRetargetBatchAssetResult& Res : Results)
		{
			if (Res.Status == EIKRetargetBatchAssetStatus::Retargeted)
			{
				if (UAnimSequence* RetSeq = Cast<UAnimSequence>(Res.RetargetedAsset.GetAsset()))
				{
					// Verified via Saved/gas_roll_window.txt: [1.00s..2.15s] is the exact ground-level tuck-and-roll slice (pZ: 89->15->86).
					if (!TrimAnimSequenceInPlace(RetSeq, 1.00f, 2.15f, SrcRoll) || !FMath::IsNearlyEqual(RetSeq->GetPlayLength(), 1.15f, 0.08f))
					{
						UE_LOG(LogAshboundSetup, Warning, TEXT("Trim failed or produced unexpected duration for %s (%.3fs)"), *RetSeq->GetName(), RetSeq->GetPlayLength());
						return nullptr;
					}
					return RetSeq;
				}
			}
		}
		return nullptr;
	}

	UAnimSequence* RetargetSingleMannyClip(
		const FString& DestAssetName,
		UAnimSequence* SrcMannySeq,
		USkeletalMesh* MannyMesh,
		USkeletalMesh* TargetMesh,
		const FString& TargetTag,
		const FString& DestFolder)
	{
		if (!SrcMannySeq || !MannyMesh || !TargetMesh)
		{
			return nullptr;
		}
		const FString ExistingPath = DestFolder / DestAssetName + TEXT(".") + DestAssetName;
		if (UAnimSequence* Existing = LoadOrNull<UAnimSequence>(ExistingPath))
		{
			if (Existing->GetSkeleton() == TargetMesh->GetSkeleton())
			{
				Existing->bEnableRootMotion = false;
				Existing->bForceRootLock = true;
				Existing->PostEditChange();
				SavePackageAsset(Existing);
				return Existing;
			}
		}
		UIKRigDefinition* MannyRig = LoadOrNull<UIKRigDefinition>(TEXT("/Game/Ashbound/Mixamo/IK_Manny.IK_Manny"));
		if (!MannyRig)
		{
			return nullptr;
		}
		const FString RigName = FString::Printf(TEXT("IK_%s"), *TargetTag);
		const FString RigPkgPath = TEXT("/Game/Ashbound/Mixamo") / RigName;
		UPackage* RigPkg = PreparePackage(RigPkgPath);
		UIKRigDefinition* TargetRig = FindObject<UIKRigDefinition>(RigPkg, *RigName);
		if (!TargetRig)
		{
			TargetRig = NewObject<UIKRigDefinition>(RigPkg, FName(*RigName), RF_Public | RF_Standalone);
		}
		if (UIKRigController* Ctrl = UIKRigController::GetController(TargetRig))
		{
			Ctrl->SetSkeletalMesh(TargetMesh);
			Ctrl->ApplyAutoGeneratedRetargetDefinition();
			FAssetRegistryModule::AssetCreated(TargetRig);
			SavePackageAsset(TargetRig);
		}

		const FString RtgName = FString::Printf(TEXT("RTG_Manny_To%s"), *TargetTag);
		const FString RtgPkgPath = TEXT("/Game/Ashbound/Mixamo") / RtgName;
		UPackage* RtgPkg = PreparePackage(RtgPkgPath);
		UIKRetargeter* Retargeter = FindObject<UIKRetargeter>(RtgPkg, *RtgName);
		if (!Retargeter)
		{
			Retargeter = NewObject<UIKRetargeter>(RtgPkg, FName(*RtgName), RF_Public | RF_Standalone);
		}
		if (UIKRetargeterController* RtgCtrl = UIKRetargeterController::GetController(Retargeter))
		{
			RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Source, MannyRig);
			RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Target, TargetRig);
			RtgCtrl->RemoveAllOps();
			RtgCtrl->AddDefaultOps();
			RtgCtrl->AutoMapChains(EAutoMapChainType::Fuzzy, true);
			RtgCtrl->AutoAlignAllBones(ERetargetSourceOrTarget::Source, ERetargetAutoAlignMethod::ChainToChain);
			for (int32 OpIdx = 0; OpIdx < RtgCtrl->GetNumRetargetOps(); ++OpIdx)
			{
				if (UIKRetargetPelvisMotionController* PelvisCtrl = Cast<UIKRetargetPelvisMotionController>(RtgCtrl->GetOpController(OpIdx)))
				{
					FIKRetargetPelvisMotionOpSettings PelvisSettings = PelvisCtrl->GetSettings();
					PelvisSettings.SourcePelvisBone.BoneName = TEXT("pelvis");
					PelvisSettings.TargetPelvisBone.BoneName = TEXT("pelvis");
					PelvisSettings.RotationAlpha = 1.0;
					PelvisSettings.TranslationAlpha = 1.0;
					PelvisSettings.BlendToAbsoluteOffset = FVector(0.0, 0.0, 1.0);
					PelvisSettings.ScaleHorizontal = 0.0;
					PelvisSettings.AffectIKHorizontal = 0.0;
					PelvisCtrl->SetSettings(PelvisSettings);
				}
			}
			FAssetRegistryModule::AssetCreated(Retargeter);
			SavePackageAsset(Retargeter);
		}

		FIKRetargetBatchOperationInputs Inputs;
		Inputs.AssetsToRetarget = { FAssetData(SrcMannySeq) };
		Inputs.SourceMesh = MannyMesh;
		Inputs.TargetMesh = TargetMesh;
		Inputs.IKRetargetAsset = Retargeter;
		Inputs.TargetPath = DestFolder;
		Inputs.bOverwriteExistingFiles = true;
		Inputs.bIncludeReferencedAssets = false;
		const TArray<FIKRetargetBatchAssetResult> Results = UIKRetargetBatchOperation::RunBatchRetargetWithResults(Inputs);
		for (const FIKRetargetBatchAssetResult& Res : Results)
		{
			if (Res.Status == EIKRetargetBatchAssetStatus::Retargeted)
			{
				if (UAnimSequence* RetSeq = Cast<UAnimSequence>(Res.RetargetedAsset.GetAsset()))
				{
					RetSeq->bEnableRootMotion = false;
					RetSeq->bForceRootLock = true;
					RetSeq->PostEditChange();
					SavePackageAsset(RetSeq);
					UE_LOG(LogAshboundSetup, Log, TEXT("Retargeted %s -> %s"), *GetNameSafe(SrcMannySeq), *RetSeq->GetPathName());
					return RetSeq;
				}
			}
		}
		return nullptr;
	}

	UCombatFeedbackDataAsset* CreateCharacterFeedbackAsset(
		const FString& AssetName,
		const UCombatFeedbackDataAsset* BaseFeedback,
		const TMap<FString, UAnimMontage*>& Overrides)
	{
		if (!BaseFeedback)
		{
			return nullptr;
		}
		const FString PkgPath = TEXT("/Game/Ashbound/Data") / AssetName;
		UPackage* Pkg = PreparePackage(PkgPath);
		UCombatFeedbackDataAsset* DA = FindObject<UCombatFeedbackDataAsset>(Pkg, *AssetName);
		if (!DA)
		{
			DA = NewObject<UCombatFeedbackDataAsset>(Pkg, FName(*AssetName), RF_Public | RF_Standalone);
		}
		DA->DeflectSparkVFX = BaseFeedback->DeflectSparkVFX;
		DA->BlockSparkVFX = BaseFeedback->BlockSparkVFX;
		DA->FleshHitVFX = BaseFeedback->FleshHitVFX;
		DA->PerilousWarningVFX = BaseFeedback->PerilousWarningVFX;
		DA->DeathblowVFX = BaseFeedback->DeathblowVFX;
		DA->FlameVentVFX = BaseFeedback->FlameVentVFX;
		DA->FirecrackerVFX = BaseFeedback->FirecrackerVFX;
		DA->ParryGlintVFX = BaseFeedback->ParryGlintVFX;
		DA->PerilousGlintVFX = BaseFeedback->PerilousGlintVFX;
		DA->DeflectClangSFX = BaseFeedback->DeflectClangSFX;
		DA->BlockThudSFX = BaseFeedback->BlockThudSFX;
		DA->FleshSlashSFX = BaseFeedback->FleshSlashSFX;
		DA->MikiriStompSFX = BaseFeedback->MikiriStompSFX;
		DA->PerilousAlertSFX = BaseFeedback->PerilousAlertSFX;
		DA->DeathblowSFX = BaseFeedback->DeathblowSFX;
		DA->KatanaWhooshSFX = BaseFeedback->KatanaWhooshSFX;
		DA->DashStepSFX = BaseFeedback->DashStepSFX;
		DA->DeflectCameraShake = BaseFeedback->DeflectCameraShake;
		DA->HeavyHitCameraShake = BaseFeedback->HeavyHitCameraShake;

		DA->DodgeMontage = Overrides.FindRef(TEXT("Dodge"));
		DA->HealDrinkMontage = Overrides.FindRef(TEXT("HealDrink"));
		DA->HitReactMontage = Overrides.FindRef(TEXT("HitReact"));
		DA->DeflectRecoilMontage = Overrides.FindRef(TEXT("DeflectRecoil"));
		DA->ParrySuccessMontage = Overrides.FindRef(TEXT("ParrySuccess"));
		DA->PostureBrokenMontage = Overrides.FindRef(TEXT("PostureBroken"));
		DA->DeathblowAttackerMontage = Overrides.FindRef(TEXT("DeathblowAttacker"));
		DA->DeathblowVictimCollapseMontage = Overrides.FindRef(TEXT("DeathblowVictim"));
		DA->DeathMontage = Overrides.FindRef(TEXT("Death"));
		DA->JumpKickMontage = Overrides.FindRef(TEXT("JumpKick"));
		DA->ProstheticCastMontage = Overrides.FindRef(TEXT("ProstheticCast"));

		FAssetRegistryModule::AssetCreated(DA);
		SavePackageAsset(DA);
		return DA;
	}

	UCombatFeedbackDataAsset* CreateFeedbackDataAsset(
		const TMap<FString, USoundWave*>& Sounds,
		const TMap<FString, UAnimMontage*>& Montages,
		UNiagaraSystem* DeflectVFX,
		UNiagaraSystem* BlockVFX,
		UNiagaraSystem* FleshVFX,
		UNiagaraSystem* DeathblowVFX,
		UNiagaraSystem* FlameVentVFX,
		UNiagaraSystem* FirecrackerVFX,
		UNiagaraSystem* ParryGlintVFX,
		UNiagaraSystem* PerilousGlintVFX)
	{
		const FString PkgPath = TEXT("/Game/Ashbound/Data/DA_CombatFeedback");
		UPackage* Pkg = PreparePackage(PkgPath);
		UCombatFeedbackDataAsset* DA = FindObject<UCombatFeedbackDataAsset>(Pkg, TEXT("DA_CombatFeedback"));
		if (!DA)
		{
			DA = NewObject<UCombatFeedbackDataAsset>(Pkg, TEXT("DA_CombatFeedback"), RF_Public | RF_Standalone);
		}

		DA->DeflectClangSFX = Sounds.FindRef(TEXT("SFX_DeflectClang"));
		DA->BlockThudSFX = Sounds.FindRef(TEXT("SFX_BlockThud"));
		DA->FleshSlashSFX = Sounds.FindRef(TEXT("SFX_FleshSlash"));
		DA->MikiriStompSFX = Sounds.FindRef(TEXT("SFX_MikiriStomp"));
		DA->PerilousAlertSFX = Sounds.FindRef(TEXT("SFX_PerilousAlert"));
		DA->DeathblowSFX = Sounds.FindRef(TEXT("SFX_Deathblow"));
		DA->KatanaWhooshSFX = Sounds.FindRef(TEXT("SFX_KatanaWhoosh"));
		DA->DashStepSFX = Sounds.FindRef(TEXT("SFX_DashStep"));

		DA->DeflectSparkVFX = DeflectVFX;
		DA->BlockSparkVFX = BlockVFX;
		DA->FleshHitVFX = FleshVFX;
		DA->DeathblowVFX = DeathblowVFX;
		DA->FlameVentVFX = FlameVentVFX;
		DA->FirecrackerVFX = FirecrackerVFX;
		DA->ParryGlintVFX = ParryGlintVFX;
		DA->PerilousGlintVFX = PerilousGlintVFX;

		DA->DeflectCameraShake = UAshboundDeflectCameraShake::StaticClass();
		DA->HeavyHitCameraShake = UAshboundHeavyHitCameraShake::StaticClass();

		DA->DodgeMontage = Montages.FindRef(TEXT("AM_Dodge"));
		DA->HealDrinkMontage = Montages.FindRef(TEXT("AM_HealDrink"));
		DA->HitReactMontage = Montages.FindRef(TEXT("AM_HitReact"));
		DA->DeflectRecoilMontage = Montages.FindRef(TEXT("AM_DeflectRecoil"));
		DA->ParrySuccessMontage = Montages.FindRef(TEXT("AM_ParrySuccess"));
		DA->PostureBrokenMontage = Montages.FindRef(TEXT("AM_PostureBroken"));
		DA->DeathblowAttackerMontage = Montages.FindRef(TEXT("AM_Deathblow_Attacker"));
		DA->DeathblowVictimCollapseMontage = Montages.FindRef(TEXT("AM_Deathblow_Victim"));
		DA->DeathMontage = Montages.FindRef(TEXT("AM_Death"));
		DA->JumpKickMontage = Montages.FindRef(TEXT("AM_Player_JumpKick"));
		DA->ProstheticCastMontage = Montages.FindRef(TEXT("AM_ProstheticCast"));

		FAssetRegistryModule::AssetCreated(DA);
		SavePackageAsset(DA);
		return DA;
	}

	void CreateEnhancedInputAssets(TMap<FString, UInputAction*>& OutActions, UInputMappingContext*& OutIMC)
	{
		auto MakeInputAction = [&](const FString& Name, EInputActionValueType ValType) -> UInputAction*
		{
			const FString PkgPath = TEXT("/Game/Ashbound/Input/Actions") / Name;
			UPackage* Pkg = PreparePackage(PkgPath);
			UInputAction* IA = FindObject<UInputAction>(Pkg, *Name);
			if (!IA)
			{
				IA = NewObject<UInputAction>(Pkg, FName(*Name), RF_Public | RF_Standalone);
			}
			IA->ValueType = ValType;
			FAssetRegistryModule::AssetCreated(IA);
			SavePackageAsset(IA);
			OutActions.Add(Name, IA);
			return IA;
		};

		UInputAction* IA_Attack = MakeInputAction(TEXT("IA_Attack"), EInputActionValueType::Boolean);
		UInputAction* IA_ChargedAttack = MakeInputAction(TEXT("IA_ChargedAttack"), EInputActionValueType::Boolean);
		UInputAction* IA_Guard = MakeInputAction(TEXT("IA_Guard"), EInputActionValueType::Boolean);
		UInputAction* IA_Dodge = MakeInputAction(TEXT("IA_Dodge"), EInputActionValueType::Boolean);
		UInputAction* IA_Sprint = MakeInputAction(TEXT("IA_Sprint"), EInputActionValueType::Boolean);
		UInputAction* IA_LockOn = MakeInputAction(TEXT("IA_LockOn"), EInputActionValueType::Boolean);
		UInputAction* IA_SwitchTarget = MakeInputAction(TEXT("IA_SwitchTarget"), EInputActionValueType::Axis1D);
		UInputAction* IA_Heal = MakeInputAction(TEXT("IA_Heal"), EInputActionValueType::Boolean);
		UInputAction* IA_Interact = MakeInputAction(TEXT("IA_Interact"), EInputActionValueType::Boolean);
		UInputAction* IA_Prosthetic = MakeInputAction(TEXT("IA_Prosthetic"), EInputActionValueType::Boolean);
		UInputAction* IA_CycleProsthetic = MakeInputAction(TEXT("IA_CycleProsthetic"), EInputActionValueType::Boolean);
		UInputAction* IA_CombatArt = MakeInputAction(TEXT("IA_CombatArt"), EInputActionValueType::Boolean);
		UInputAction* IA_Grapple = MakeInputAction(TEXT("IA_Grapple"), EInputActionValueType::Boolean);

		const FString ImcPath = TEXT("/Game/Ashbound/Input/IMC_Ashbound");
		UPackage* ImcPkg = PreparePackage(ImcPath);
		OutIMC = FindObject<UInputMappingContext>(ImcPkg, TEXT("IMC_Ashbound"));
		if (!OutIMC)
		{
			OutIMC = NewObject<UInputMappingContext>(ImcPkg, TEXT("IMC_Ashbound"), RF_Public | RF_Standalone);
		}
		OutIMC->UnmapAll();

		OutIMC->MapKey(IA_Attack, EKeys::LeftMouseButton);
		OutIMC->MapKey(IA_ChargedAttack, EKeys::V);
		OutIMC->MapKey(IA_Guard, EKeys::RightMouseButton);
		OutIMC->MapKey(IA_Dodge, EKeys::LeftShift);
		OutIMC->MapKey(IA_Sprint, EKeys::LeftControl);
		OutIMC->MapKey(IA_LockOn, EKeys::Q);
		OutIMC->MapKey(IA_LockOn, EKeys::MiddleMouseButton);
		OutIMC->MapKey(IA_SwitchTarget, EKeys::MouseWheelAxis);
		OutIMC->MapKey(IA_Heal, EKeys::R);
		OutIMC->MapKey(IA_Interact, EKeys::E);
		OutIMC->MapKey(IA_Prosthetic, EKeys::X);
		OutIMC->MapKey(IA_CycleProsthetic, EKeys::Tab);
		OutIMC->MapKey(IA_CombatArt, EKeys::G);
		OutIMC->MapKey(IA_Grapple, EKeys::F);

		FAssetRegistryModule::AssetCreated(OutIMC);
		SavePackageAsset(OutIMC);
	}

	UWidgetBlueprint* CreateHudWidgetBlueprint()
	{
		const FString PkgPath = TEXT("/Game/Ashbound/UI/WBP_AshboundHUD");
		UPackage* Pkg = PreparePackage(PkgPath);
		UWidgetBlueprint* WidgetBP = FindObject<UWidgetBlueprint>(Pkg, TEXT("WBP_AshboundHUD"));
		if (!WidgetBP)
		{
			UWidgetBlueprintFactory* Factory = NewObject<UWidgetBlueprintFactory>();
			Factory->ParentClass = UAshboundHUDWidget::StaticClass();
			WidgetBP = Cast<UWidgetBlueprint>(Factory->FactoryCreateNew(UWidgetBlueprint::StaticClass(), Pkg, TEXT("WBP_AshboundHUD"), RF_Public | RF_Standalone, nullptr, GWarn));
		}
		if (!WidgetBP || !WidgetBP->WidgetTree)
		{
			return nullptr;
		}

		TArray<UWidget*> OldWidgets;
		WidgetBP->WidgetTree->GetAllWidgets(OldWidgets);
		for (UWidget* W : OldWidgets)
		{
			if (W)
			{
				WidgetBP->OnVariableRemoved(W->GetFName());
				WidgetBP->WidgetTree->RemoveWidget(W);
				W->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
			}
		}
		WidgetBP->WidgetTree->RootWidget = nullptr;

		UCanvasPanel* RootCanvas = WidgetBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		WidgetBP->WidgetTree->RootWidget = RootCanvas;
		WidgetBP->OnVariableAdded(TEXT("RootCanvas"));

		auto AddBar = [&](FName Name, FVector2D AnchMin, FVector2D AnchMax, FVector2D Pos, FVector2D Size, FVector2D Align, const FLinearColor& Color)
		{
			// Only add sibling dark backing borders for always-visible player bars so hidden target bars leave no orphan boxes.
			if (!Name.ToString().StartsWith(TEXT("Target")))
			{
				const FName FrameName(*FString::Printf(TEXT("%s_Frame"), *Name.ToString()));
				if (UBorder* Frame = WidgetBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FrameName))
				{
					WidgetBP->OnVariableAdded(FrameName);
					Frame->SetBrushColor(FLinearColor(0.015f, 0.015f, 0.025f, 0.80f));
					if (UCanvasPanelSlot* FSlot = RootCanvas->AddChildToCanvas(Frame))
					{
						FSlot->SetAnchors(FAnchors(AnchMin.X, AnchMin.Y, AnchMax.X, AnchMax.Y));
						FSlot->SetPosition(FVector2D(Pos.X + (Align.X == 0.0f ? -3.0f : 0.0f), Pos.Y + (Align.Y == 0.0f ? -3.0f : 3.0f)));
						FSlot->SetSize(FVector2D(Size.X + 6.0f, Size.Y + 6.0f));
						FSlot->SetAlignment(Align);
					}
				}
			}
			UProgressBar* Bar = WidgetBP->WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
			WidgetBP->OnVariableAdded(Name);
			Bar->SetFillColorAndOpacity(Color);
			Bar->SetPercent(1.0f);
			if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Bar))
			{
				CanvasSlot->SetAnchors(FAnchors(AnchMin.X, AnchMin.Y, AnchMax.X, AnchMax.Y));
				CanvasSlot->SetPosition(Pos);
				CanvasSlot->SetSize(Size);
				CanvasSlot->SetAlignment(Align);
			}
		};

		auto AddLabel = [&](FName Name, const FString& DefaultText, FVector2D Anch, FVector2D Pos, FVector2D Align, const FLinearColor& Color, int32 FontSize)
		{
			UTextBlock* Text = WidgetBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
			WidgetBP->OnVariableAdded(Name);
			Text->SetText(FText::FromString(DefaultText));
			Text->SetColorAndOpacity(FSlateColor(Color));
			Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
			Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.92f));
			FSlateFontInfo Font = Text->GetFont();
			Font.Size = FontSize;
			Text->SetFont(Font);
			if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Text))
			{
				CanvasSlot->SetAnchors(FAnchors(Anch.X, Anch.Y, Anch.X, Anch.Y));
				CanvasSlot->SetPosition(Pos);
				CanvasSlot->SetAutoSize(true);
				CanvasSlot->SetAlignment(Align);
			}
		};

		// Player Bottom-Left HUD
		AddBar(TEXT("PlayerHealthBar"), FVector2D(0, 1), FVector2D(0, 1), FVector2D(40, -64), FVector2D(340, 18), FVector2D(0, 1), FLinearColor(0.75f, 0.12f, 0.12f, 1.0f));
		AddBar(TEXT("PlayerPostureBar"), FVector2D(0.5f, 1), FVector2D(0.5f, 1), FVector2D(0, -110), FVector2D(280, 12), FVector2D(0.5f, 1), FLinearColor(0.95f, 0.58f, 0.10f, 1.0f));
		AddLabel(TEXT("GourdCountText"), TEXT("3"), FVector2D(0, 1), FVector2D(40, -98), FVector2D(0, 1), FLinearColor(0.55f, 0.95f, 0.55f, 1.0f), 20);
		AddLabel(TEXT("EmblemCountText"), TEXT("15"), FVector2D(0, 1), FVector2D(90, -98), FVector2D(0, 1), FLinearColor(0.85f, 0.85f, 0.95f, 1.0f), 20);

		// Target / Boss Top-Center HUD
		AddLabel(TEXT("BossNameplateText"), TEXT("KENSAI OF THE ASH GATE"), FVector2D(0.5f, 0), FVector2D(0, 20), FVector2D(0.5f, 0), FLinearColor(0.96f, 0.88f, 0.70f, 1.0f), 18);
		AddBar(TEXT("TargetHealthBar"), FVector2D(0.5f, 0), FVector2D(0.5f, 0), FVector2D(0, 48), FVector2D(520, 18), FVector2D(0.5f, 0), FLinearColor(0.80f, 0.10f, 0.12f, 1.0f));
		AddBar(TEXT("TargetPostureBar"), FVector2D(0.5f, 0), FVector2D(0.5f, 0), FVector2D(0, 74), FVector2D(420, 12), FVector2D(0.5f, 0), FLinearColor(0.95f, 0.62f, 0.12f, 1.0f));
		AddLabel(TEXT("TargetDeathblowPipsText"), TEXT("\u25CF \u25CF"), FVector2D(0.5f, 0), FVector2D(-285, 42), FVector2D(1, 0), FLinearColor(0.95f, 0.15f, 0.15f, 1.0f), 20);

		// Screen-projected Lock-On / Deathblow Reticle & Grapple Prompt
		AddLabel(TEXT("LockOnReticle"), TEXT("(+)"), FVector2D(0, 0), FVector2D(0, 0), FVector2D(0.5f, 0.5f), FLinearColor(0.98f, 0.98f, 0.98f, 1.0f), 20);
		AddLabel(TEXT("GrappleIndicatorText"), TEXT("[F] GRAPPLE"), FVector2D(0, 0), FVector2D(0, 0), FVector2D(0.5f, 0.5f), FLinearColor(0.35f, 0.96f, 0.45f, 1.0f), 18);

		// Victory Banner & Bottom-Right Controls Legend with dark backdrop pill
		AddLabel(TEXT("VictoryBannerText"), TEXT("BOSS DEFEATED - SHINOBI EXECUTION"), FVector2D(0.5f, 0.28f), FVector2D(0, 0), FVector2D(0.5f, 0.5f), FLinearColor(0.96f, 0.78f, 0.26f, 1.0f), 40);
		if (UBorder* LegendBg = WidgetBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ControlsLegendBackdrop")))
		{
			WidgetBP->OnVariableAdded(TEXT("ControlsLegendBackdrop"));
			LegendBg->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.65f));
			if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(LegendBg))
			{
				BgSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
				BgSlot->SetPosition(FVector2D(-16.0f, -14.0f));
				BgSlot->SetSize(FVector2D(1090.0f, 30.0f));
				BgSlot->SetAlignment(FVector2D(1.0f, 1.0f));
			}
		}
		AddLabel(TEXT("ControlsLegendText"), TEXT("WASD Move | LMB Light | RMB Heavy/Charge | Shift Dodge Roll | Space Jump | R Flask | Q/MMB Lock-On | E Grace"), FVector2D(1.0f, 1.0f), FVector2D(-26, -20), FVector2D(1.0f, 1.0f), FLinearColor(0.96f, 0.95f, 0.92f, 1.0f), 11);

		// Center Attack Telegraph / Perilous Banner & Deathblow/Death Prompt (separated Y anchors so never overlapping fighters)
		AddLabel(TEXT("PerilousKanjiBanner"), TEXT("INCOMING ATTACK"), FVector2D(0.5f, 0.21f), FVector2D(0, 0), FVector2D(0.5f, 0.5f), FLinearColor(0.98f, 0.18f, 0.14f, 1.0f), 30);
		AddLabel(TEXT("DeathblowPrompt"), TEXT("DEATHBLOW [LMB]"), FVector2D(0.5f, 0.58f), FVector2D(0, 0), FVector2D(0.5f, 0.5f), FLinearColor(1.0f, 0.24f, 0.16f, 1.0f), 28);

		FKismetEditorUtilities::CompileBlueprint(WidgetBP);
		FAssetRegistryModule::AssetCreated(WidgetBP);
		SavePackageAsset(WidgetBP);
		return WidgetBP;
	}

	void SetObjectPropertyByName(UObject* Obj, FName PropName, UObject* Value)
	{
		if (!Obj)
		{
			return;
		}
		if (FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(Obj->GetClass(), PropName))
		{
			Prop->SetObjectPropertyValue_InContainer(Obj, Value);
		}
	}

	UBlueprint* CreateSubclassBlueprint(const FString& PkgPath, UClass* ParentClass)
	{
		UPackage* Pkg = PreparePackage(PkgPath);
		const FString AssetNameStr = FPackageName::GetShortName(PkgPath);
		if (UBlueprint* Existing = FindObject<UBlueprint>(Pkg, *AssetNameStr))
		{
			return Existing;
		}
		UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(ParentClass, Pkg, FName(*AssetNameStr), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
		if (BP)
		{
			FAssetRegistryModule::AssetCreated(BP);
		}
		return BP;
	}

	void BuildArenaLevel(
		UBlueprint* PlayerBP,
		UBlueprint* DummyBP,
		UBlueprint* BossBP,
		UBlueprint* GameModeBP)
	{
		const FString MapPkgPath = TEXT("/Game/Ashbound/Maps/L_AshboundArena");
		const FString ExistingMapFile = FPackageName::LongPackageNameToFilename(MapPkgPath, FPackageName::GetMapPackageExtension());
		if (FPaths::FileExists(ExistingMapFile))
		{
			IFileManager::Get().Delete(*ExistingMapFile, false, true);
		}
		UPackage* MapPkg = PreparePackage(MapPkgPath);

		UWorldFactory* WorldFactory = NewObject<UWorldFactory>();
		WorldFactory->bInformEngineOfWorld = false;
		WorldFactory->bCreateWorldPartition = false;
		WorldFactory->WorldType = EWorldType::Editor;

		UWorld* World = Cast<UWorld>(WorldFactory->FactoryCreateNew(UWorld::StaticClass(), MapPkg, TEXT("L_AshboundArena"), RF_Public | RF_Standalone, nullptr, GWarn));
		if (!World)
		{
			UE_LOG(LogAshboundSetup, Error, TEXT("Failed to create L_AshboundArena world."));
			return;
		}

		UStaticMesh* CubeMesh = LoadOrNull<UStaticMesh>(TEXT("/Game/LevelPrototyping/Meshes/SM_Cube.SM_Cube"));
		UStaticMesh* ChamferCubeMesh = LoadOrNull<UStaticMesh>(TEXT("/Game/LevelPrototyping/Meshes/SM_ChamferCube.SM_ChamferCube"));
		UStaticMesh* CylinderMesh = LoadOrNull<UStaticMesh>(TEXT("/Game/LevelPrototyping/Meshes/SM_Cylinder.SM_Cylinder"));
		UStaticMesh* RampMesh = LoadOrNull<UStaticMesh>(TEXT("/Game/LevelPrototyping/Meshes/SM_Ramp.SM_Ramp"));
		UStaticMesh* ConeMesh = LoadOrNull<UStaticMesh>(TEXT("/Engine/BasicShapes/Cone.Cone"));
		UStaticMesh* SphereMesh = LoadOrNull<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (!ChamferCubeMesh)
		{
			ChamferCubeMesh = CubeMesh;
		}

		UMaterial* FloorMat = CreateTexturedWorldStoneMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_StoneFloor"), TEXT("mossy_cobblestone"), FLinearColor(0.32f, 0.35f, 0.42f), 260.0f, 0.28f, 0.78f, 0.06f, false, FLinearColor(0.035f, 0.040f, 0.055f), 0.36f, FLinearColor(0.075f, 0.082f, 0.098f));
		UMaterial* PathStoneMat = CreateTexturedWorldStoneMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_StonePath"), TEXT("cobblestone_floor_04"), FLinearColor(0.46f, 0.45f, 0.48f), 220.0f, 0.30f, 0.74f, 0.08f, false, FLinearColor(0.075f, 0.078f, 0.088f), 0.38f, FLinearColor(0.135f, 0.132f, 0.140f));
		UMaterial* BossFloorMat = CreateTexturedWorldStoneMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_BossSanctumFloor"), TEXT("medieval_blocks_03"), FLinearColor(0.24f, 0.26f, 0.34f), 280.0f, 0.22f, 0.62f, 0.12f, false, FLinearColor(0.025f, 0.028f, 0.040f), 0.28f, FLinearColor(0.060f, 0.065f, 0.082f));
		UMaterial* WallMat = CreateTexturedWorldStoneMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_TempleWall"), TEXT("dark_brick_wall"), FLinearColor(0.50f, 0.46f, 0.44f), 240.0f, 0.62f, 0.94f, 0.04f, true, FLinearColor(0.12f, 0.115f, 0.11f), 0.76f, FLinearColor(0.065f, 0.072f, 0.068f));
		UMaterial* DarkTimberMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_DarkTimber"), FLinearColor(0.055f, 0.035f, 0.025f), 0.70f, 0.04f, FLinearColor::Black, 1.0f, true, FLinearColor(0.10f, 0.065f, 0.042f), 0.055f, 0.90f);
		UMaterial* RoofSlateMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_RoofSlate"), FLinearColor(0.025f, 0.030f, 0.045f), 0.52f, 0.10f, FLinearColor::Black, 1.0f, true, FLinearColor(0.055f, 0.062f, 0.085f), 0.04f, 0.78f);
		UMaterial* ToriiMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_ToriiCrimson"), FLinearColor(0.38f, 0.03f, 0.022f), 0.36f, 0.08f, FLinearColor::Black, 1.0f, true, FLinearColor(0.20f, 0.02f, 0.015f), 0.04f, 0.58f);
		UMaterial* GoldTrimMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_TempleGold"), FLinearColor(0.56f, 0.38f, 0.13f), 0.24f, 0.90f, FLinearColor::Black, 1.0f, true, FLinearColor(0.34f, 0.22f, 0.08f), 0.08f, 0.44f);
		UMaterial* GrapplePillarMat = DarkTimberMat;
		UMaterial* PineFoliageMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_PineFoliage"), FLinearColor(0.012f, 0.028f, 0.018f), 0.86f, 0.0f, FLinearColor::Black, 1.0f, true, FLinearColor(0.025f, 0.048f, 0.028f), 0.08f, 0.96f);
		UMaterial* MapleFoliageMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_MapleFoliage"), FLinearColor(0.14f, 0.015f, 0.012f), 0.84f, 0.0f, FLinearColor::Black, 1.0f, true, FLinearColor(0.30f, 0.042f, 0.015f), 0.09f, 0.96f);
		UMaterial* MountainMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_MountainRidge"), FLinearColor(0.018f, 0.022f, 0.042f), 0.92f, 0.0f, FLinearColor::Black, 1.0f, true, FLinearColor(0.042f, 0.044f, 0.072f), 0.005f, 0.98f);
		UMaterial* IdolStoneMat = CreateTexturedWorldStoneMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_IdolStone"), TEXT("stone_wall_04"), FLinearColor(0.42f, 0.43f, 0.50f), 140.0f, 0.44f, 0.84f, 0.10f, true, FLinearColor(0.09f, 0.095f, 0.11f), 0.56f, FLinearColor(0.15f, 0.155f, 0.175f));
		UMaterial* IdolEmberMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_IdolEmber"), FLinearColor(1.0f, 0.48f, 0.10f), 0.2f, 0.0f, FLinearColor(4.5f, 1.5f, 0.22f));
		UMaterial* LanternGlowMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_LanternGlow"), FLinearColor(1.0f, 0.60f, 0.20f), 0.2f, 0.0f, FLinearColor(3.4f, 1.45f, 0.28f));
		CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_BossFogWall"), FLinearColor(0.55f, 0.62f, 0.72f), 0.3f, 0.0f, FLinearColor(0.32f, 0.42f, 0.60f), 0.48f);

		// Load Blender 5.3 sculpted hero architecture & foliage (with clean fallback to basic shapes)
		UStaticMesh* BlenderToriiMesh = LoadOrNull<UStaticMesh>(TEXT("/Game/Ashbound/Meshes/Blender/SM_AshboundTorii.SM_AshboundTorii"));
		if (BlenderToriiMesh)
		{
			// Auto-imported convex hull wraps the entire Torii archway like an invisible wall; use exact triangle collision so players walk cleanly under the arch while pillars remain solid.
			if (UBodySetup* ToriiBody = BlenderToriiMesh->GetBodySetup())
			{
				if (ToriiBody->CollisionTraceFlag != CTF_UseComplexAsSimple)
				{
					ToriiBody->CollisionTraceFlag = CTF_UseComplexAsSimple;
					ToriiBody->InvalidatePhysicsData();
					ToriiBody->CreatePhysicsMeshes();
					BlenderToriiMesh->MarkPackageDirty();
					if (!SavePackageAsset(BlenderToriiMesh))
					{
						UE_LOG(LogAshboundSetup, Error, TEXT("Failed to save open-archway collision on SM_AshboundTorii"));
					}
				}
			}
		}
		UStaticMesh* BlenderToroMesh = LoadOrNull<UStaticMesh>(TEXT("/Game/Ashbound/Meshes/Blender/SM_ToroLantern.SM_ToroLantern"));
		UStaticMesh* BlenderMapleMesh = LoadOrNull<UStaticMesh>(TEXT("/Game/Ashbound/Meshes/Blender/SM_MapleTree.SM_MapleTree"));
		UStaticMesh* BlenderPineMesh = LoadOrNull<UStaticMesh>(TEXT("/Game/Ashbound/Meshes/Blender/SM_PineTree.SM_PineTree"));
		UMaterial* BambooMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_BambooStalk"), FLinearColor(0.08f, 0.14f, 0.05f), 0.56f, 0.02f, FLinearColor::Black, 1.0f, true, FLinearColor(0.14f, 0.22f, 0.07f), 0.08f, 0.85f);

		// True Ghost of Tsushima / Sekiro cool blue-slate twilight vs warm amber Toro lantern contrast
		if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 1200), FRotator(-14.0f, -42.0f, 0.0f)))
		{
			Sun->GetLightComponent()->SetIntensity(1.95f);
			Sun->GetLightComponent()->SetLightColor(FColor(225, 178, 162));
		}
		if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 1200), FRotator::ZeroRotator))
		{
			if (UTextureCube* NightHDRI = LoadOrNull<UTextureCube>(TEXT("/Game/Ashbound/Imported/Polyhaven/HDRI/TC_Kloppenheim_2k.TC_Kloppenheim_2k")))
			{
				Sky->GetLightComponent()->SourceType = ESkyLightSourceType::SLS_SpecifiedCubemap;
				Sky->GetLightComponent()->SetCubemap(NightHDRI);
			}
			Sky->GetLightComponent()->SetIntensity(1.65f);
			Sky->GetLightComponent()->SetLightColor(FColor(122, 152, 232));
			Sky->GetLightComponent()->RecaptureSky();
		}
		World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 240), FRotator::ZeroRotator))
		{
			if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
			{
				FogComp->StartDistance = 620.0f;
				FogComp->FogDensity = 0.017f;
				FogComp->FogHeightFalloff = 0.20f;
				FogComp->FogInscatteringLuminance = FLinearColor(0.085f, 0.105f, 0.195f);
			}
		}
		if (APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			PPV->bUnbound = true;
			FPostProcessSettings& PP = PPV->Settings;
			PP.bOverride_AutoExposureBias = true;
			PP.AutoExposureBias = -0.10f;
			PP.bOverride_BloomIntensity = true;
			PP.BloomIntensity = 0.58f;
			PP.bOverride_VignetteIntensity = true;
			PP.VignetteIntensity = 0.44f;
			PP.bOverride_ColorContrast = true;
			PP.ColorContrast = FVector4(1.14f, 1.11f, 1.16f, 1.0f);
			PP.bOverride_ColorSaturation = true;
			PP.ColorSaturation = FVector4(1.06f, 1.04f, 1.10f, 1.0f);
			PP.bOverride_ColorGainShadows = true;
			PP.ColorGainShadows = FVector4(0.80f, 0.89f, 1.18f, 1.0f);
			PP.bOverride_ColorGainHighlights = true;
			PP.ColorGainHighlights = FVector4(1.12f, 1.00f, 0.90f, 1.0f);
		}

		auto SpawnMeshBlock = [&](const FVector& DesiredCenter, const FVector& Scale, UStaticMesh* MeshAsset, UMaterialInterface* Mat, const FRotator& Rot = FRotator::ZeroRotator, bool bNoCollision = false)
		{
			if (!MeshAsset)
			{
				return;
			}
			const FVector MeshCenter = MeshAsset->GetBoundingBox().GetCenter();
			const FVector SpawnLoc = DesiredCenter - Rot.RotateVector(MeshCenter * Scale);
			if (AStaticMeshActor* Block = World->SpawnActor<AStaticMeshActor>(SpawnLoc, Rot))
			{
				Block->SetMobility(EComponentMobility::Movable);
				Block->GetStaticMeshComponent()->SetStaticMesh(MeshAsset);
				if (Mat)
				{
					Block->GetStaticMeshComponent()->SetMaterial(0, Mat);
				}
				if (bNoCollision)
				{
					Block->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				}
				Block->SetActorScale3D(Scale);
				Block->SetMobility(EComponentMobility::Static);
			}
		};

		auto SpawnWarmLight = [&](const FVector& Loc, float Intensity, float Radius, const FColor& Color)
		{
			if (APointLight* PL = World->SpawnActor<APointLight>(Loc, FRotator::ZeroRotator))
			{
				if (UPointLightComponent* Comp = Cast<UPointLightComponent>(PL->GetLightComponent()))
				{
					Comp->SetIntensity(Intensity);
					Comp->SetAttenuationRadius(Radius);
					Comp->SetLightColor(Color);
					Comp->SetCastShadows(false);
				}
			}
		};

		auto SpawnMeshMultiMat = [&](const FVector& PivotLoc, const FVector& Scale, UStaticMesh* MeshAsset, const TArray<UMaterialInterface*>& Mats, const FRotator& Rot = FRotator::ZeroRotator, bool bNoCollision = false)
		{
			if (!MeshAsset)
			{
				return;
			}
			if (AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(PivotLoc, Rot))
			{
				Actor->SetMobility(EComponentMobility::Movable);
				UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
				Comp->SetStaticMesh(MeshAsset);
				for (int32 i = 0; i < Mats.Num(); ++i)
				{
					if (Mats[i]) Comp->SetMaterial(i, Mats[i]);
				}
				if (bNoCollision)
				{
					Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				}
				Actor->SetActorScale3D(Scale);
				Actor->SetMobility(EComponentMobility::Static);
			}
		};

		auto SpawnToroLantern = [&](float X, float Y, bool bAddLight)
		{
			if (BlenderToroMesh)
			{
				SpawnMeshMultiMat(FVector(X, Y, 0.0f), FVector(1.0f), BlenderToroMesh, { IdolStoneMat });
				// Warm paper flame core glowing inside the carved hollow 4-pillar firebox
				SpawnMeshBlock(FVector(X, Y, 162.0f), FVector(0.28f, 0.28f, 0.34f), CubeMesh, LanternGlowMat, FRotator::ZeroRotator, true);
			}
			else
			{
				SpawnMeshBlock(FVector(X, Y, 16.0f), FVector(0.75f, 0.75f, 0.32f), ChamferCubeMesh, IdolStoneMat);
				SpawnMeshBlock(FVector(X, Y, 78.0f), FVector(0.32f, 0.32f, 0.95f), CylinderMesh, IdolStoneMat);
				SpawnMeshBlock(FVector(X, Y, 132.0f), FVector(0.62f, 0.62f, 0.16f), ChamferCubeMesh, IdolStoneMat);
				SpawnMeshBlock(FVector(X, Y, 160.0f), FVector(0.42f, 0.42f, 0.42f), CubeMesh, LanternGlowMat);
				SpawnMeshBlock(FVector(X, Y, 198.0f), FVector(0.88f, 0.88f, 0.42f), ConeMesh, RoofSlateMat);
				SpawnMeshBlock(FVector(X, Y, 224.0f), FVector(0.16f, 0.16f, 0.16f), SphereMesh, GoldTrimMat, FRotator::ZeroRotator, true);
			}
			if (bAddLight)
			{
				SpawnWarmLight(FVector(X, Y, 164.0f), 48.0f, 1100.0f, FColor(255, 142, 52));
			}
		};

		auto SpawnMapleTree = [&](float X, float Y, float ScaleFactor, bool bOutsideArena = true)
		{
			if (BlenderMapleMesh)
			{
				SpawnMeshMultiMat(FVector(X, Y, 0.0f), FVector(ScaleFactor), BlenderMapleMesh, { DarkTimberMat, MapleFoliageMat }, FRotator(0.0f, FMath::Fmod(FMath::Abs(X * 0.41f + Y * 0.23f), 360.0f), 0.0f), bOutsideArena);
				return;
			}
			const float TrunkH = 2.3f * ScaleFactor;
			SpawnMeshBlock(FVector(X, Y, TrunkH * 50.0f), FVector(0.42f * ScaleFactor, 0.42f * ScaleFactor, TrunkH), CylinderMesh, DarkTimberMat, FRotator(4.0f, FMath::Fmod(FMath::Abs(X * 0.41f), 360.0f), 0.0f), bOutsideArena);
			SpawnMeshBlock(FVector(X - 45.0f * ScaleFactor, Y + 30.0f * ScaleFactor, 235.0f * ScaleFactor), FVector(2.8f * ScaleFactor, 2.4f * ScaleFactor, 1.35f * ScaleFactor), SphereMesh, MapleFoliageMat, FRotator::ZeroRotator, bOutsideArena);
			SpawnMeshBlock(FVector(X + 55.0f * ScaleFactor, Y - 35.0f * ScaleFactor, 255.0f * ScaleFactor), FVector(2.6f * ScaleFactor, 2.2f * ScaleFactor, 1.25f * ScaleFactor), SphereMesh, MapleFoliageMat, FRotator::ZeroRotator, bOutsideArena);
			SpawnMeshBlock(FVector(X, Y, 290.0f * ScaleFactor), FVector(2.4f * ScaleFactor, 2.4f * ScaleFactor, 1.20f * ScaleFactor), SphereMesh, MapleFoliageMat, FRotator::ZeroRotator, bOutsideArena);
		};

		auto SpawnPineTree = [&](float X, float Y, float ScaleFactor, bool bOutsideArena = true)
		{
			if (BlenderPineMesh)
			{
				SpawnMeshMultiMat(FVector(X, Y, 0.0f), FVector(ScaleFactor), BlenderPineMesh, { DarkTimberMat, PineFoliageMat }, FRotator(0.0f, FMath::Fmod(FMath::Abs(X * 0.37f + Y * 0.19f), 360.0f), 0.0f), bOutsideArena);
				return;
			}
			const float TrunkH = 2.4f * ScaleFactor;
			SpawnMeshBlock(FVector(X, Y, TrunkH * 50.0f), FVector(0.48f * ScaleFactor, 0.48f * ScaleFactor, TrunkH), CylinderMesh, DarkTimberMat, FRotator(0.0f, FMath::Fmod(FMath::Abs(X * 0.37f), 360.0f), 0.0f), bOutsideArena);
			SpawnMeshBlock(FVector(X, Y, 148.0f * ScaleFactor), FVector(3.8f * ScaleFactor, 3.8f * ScaleFactor, 1.05f * ScaleFactor), ConeMesh, PineFoliageMat, FRotator::ZeroRotator, bOutsideArena);
			SpawnMeshBlock(FVector(X, Y, 205.0f * ScaleFactor), FVector(3.1f * ScaleFactor, 3.1f * ScaleFactor, 0.95f * ScaleFactor), ConeMesh, PineFoliageMat, FRotator::ZeroRotator, bOutsideArena);
			SpawnMeshBlock(FVector(X, Y, 258.0f * ScaleFactor), FVector(2.3f * ScaleFactor, 2.3f * ScaleFactor, 0.85f * ScaleFactor), ConeMesh, PineFoliageMat, FRotator::ZeroRotator, bOutsideArena);
			SpawnMeshBlock(FVector(X, Y, 304.0f * ScaleFactor), FVector(1.4f * ScaleFactor, 1.4f * ScaleFactor, 0.72f * ScaleFactor), ConeMesh, PineFoliageMat, FRotator::ZeroRotator, bOutsideArena);
		};

		auto SpawnBambooCluster = [&](float CX, float CY, int32 Count)
		{
			for (int32 b = 0; b < Count; ++b)
			{
				const float Ang = (b * 2.3999f) + CX * 0.01f;
				const float Rad = 24.0f + (b % 4) * 28.0f;
				const float H = 3.8f + (b % 3) * 1.1f;
				const float LeanX = FMath::Sin(Ang) * 3.5f;
				const float LeanY = FMath::Cos(Ang) * 3.0f;
				SpawnMeshBlock(FVector(CX + FMath::Cos(Ang) * Rad, CY + FMath::Sin(Ang) * Rad, H * 50.0f), FVector(0.11f, 0.11f, H), CylinderMesh, BambooMat, FRotator(LeanX, 0.0f, LeanY), true);
			}
		};

		auto SpawnPagodaWing = [&](float X, float Y, float FacingYaw)
		{
			// Open-air Japanese pavilion with dark timber columns, weathered walls & overhanging upturned slate roofs
			SpawnMeshBlock(FVector(X, Y, 22.0f), FVector(4.4f, 6.2f, 0.44f), ChamferCubeMesh, IdolStoneMat);
			for (float dx : {-175.0f, 175.0f})
			{
				for (float dy : {-260.0f, 260.0f})
				{
					SpawnMeshBlock(FVector(X + dx, Y + dy, 210.0f), FVector(0.38f, 0.38f, 3.6f), CylinderMesh, DarkTimberMat);
				}
			}
			SpawnMeshBlock(FVector(X, Y, 185.0f), FVector(3.1f, 4.9f, 3.3f), CubeMesh, WallMat);
			// Lower overhanging tiered roof + ridge
			SpawnMeshBlock(FVector(X, Y, 382.0f), FVector(5.4f, 7.2f, 0.36f), ChamferCubeMesh, RoofSlateMat);
			SpawnMeshBlock(FVector(X, Y, 435.0f), FVector(4.2f, 5.8f, 0.72f), ConeMesh, RoofSlateMat, FRotator(0.0f, FacingYaw, 0.0f), true);
			SpawnMeshBlock(FVector(X, Y, 495.0f), FVector(2.8f, 3.8f, 0.65f), ConeMesh, RoofSlateMat, FRotator(0.0f, FacingYaw, 0.0f), true);
			SpawnMeshBlock(FVector(X, Y, 545.0f), FVector(0.28f, 0.28f, 0.42f), CylinderMesh, GoldTrimMat, FRotator::ZeroRotator, true);
		};

		// 1. Interconnected 5-Zone Ashina Temple Plateau (Shrine Approach -> Courtyard -> Cloister -> Torii -> Boss Sanctum)
		AddAshboundFloorSupport(World, FVector(-950, 0, -25), FVector(2250, 2200, 25));
		AddAshboundFloorSupport(World, FVector(1525, 0, -25), FVector(1025, 2200, 25));
		SpawnMeshBlock(FVector(-950.0f, 0.0f, -50.0f), FVector(45.0f, 44.0f, 1.0f), CubeMesh, FloorMat);
		SpawnMeshBlock(FVector(1525.0f, 0.0f, -50.0f), FVector(20.5f, 44.0f, 1.0f), CubeMesh, BossFloorMat);

		// Grand Ashina carved stone flagstone avenue from Shrine Approach -> Courtyard -> Torii -> Boss Sanctum
		for (int32 i = 0; i < 21; ++i)
		{
			const float TileX = -2550.0f + i * 215.0f;
			SpawnMeshBlock(FVector(TileX, 0.0f, 1.0f), FVector(1.90f, 4.4f, 0.04f), ChamferCubeMesh, PathStoneMat);
		}
		// Stone branch path to Sculptor's Idol shrine & side bamboo cloisters
		for (int32 j = 0; j < 3; ++j)
		{
			SpawnMeshBlock(FVector(-1420.0f, -110.0f - j * 95.0f, 1.0f), FVector(1.6f, 0.85f, 0.04f), ChamferCubeMesh, PathStoneMat);
		}
		for (int32 j = 0; j < 7; ++j)
		{
			SpawnMeshBlock(FVector(-820.0f, 380.0f + j * 155.0f, 1.0f), FVector(1.2f, 1.35f, 0.04f), ChamferCubeMesh, PathStoneMat);
			SpawnMeshBlock(FVector(-820.0f, -380.0f - j * 155.0f, 1.0f), FVector(1.2f, 1.35f, 0.04f), ChamferCubeMesh, PathStoneMat);
		}
		// Boss Sanctum perimeter stone inlay markers (flush +1.5cm)
		for (float OffsetY : {-620.0f, 620.0f})
		{
			SpawnMeshBlock(FVector(1050.0f, OffsetY, 1.5f), FVector(11.0f, 1.2f, 0.05f), ChamferCubeMesh, PathStoneMat);
		}

		// Elevated Side Stone Gallery & Bamboo Cloister Overlook (Y = -1480, Z = 175) with walkable ramp from courtyard
		SpawnMeshBlock(FVector(-980.0f, -1580.0f, 88.0f), FVector(14.0f, 4.2f, 1.75f), ChamferCubeMesh, IdolStoneMat);
		SpawnMeshBlock(FVector(-980.0f, -1580.0f, 180.0f), FVector(14.2f, 4.4f, 0.08f), ChamferCubeMesh, PathStoneMat);
		SpawnMeshBlock(FVector(-1780.0f, -1380.0f, 90.0f), FVector(3.8f, 2.2f, 1.80f), RampMesh, PathStoneMat, FRotator(0.0f, 0.0f, 0.0f));
		// Covered wooden engawa roof framing the south side cloister
		for (float rx : {-1480.0f, -1080.0f, -680.0f})
		{
			SpawnMeshBlock(FVector(rx, -1720.0f, 315.0f), FVector(0.28f, 0.28f, 2.75f), CylinderMesh, DarkTimberMat);
		}
		SpawnMeshBlock(FVector(-1080.0f, -1620.0f, 465.0f), FVector(11.5f, 3.6f, 0.26f), ChamferCubeMesh, RoofSlateMat, FRotator(0.0f, 0.0f, 8.0f), true);

		// North Bamboo Cloister Corridor & Stepping Garden (Y = +1480)
		SpawnMeshBlock(FVector(-980.0f, 1580.0f, 14.0f), FVector(13.5f, 4.2f, 0.28f), ChamferCubeMesh, IdolStoneMat);
		for (float bx : {-1520.0f, -1120.0f, -720.0f, -380.0f})
		{
			SpawnBambooCluster(bx, 1820.0f, 7);
			SpawnBambooCluster(bx, -1960.0f, 6);
		}
		SpawnBambooCluster(-2420.0f, -1120.0f, 8);
		SpawnBambooCluster(-2420.0f, 1120.0f, 8);

		// 2. Sculpted Low Courtyard Parapets + Corner Stone Bastions (framing wide twilight vista)
		auto SpawnBalustradeWall = [&](float CX, float CY, float LenX, float LenY)
		{
			SpawnMeshBlock(FVector(CX, CY, 92.5f), FVector(LenX, LenY, 1.85f), ChamferCubeMesh, WallMat);
			SpawnMeshBlock(FVector(CX, CY, 197.0f), FVector(LenX + 0.18f, LenY + 0.18f, 0.24f), ChamferCubeMesh, RoofSlateMat);
		};
		SpawnBalustradeWall(-3150.0f, 0.0f, 0.90f, 44.0f);
		SpawnBalustradeWall(2500.0f, 0.0f, 0.90f, 44.0f);
		SpawnBalustradeWall(-325.0f, -2150.0f, 57.0f, 0.90f);
		SpawnBalustradeWall(-325.0f, 2150.0f, 57.0f, 0.90f);
		// Rear Cliffside Shrine Entry Torii framing Zone 1 behind spawn
		if (BlenderToriiMesh)
		{
			SpawnMeshMultiMat(FVector(-2680.0f, 0.0f, 0.0f), FVector(0.82f), BlenderToriiMesh, { ToriiMat, RoofSlateMat, GoldTrimMat }, FRotator::ZeroRotator, true);
		}
		// Corner stone watch bastions
		for (float bx : {-3120.0f, 2470.0f})
		{
			for (float by : {-2120.0f, 2120.0f})
			{
				SpawnMeshBlock(FVector(bx, by, 135.0f), FVector(2.2f, 2.2f, 2.7f), ChamferCubeMesh, IdolStoneMat);
				SpawnMeshBlock(FVector(bx, by, 285.0f), FVector(2.8f, 2.8f, 0.5f), ConeMesh, RoofSlateMat, FRotator::ZeroRotator, true);
			}
		}

		// 3. Divider Wall (X = 0) with Flanking Pagoda Gatehouse Wings + Grand Blender Curved Myojin Torii Gate
		// Clear central passage Y in [-280..280] for ABossArenaGate!
		SpawnMeshBlock(FVector(0.0f, -1260.0f, 160.0f), FVector(1.0f, 18.0f, 3.2f), ChamferCubeMesh, WallMat);
		SpawnMeshBlock(FVector(0.0f, 1260.0f, 160.0f), FVector(1.0f, 18.0f, 3.2f), ChamferCubeMesh, WallMat);
		SpawnMeshBlock(FVector(0.0f, -1260.0f, 332.0f), FVector(1.5f, 18.4f, 0.28f), ChamferCubeMesh, RoofSlateMat);
		SpawnMeshBlock(FVector(0.0f, 1260.0f, 332.0f), FVector(1.5f, 18.4f, 0.28f), ChamferCubeMesh, RoofSlateMat);
		SpawnPagodaWing(0.0f, -1120.0f, 0.0f);
		SpawnPagodaWing(0.0f, 1120.0f, 0.0f);

		if (BlenderToriiMesh)
		{
			SpawnMeshMultiMat(FVector(0.0f, 0.0f, 0.0f), FVector(1.0f), BlenderToriiMesh, { ToriiMat, RoofSlateMat, GoldTrimMat }, FRotator::ZeroRotator, false);
		}
		else
		{
			for (float ty : {-345.0f, 345.0f})
			{
				SpawnMeshBlock(FVector(0.0f, ty, 30.0f), FVector(1.55f, 1.55f, 0.6f), CylinderMesh, IdolStoneMat);
				SpawnMeshBlock(FVector(0.0f, ty, 295.0f), FVector(1.15f, 1.15f, 5.4f), CylinderMesh, ToriiMat);
			}
			SpawnMeshBlock(FVector(0.0f, 0.0f, 430.0f), FVector(0.55f, 8.6f, 0.48f), ChamferCubeMesh, ToriiMat);
			SpawnMeshBlock(FVector(0.0f, 0.0f, 555.0f), FVector(1.15f, 9.8f, 0.65f), ChamferCubeMesh, ToriiMat);
			SpawnMeshBlock(FVector(0.0f, 0.0f, 595.0f), FVector(1.45f, 10.6f, 0.34f), ChamferCubeMesh, RoofSlateMat);
			SpawnMeshBlock(FVector(0.0f, 0.0f, 492.0f), FVector(0.55f, 0.72f, 0.85f), ChamferCubeMesh, GoldTrimMat, FRotator::ZeroRotator, true);
		}

		// 4. Grand Temple Main Hall (Hondo) backdrop behind Boss at X = 2120..2440
		SpawnMeshBlock(FVector(2220.0f, 0.0f, 28.0f), FVector(5.2f, 16.0f, 0.56f), ChamferCubeMesh, IdolStoneMat);
		SpawnMeshBlock(FVector(1940.0f, 0.0f, 12.0f), FVector(1.4f, 6.2f, 0.24f), ChamferCubeMesh, PathStoneMat);
		for (float py : {-560.0f, -260.0f, 260.0f, 560.0f})
		{
			SpawnMeshBlock(FVector(2040.0f, py, 240.0f), FVector(0.55f, 0.55f, 4.2f), CylinderMesh, ToriiMat);
		}
		SpawnMeshBlock(FVector(2260.0f, 0.0f, 260.0f), FVector(3.8f, 13.8f, 4.4f), CubeMesh, WallMat);
		SpawnMeshBlock(FVector(2160.0f, 0.0f, 510.0f), FVector(6.8f, 17.5f, 0.52f), ChamferCubeMesh, RoofSlateMat, FRotator::ZeroRotator, true);
		SpawnMeshBlock(FVector(2240.0f, 0.0f, 620.0f), FVector(5.5f, 14.5f, 1.45f), ConeMesh, RoofSlateMat, FRotator::ZeroRotator, true);
		SpawnMeshBlock(FVector(2240.0f, 0.0f, 708.0f), FVector(0.45f, 11.2f, 0.35f), ChamferCubeMesh, GoldTrimMat, FRotator::ZeroRotator, true);

		// 5. Timber Watchtowers supporting Grapple Points (seated roof beams + authentic lookout silhouette)
		auto SpawnWatchtower = [&](float X, float Y)
		{
			for (float dx : {-68.0f, 68.0f})
			{
				for (float dy : {-68.0f, 68.0f})
				{
					SpawnMeshBlock(FVector(X + dx, Y + dy, 285.0f), FVector(0.32f, 0.32f, 5.7f), CylinderMesh, DarkTimberMat);
				}
			}
			SpawnMeshBlock(FVector(X, Y, 475.0f), FVector(2.1f, 2.1f, 0.28f), ChamferCubeMesh, DarkTimberMat);
			SpawnMeshBlock(FVector(X, Y, 575.0f), FVector(2.4f, 2.4f, 0.22f), ChamferCubeMesh, DarkTimberMat);
			SpawnMeshBlock(FVector(X, Y, 610.0f), FVector(3.0f, 3.0f, 0.65f), ConeMesh, RoofSlateMat, FRotator::ZeroRotator, true);
			SpawnMeshBlock(FVector(X, Y, 442.0f), FVector(0.38f, 0.38f, 0.45f), CylinderMesh, LanternGlowMat, FRotator::ZeroRotator, true);
			SpawnWarmLight(FVector(X, Y, 435.0f), 11.0f, 750.0f, FColor(255, 168, 80));
		};
		SpawnWatchtower(-450.0f, -850.0f);
		SpawnWatchtower(650.0f, 850.0f);
		SpawnWatchtower(-1480.0f, 1050.0f);
		World->SpawnActor<AGrapplePoint>(FVector(-450.0f, -850.0f, 510.0f), FRotator::ZeroRotator);
		World->SpawnActor<AGrapplePoint>(FVector(650.0f, 850.0f, 510.0f), FRotator::ZeroRotator);
		World->SpawnActor<AGrapplePoint>(FVector(-1480.0f, 1050.0f, 510.0f), FRotator::ZeroRotator);
		World->SpawnActor<AGrapplePoint>(FVector(-980.0f, -1480.0f, 380.0f), FRotator::ZeroRotator);

		// 6. Sculptor's Idol Shrine Pavilion (Hokora) set clear of the left strafe lane so camera never clips a pillar
		SpawnMeshBlock(FVector(-1420.0f, -500.0f, 3.0f), FVector(2.4f, 2.4f, 0.08f), ChamferCubeMesh, PathStoneMat);
		SpawnMeshBlock(FVector(-1510.0f, -590.0f, 110.0f), FVector(0.28f, 0.28f, 2.2f), CylinderMesh, DarkTimberMat, FRotator::ZeroRotator, true);
		SpawnMeshBlock(FVector(-1510.0f, -410.0f, 110.0f), FVector(0.28f, 0.28f, 2.2f), CylinderMesh, DarkTimberMat, FRotator::ZeroRotator, true);
		SpawnMeshBlock(FVector(-1465.0f, -500.0f, 212.0f), FVector(2.2f, 2.5f, 0.18f), ChamferCubeMesh, DarkTimberMat, FRotator::ZeroRotator, true);
		SpawnMeshBlock(FVector(-1465.0f, -500.0f, 240.0f), FVector(2.8f, 3.0f, 0.46f), ConeMesh, RoofSlateMat, FRotator::ZeroRotator, true);
		SpawnWarmLight(FVector(-1410.0f, -500.0f, 125.0f), 18.0f, 700.0f, FColor(255, 138, 42));

		// 7. Carved Stone Toro Lanterns illuminating courtyard & boss sanctum
		SpawnToroLantern(-2200.0f, -260.0f, true);
		SpawnToroLantern(-2200.0f, 260.0f, true);
		SpawnToroLantern(-1220.0f, -260.0f, true);
		SpawnToroLantern(-1220.0f, 260.0f, true);
		SpawnToroLantern(-260.0f, -390.0f, true);
		SpawnToroLantern(-260.0f, 390.0f, true);
		SpawnToroLantern(320.0f, -440.0f, true);
		SpawnToroLantern(320.0f, 440.0f, true);
		SpawnToroLantern(1100.0f, -720.0f, true);
		SpawnToroLantern(1100.0f, 720.0f, true);
		SpawnToroLantern(1720.0f, -520.0f, true);
		SpawnToroLantern(1720.0f, 520.0f, true);

		// 8. Courtyard Boulders & Sculpted Autumn Maple / Cedar Pine Groves
		SpawnMeshBlock(FVector(-1720.0f, -920.0f, 45.0f), FVector(2.2f, 1.9f, 1.2f), SphereMesh, IdolStoneMat);
		SpawnMeshBlock(FVector(-1840.0f, 880.0f, 55.0f), FVector(2.5f, 2.2f, 1.4f), SphereMesh, IdolStoneMat);
		SpawnMeshBlock(FVector(1550.0f, -1350.0f, 65.0f), FVector(2.8f, 2.4f, 1.6f), SphereMesh, IdolStoneMat);
		SpawnPineTree(-1920.0f, -1250.0f, 1.35f, false);
		SpawnPineTree(-1960.0f, 1280.0f, 1.45f, false);
		SpawnMapleTree(-2350.0f, -720.0f, 1.25f, false);
		SpawnMapleTree(-2350.0f, 760.0f, 1.20f, false);
		SpawnMapleTree(-1580.0f, -740.0f, 1.15f, false);
		SpawnMapleTree(-820.0f, -1980.0f, 1.35f, true);
		SpawnMapleTree(-580.0f, 1920.0f, 1.35f, true);
		SpawnMapleTree(1650.0f, -1650.0f, 1.45f, false);
		SpawnMapleTree(1650.0f, 1650.0f, 1.40f, false);

		// Outer forest & broad rugged dark volcanic mountain ridges encircling the temple plateau
		for (int32 k = 0; k < 18; ++k)
		{
			const float AngleRad = FMath::DegreesToRadians(k * 20.0f);
			const float TreeDist = (k % 2 == 0) ? 2950.0f : 3350.0f;
			SpawnPineTree(FMath::Cos(AngleRad) * TreeDist, FMath::Sin(AngleRad) * TreeDist * 0.85f, 2.0f + (k % 3) * 0.45f, true);

			const float PeakDist = 8200.0f + (k % 3) * 1800.0f;
			const float RidgeWidth = 48.0f + (k % 4) * 14.0f;
			const float RidgeHeight = 16.0f + (k % 3) * 6.5f;
			const float PeakZ = 480.0f + (k % 3) * 260.0f;
			SpawnMeshBlock(
				FVector(FMath::Cos(AngleRad) * PeakDist, FMath::Sin(AngleRad) * PeakDist * 0.90f, PeakZ),
				FVector(RidgeWidth, RidgeWidth * 1.45f, RidgeHeight),
				ChamferCubeMesh,
				MountainMat,
				FRotator(16.0f, k * 20.0f + 35.0f, 10.0f),
				true);
		}

		// Player Start + Visible Sculptor's Idol (placed cleanly out of immediate enemy aggro range)
		World->SpawnActor<APlayerStart>(FVector(-1550.0f, 0.0f, 102.0f), FRotator::ZeroRotator);
		if (ASculptorsIdol* Idol = World->SpawnActor<ASculptorsIdol>(FVector(-1420.0f, -500.0f, 0.0f), FRotator::ZeroRotator))
		{
			if (Idol->GetIdolBaseMesh() && IdolStoneMat)
			{
				Idol->GetIdolBaseMesh()->SetMaterial(0, IdolStoneMat);
			}
			if (Idol->GetIdolPillarMesh() && IdolStoneMat)
			{
				Idol->GetIdolPillarMesh()->SetMaterial(0, IdolStoneMat);
			}
			if (Idol->GetIdolFlameMesh() && IdolEmberMat)
			{
				Idol->GetIdolFlameMesh()->SetMaterial(0, IdolEmberMat);
			}
		}

		if (DummyBP && DummyBP->GeneratedClass)
		{
			auto SpawnArchetype = [&](const FVector& Location, const FRotator& Rotation, ECombatAIStyle Style, int32 Seed)
			{
				AAshboundEnemy* Enemy = World->SpawnActor<AAshboundEnemy>(DummyBP->GeneratedClass, Location, Rotation);
				if (Enemy)
				{
					if (UCombatAIComponent* AI = Enemy->GetCombatAIComponent())
					{
						// The shared BP is also used by passive gauntlet dummies. These placed
						// actors are live encounters, so opt them into the weighted AI loop.
						AI->bIsFeelGauntletDummy = false;
						AI->bAwaitEncounterActivation = false;
						AI->CombatStyle = Style;
						AI->RandomSeed = Seed;
					}
				}
				return Enemy;
			};
			SpawnArchetype(FVector(-600.0f, -140.0f, 98.0f), FRotator(0.0f, 180.0f, 0.0f), ECombatAIStyle::Duelist, 1401);
			SpawnArchetype(FVector(-300.0f, 380.0f, 98.0f), FRotator(0.0f, 180.0f, 0.0f), ECombatAIStyle::Aggressor, 1402);
			SpawnArchetype(FVector(-960.0f, 1480.0f, 124.0f), FRotator(0.0f, -90.0f, 0.0f), ECombatAIStyle::Sentinel, 1403);
			SpawnArchetype(FVector(-980.0f, -1580.0f, 276.0f), FRotator(0.0f, 90.0f, 0.0f), ECombatAIStyle::Duelist, 1404);
		}

		// Boss + Linked Fog-Gate
		AAshboundBossCharacter* SpawnedBoss = nullptr;
		if (BossBP && BossBP->GeneratedClass)
		{
			SpawnedBoss = World->SpawnActor<AAshboundBossCharacter>(BossBP->GeneratedClass, FVector(1050.0f, 0.0f, 106.0f), FRotator(0.0f, 180.0f, 0.0f));
		}
		if (ABossArenaGate* Gate = World->SpawnActor<ABossArenaGate>(FVector(0.0f, 0.0f, 180.0f), FRotator::ZeroRotator))
		{
			Gate->SetLinkedBoss(SpawnedBoss);
		}

		// RecastNavMesh + NavMeshBoundsVolume covering full courtyard + arena
		if (ANavMeshBoundsVolume* NavVol = World->SpawnActor<ANavMeshBoundsVolume>(FVector(-320.0f, 0.0f, 180.0f), FRotator::ZeroRotator))
		{
			NavVol->Brush = NewObject<UModel>(NavVol, NAME_None, RF_Transactional);
			NavVol->Brush->Initialize(NavVol, true);
			UCubeBuilder* CubeBuilder = NewObject<UCubeBuilder>();
			CubeBuilder->X = 6200.0f;
			CubeBuilder->Y = 4600.0f;
			CubeBuilder->Z = 950.0f;
			CubeBuilder->Build(World, NavVol);
			NavVol->GetBrushComponent()->Brush = NavVol->Brush;
			NavVol->GetBrushComponent()->BuildSimpleBrushCollision();
			NavVol->GetBrushComponent()->UpdateBounds();
			NavVol->PostEditChange();
			if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
			{
				NavSys->OnNavigationBoundsUpdated(NavVol);
				NavSys->Tick(0.0f);
			}
			FNavigationSystem::Build(*World);
				for (TActorIterator<ARecastNavMesh> NavDataIt(World); NavDataIt; ++NavDataIt)
				{
					ConfigureRuntimeNavMesh(*NavDataIt);
				}
		}

		if (GameModeBP && GameModeBP->GeneratedClass && World->GetWorldSettings())
		{
			World->GetWorldSettings()->DefaultGameMode = GameModeBP->GeneratedClass;
		}

		FAssetRegistryModule::AssetCreated(World);
		SavePackageAsset(World);

		// Compact second playable environment: an intentionally authored greybox route
		// using the project's existing stone, timber, lantern and Torii assets.
		const FString TrialMapPath = TEXT("/Game/Ashbound/Maps/L_AshenPilgrimTrial");
		UPackage* TrialPackage = PreparePackage(TrialMapPath);
		UWorld* TrialWorld = TrialPackage
			? Cast<UWorld>(WorldFactory->FactoryCreateNew(UWorld::StaticClass(), TrialPackage, TEXT("L_AshenPilgrimTrial"), RF_Public | RF_Standalone, nullptr, GWarn))
			: nullptr;
		if (TrialWorld)
		{
			auto SpawnTrialBlock = [&](const FVector& Location, const FVector& Scale, UStaticMesh* MeshAsset,
				UMaterialInterface* Material, const FRotator& Rotation = FRotator::ZeroRotator, bool bNoCollision = false)
			{
				if (AStaticMeshActor* Block = TrialWorld->SpawnActor<AStaticMeshActor>(Location, Rotation))
				{
					Block->SetMobility(EComponentMobility::Movable);
					UStaticMeshComponent* Comp = Block->GetStaticMeshComponent();
					Comp->SetStaticMesh(MeshAsset);
					if (Material) { Comp->SetMaterial(0, Material); }
					if (bNoCollision) { Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
					Block->SetActorScale3D(Scale);
					Block->SetMobility(EComponentMobility::Static);
				}
			};

			AddAshboundFloorSupport(TrialWorld, FVector(0, 0, -25), FVector(1700, 1200, 25));
			SpawnTrialBlock(FVector(0.0f, 0.0f, -25.0f), FVector(34.0f, 24.0f, 0.5f), LoadOrNull<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube")), FloorMat, FRotator::ZeroRotator, true);
			SpawnTrialBlock(FVector(0.0f, 1220.0f, 105.0f), FVector(34.0f, 0.45f, 2.1f), ChamferCubeMesh, WallMat);
			SpawnTrialBlock(FVector(0.0f, -1220.0f, 105.0f), FVector(34.0f, 0.45f, 2.1f), ChamferCubeMesh, WallMat);
			for (int32 Tile = 0; Tile < 16; ++Tile)
			{
				const float X = -1420.0f + Tile * 180.0f;
				SpawnTrialBlock(FVector(X, 0.0f, 2.0f), FVector(0.72f, 3.7f, 0.025f), ChamferCubeMesh, PathStoneMat, FRotator(0.0f, 0.0f, 0.0f), true);
			}
			SpawnTrialBlock(FVector(250.0f, -360.0f, 65.0f), FVector(2.0f, 3.3f, 0.35f), CubeMesh, PathStoneMat, FRotator(0.0f, 0.0f, -14.0f));
			SpawnTrialBlock(FVector(390.0f, -510.0f, 102.0f), FVector(2.0f, 3.3f, 0.35f), CubeMesh, PathStoneMat, FRotator(0.0f, 0.0f, -14.0f));
			for (float X : { -820.0f, -250.0f, 350.0f, 880.0f })
			{
				for (float Side : { -820.0f, 820.0f })
				{
					SpawnTrialBlock(FVector(X, Side, 210.0f), FVector(0.42f, 0.42f, 4.2f), CylinderMesh, DarkTimberMat);
					SpawnTrialBlock(FVector(X, Side, 440.0f), FVector(1.2f, 1.2f, 0.22f), ChamferCubeMesh, RoofSlateMat, FRotator::ZeroRotator, true);
					if (APointLight* Lantern = TrialWorld->SpawnActor<APointLight>(FVector(X, Side, 230.0f), FRotator::ZeroRotator))
					{
						if (UPointLightComponent* PointLight = Cast<UPointLightComponent>(Lantern->GetLightComponent()))
						{
							PointLight->SetIntensity(380.0f);
							PointLight->SetAttenuationRadius(720.0f);
							PointLight->SetLightColor(FColor(255, 148, 70));
							PointLight->SetCastShadows(false);
						}
					}
				}
			}
			if (BlenderToriiMesh)
			{
				SpawnTrialBlock(FVector(-980.0f, 0.0f, 0.0f), FVector(0.68f), BlenderToriiMesh, ToriiMat);
				SpawnTrialBlock(FVector(900.0f, 0.0f, 0.0f), FVector(0.78f), BlenderToriiMesh, ToriiMat);
			}
			for (float X : { -720.0f, -130.0f, 450.0f, 1110.0f })
			{
				for (float Side : { -710.0f, 710.0f })
				{
					if (BlenderToroMesh)
					{
						SpawnTrialBlock(FVector(X, Side, 0.0f), FVector(0.40f), BlenderToroMesh, IdolStoneMat, FRotator::ZeroRotator, true);
					}
				}
			}

			if (ADirectionalLight* Sun = TrialWorld->SpawnActor<ADirectionalLight>(FVector(0.0f, 0.0f, 1200.0f), FRotator(-22.0f, -38.0f, 0.0f)))
			{
				Sun->GetLightComponent()->SetIntensity(1.55f);
				Sun->GetLightComponent()->SetLightColor(FColor(190, 194, 220));
			}
			if (ASkyLight* Sky = TrialWorld->SpawnActor<ASkyLight>(FVector(0.0f, 0.0f, 1000.0f), FRotator::ZeroRotator))
			{
				Sky->GetLightComponent()->SetIntensity(0.9f);
				Sky->GetLightComponent()->SetLightColor(FColor(100, 120, 176));
				Sky->GetLightComponent()->RecaptureSky();
			}
		if (AExponentialHeightFog* Fog = TrialWorld->SpawnActor<AExponentialHeightFog>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Fog->GetComponent()->FogDensity = 0.012f;
			Fog->GetComponent()->FogHeightFalloff = 0.22f;
			Fog->GetComponent()->StartDistance = 250.0f;
		}
			ConfigureAshboundTrialLighting(TrialWorld);

			TrialWorld->SpawnActor<APlayerStart>(FVector(-1440.0f, 0.0f, 104.0f), FRotator::ZeroRotator);
			if (ASculptorsIdol* TrialIdol = TrialWorld->SpawnActor<ASculptorsIdol>(FVector(-1230.0f, -470.0f, 0.0f), FRotator::ZeroRotator))
			{
				if (TrialIdol->GetIdolBaseMesh()) { TrialIdol->GetIdolBaseMesh()->SetMaterial(0, IdolStoneMat); }
				if (TrialIdol->GetIdolPillarMesh()) { TrialIdol->GetIdolPillarMesh()->SetMaterial(0, IdolStoneMat); }
				if (TrialIdol->GetIdolFlameMesh()) { TrialIdol->GetIdolFlameMesh()->SetMaterial(0, IdolEmberMat); }
			}
			auto SpawnTrialFoe = [&](const FVector& Location, ECombatAIStyle Style, int32 Seed)
			{
				AAshboundEnemy* Enemy = DummyBP && DummyBP->GeneratedClass
					? TrialWorld->SpawnActor<AAshboundEnemy>(DummyBP->GeneratedClass, Location, FRotator(0.0f, 180.0f, 0.0f))
					: nullptr;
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
			SpawnTrialFoe(FVector(-430.0f, 0.0f, 98.0f), ECombatAIStyle::Duelist, 2501);
			SpawnTrialFoe(FVector(120.0f, 0.0f, 98.0f), ECombatAIStyle::Aggressor, 2502);
			SpawnTrialFoe(FVector(450.0f, 600.0f, 98.0f), ECombatAIStyle::Sentinel, 2503);
			if (AAshboundExplorationReward* Cache = TrialWorld->SpawnActor<AAshboundExplorationReward>(FVector(420.0f, -650.0f, 70.0f), FRotator::ZeroRotator))
			{
				Cache->Tags.AddUnique(TEXT("OptionalPilgrimCache"));
			}
			TrialWorld->SpawnActor<AGrapplePoint>(FVector(500.0f, 600.0f, 510.0f), FRotator::ZeroRotator);
			AAshboundBossCharacter* TrialBoss = BossBP && BossBP->GeneratedClass
				? TrialWorld->SpawnActor<AAshboundBossCharacter>(BossBP->GeneratedClass, FVector(1330.0f, 0.0f, 106.0f), FRotator(0.0f, 180.0f, 0.0f))
				: nullptr;
			if (TrialBoss && TrialBoss->GetCombatAIComponent())
			{
				TrialBoss->GetCombatAIComponent()->bAwaitEncounterActivation = true;
			}
			if (ABossArenaGate* TrialGate = TrialWorld->SpawnActor<ABossArenaGate>(FVector(880.0f, 0.0f, 180.0f), FRotator::ZeroRotator))
			{
				TrialGate->SetLinkedBoss(TrialBoss);
			}
			if (ANavMeshBoundsVolume* NavVol = TrialWorld->SpawnActor<ANavMeshBoundsVolume>(FVector(0.0f, 0.0f, 180.0f), FRotator::ZeroRotator))
			{
				NavVol->Brush = NewObject<UModel>(NavVol, NAME_None, RF_Transactional);
				NavVol->Brush->Initialize(NavVol, true);
				UCubeBuilder* CubeBuilder = NewObject<UCubeBuilder>();
				CubeBuilder->X = 4200.0f;
				CubeBuilder->Y = 3000.0f;
				CubeBuilder->Z = 1000.0f;
				CubeBuilder->Build(TrialWorld, NavVol);
				NavVol->GetBrushComponent()->Brush = NavVol->Brush;
				NavVol->GetBrushComponent()->BuildSimpleBrushCollision();
				NavVol->GetBrushComponent()->UpdateBounds();
				NavVol->PostEditChange();
				if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(TrialWorld))
				{
					NavSys->OnNavigationBoundsUpdated(NavVol);
					NavSys->Tick(0.0f);
				}
				FNavigationSystem::Build(*TrialWorld);
				for (TActorIterator<ARecastNavMesh> NavDataIt(TrialWorld); NavDataIt; ++NavDataIt)
				{
					ConfigureRuntimeNavMesh(*NavDataIt);
				}
			}
			if (GameModeBP && GameModeBP->GeneratedClass && TrialWorld->GetWorldSettings())
			{
				TrialWorld->GetWorldSettings()->DefaultGameMode = GameModeBP->GeneratedClass;
			}
			FAssetRegistryModule::AssetCreated(TrialWorld);
			if (!SavePackageAsset(TrialWorld))
			{
				UE_LOG(LogAshboundSetup, Error, TEXT("Failed to save L_AshenPilgrimTrial."));
			}
			else
			{
				UE_LOG(LogAshboundSetup, Log, TEXT("Created L_AshenPilgrimTrial with a 3-archetype teaching route, side cache, Sculptor's Idol and Sevarog gate."));
			}
			TrialWorld->DestroyWorld(false);
		}
		else
		{
			UE_LOG(LogAshboundSetup, Error, TEXT("Could not create L_AshenPilgrimTrial world."));
		}
		World->DestroyWorld(false);
	}

	void UpdateAttackDataCsv(const TMap<FString, UAnimMontage*>& Montages, const TMap<FString, FVector4>& TimingOverrides = {})
	{
		const FString CsvPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Data/DT_AttackData.csv"));
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *CsvPath) || Lines.Num() <= 1)
		{
			return;
		}

		TMap<FString, FString> AttackToMontageName = {
			{ TEXT("Player_Light_1"), TEXT("AM_Player_Light_1") },
			{ TEXT("Player_Light_2"), TEXT("AM_Player_Light_2") },
			{ TEXT("Player_Light_3"), TEXT("AM_Player_Light_3") },
			{ TEXT("Player_Light_4"), TEXT("AM_Player_Light_4") },
			{ TEXT("Player_SprintSlash"), TEXT("AM_Player_SprintSlash") },
			{ TEXT("Player_CombatArt_Whirlwind"), TEXT("AM_Player_Whirlwind") },
			{ TEXT("Player_ChargedThrust"), TEXT("AM_Player_ChargedThrust") },
			{ TEXT("Player_HeavyAttack"), TEXT("AM_Player_HeavyAttack") },
			{ TEXT("Player_ChargeAttack"), TEXT("AM_Player_ChargeAttack") },
			{ TEXT("Player_JumpKick"), TEXT("AM_Player_JumpKick") },
			{ TEXT("Enemy_Slash_1"), TEXT("AM_Enemy_Slash_1") },
			{ TEXT("Enemy_Slash_2"), TEXT("AM_Enemy_Slash_2") },
			{ TEXT("Boss_Combo_1"), TEXT("AM_Boss_Combo_1") },
			{ TEXT("Boss_Combo_2"), TEXT("AM_Boss_Combo_2") },
			{ TEXT("Boss_DelayedStrike"), TEXT("AM_Boss_DelayedStrike") },
			{ TEXT("Boss_PerilousThrust"), TEXT("AM_Boss_PerilousThrust") },
			{ TEXT("Boss_PerilousSweep"), TEXT("AM_Boss_PerilousSweep") },
			{ TEXT("Boss_FastFlurry_1"), TEXT("AM_Boss_FastFlurry_1") },
			{ TEXT("Boss_FastFlurry_2"), TEXT("AM_Boss_FastFlurry_2") },
			{ TEXT("Boss_FastFlurry_3"), TEXT("AM_Boss_FastFlurry_3") },
			{ TEXT("Boss_RollCatch_Cleaver"), TEXT("AM_Boss_RollCatch_Cleaver") },
			{ TEXT("Boss_HeavyOverhead"), TEXT("AM_Boss_HeavyOverhead") },
			{ TEXT("Boss_AerialSlam"), TEXT("AM_Boss_AerialSlam") }
		};

		for (int32 i = 1; i < Lines.Num(); ++i)
		{
			FString RowId;
			if (!Lines[i].Split(TEXT(","), &RowId, nullptr))
			{
				continue;
			}
			const FString* MontageKey = AttackToMontageName.Find(RowId);
			if (!MontageKey)
			{
				continue;
			}
			if (UAnimMontage* M = Montages.FindRef(*MontageKey))
			{
				const FString AssetRef = FString::Printf(TEXT("\"%s\""), *M->GetPathName());
				TArray<FString> Cols;
				Lines[i].ParseIntoArray(Cols, TEXT(","), false);
				if (Cols.Num() >= 8)
				{
					Cols[2] = AssetRef;
					if (const FVector4* T = TimingOverrides.Find(RowId))
					{
						Cols[4] = FString::Printf(TEXT("%.2f"), T->X); // PlayRate
						Cols[5] = FString::Printf(TEXT("%.3f"), T->Y); // StartupSec
						Cols[6] = FString::Printf(TEXT("%.3f"), T->Z); // TrackingWindowSec
						Cols[7] = FString::Printf(TEXT("%.3f"), T->W); // CommitPointSec
					}
					Lines[i] = FString::Join(Cols, TEXT(","));
				}
			}
		}

		if (!FFileHelper::SaveStringArrayToFile(Lines, *CsvPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			UE_LOG(LogAshboundSetup, Error, TEXT("Failed to save updated %s"), *CsvPath);
		}
	}
}

UAshboundSetupCommandlet::UAshboundSetupCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UAshboundSetupCommandlet::Main(const FString& Params)
{
	UE_LOG(LogAshboundSetup, Log, TEXT("=== Starting Ashbound Automated UE5.9 Asset Setup ==="));

	if (!EnsureMannyWeaponSockets())
	{
		return 1;
	}

	USkeleton* MannySkeleton = LoadOrNull<USkeleton>(TEXT("/Game/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin"));
	USkeletalMesh* MannyMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	USkeletalMesh* QuinnMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"));

	UStaticMesh* KatanaMesh = CreateKatanaMeshAsset();
	UStaticMesh* SayaMesh = nullptr;
	UStaticMesh* SedgeHatMesh = nullptr;
	UStaticMesh* KabutoMesh = nullptr;
	UStaticMesh* HeadbandMesh = nullptr;
	UStaticMesh* SodeMesh = nullptr;
	UStaticMesh* ScarfMesh = nullptr;
	UStaticMesh* MantleMesh = nullptr;
	CreateSamuraiGearMeshes(SayaMesh, SedgeHatMesh, KabutoMesh, HeadbandMesh, SodeMesh, ScarfMesh, MantleMesh);

	TMap<FString, USoundWave*> Sounds;
	ImportAudioAssets(Sounds);

	UNiagaraSystem* DeflectVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst.DirectionalBurst"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_DeflectSpark"), true);
	UNiagaraSystem* BlockVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight.DirectionalBurstLightweight"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_BlockSpark"), true);
	UNiagaraSystem* FleshVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight.DirectionalBurstLightweight"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_FleshHit"), true);
	UNiagaraSystem* DeathblowVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/SimpleExplosion.SimpleExplosion"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_Deathblow"), true);
	UNiagaraSystem* FlameVentVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst.DirectionalBurst"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_FlameVent"), true);
	UNiagaraSystem* FirecrackerVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight.DirectionalBurstLightweight"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_Firecracker"), true);
	UNiagaraSystem* ParryGlintVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight.DirectionalBurstLightweight"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_ParryGlint"), true);
	UNiagaraSystem* PerilousGlintVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight.DirectionalBurstLightweight"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_PerilousGlint"), true);

	UMaterial* GoldSparkMat = CreateParticleMaterial(TEXT("M_VFX_GoldSpark"), FLinearColor(4.2f, 2.2f, 0.22f), 3.0f);
	UMaterial* SilverBlockMat = CreateParticleMaterial(TEXT("M_VFX_SilverBlock"), FLinearColor(1.4f, 1.5f, 1.8f), 2.8f);
	UMaterial* BloodCrimsonMat = CreateParticleMaterial(TEXT("M_VFX_BloodCrimson"), FLinearColor(3.8f, 0.14f, 0.10f), 2.6f);
	UMaterial* FlameFireMat = CreateParticleMaterial(TEXT("M_VFX_FlameFire"), FLinearColor(4.5f, 1.15f, 0.08f), 2.4f);
	UMaterial* FlashWhiteGoldMat = CreateParticleMaterial(TEXT("M_VFX_Firecracker"), FLinearColor(3.6f, 2.8f, 1.4f), 3.0f);
	UMaterial* PerilousRedMat = CreateParticleMaterial(TEXT("M_VFX_PerilousRed"), FLinearColor(5.5f, 0.14f, 0.10f), 3.2f);

	CustomizeNiagaraSystem(DeflectVFX, GoldSparkMat, false);
	CustomizeNiagaraSystem(BlockVFX, SilverBlockMat, true);
	CustomizeNiagaraSystem(FleshVFX, BloodCrimsonMat, true);
	CustomizeNiagaraSystem(DeathblowVFX, BloodCrimsonMat, true);
	CustomizeNiagaraSystem(FlameVentVFX, FlameFireMat, true);
	CustomizeNiagaraSystem(FirecrackerVFX, FlashWhiteGoldMat, true);
	CustomizeNiagaraSystem(ParryGlintVFX, GoldSparkMat, true);
	CustomizeNiagaraSystem(PerilousGlintVFX, PerilousRedMat, true);

	TMap<FString, UAnimSequence*> RetargetedAnims;
	ImportAndRetargetMixamoPack(RetargetedAnims);

	// Distinct, crisp single-peak Mixamo clips synced to real measured hand_r velocity peaks (unscaled seconds; RateScale=1.0f for attack montages).
	const TArray<FMontageBuildSpec> MontageSpecs = {
		{ TEXT("AM_Player_Light_1"), TEXT("Combo1"), TEXT("Player_Light_1"), 1.55f, 0.54f, 0.36f, 0.48f, EPerilousType::None, true, true, false, false, TEXT("ss_slash"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01") },
		{ TEXT("AM_Player_Light_2"), TEXT("Combo2"), TEXT("Player_Light_2"), 1.55f, 0.53f, 0.35f, 0.47f, EPerilousType::None, true, true, false, false, TEXT("ss_slash__5_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02") },
		{ TEXT("AM_Player_Light_3"), TEXT("Combo3"), TEXT("Player_Light_3"), 1.45f, 0.54f, 0.36f, 0.48f, EPerilousType::None, true, true, false, false, TEXT("ss_attack__2_1"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03") },
		{ TEXT("AM_Player_Light_4"), TEXT("Combo4"), TEXT("Player_Light_4"), 1.50f, 0.72f, 0.48f, 0.64f, EPerilousType::None, true, true, false, false, TEXT("ss_slash__3_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Player_SprintSlash"), TEXT("SprintSlash"), TEXT("Player_SprintSlash"), 1.35f, 0.37f, 0.24f, 0.32f, EPerilousType::None, true, true, false, false, TEXT("ss_attack__4_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02") },
		{ TEXT("AM_Player_Whirlwind"), TEXT("Whirlwind"), TEXT("Player_CombatArt_Whirlwind"), 1.40f, 0.92f, 0.60f, 0.82f, EPerilousType::None, true, false, false, false, TEXT("gs_high_spin_attack"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03") },
		{ TEXT("AM_Player_ChargedThrust"), TEXT("Thrust"), TEXT("Player_ChargedThrust"), 1.25f, 0.38f, 0.26f, 0.33f, EPerilousType::None, true, true, false, false, TEXT("gs_attack"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Player_JumpKick"), TEXT("JumpKick"), TEXT("Player_JumpKick"), 1.25f, 0.12f, 0.08f, 0.10f, EPerilousType::None, true, false, false, false, TEXT("ss_kick"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Jump.MM_Jump") },
		{ TEXT("AM_Enemy_Slash_1"), TEXT("Slash1"), TEXT("Enemy_Slash_1"), 1.00f, 0.46f, 0.30f, 0.40f, EPerilousType::None, true, false, false, false, TEXT("gs_slash"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01") },
		{ TEXT("AM_Enemy_Slash_2"), TEXT("Slash2"), TEXT("Enemy_Slash_2"), 1.05f, 0.43f, 0.28f, 0.37f, EPerilousType::None, true, false, false, false, TEXT("gs_slash__5_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02") },
		{ TEXT("AM_Boss_Combo_1"), TEXT("BossCombo1"), TEXT("Boss_Combo_1"), 1.15f, 0.68f, 0.44f, 0.60f, EPerilousType::None, true, false, false, false, TEXT("ss_attack__3_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01") },
		{ TEXT("AM_Boss_Combo_2"), TEXT("BossCombo2"), TEXT("Boss_Combo_2"), 1.15f, 0.65f, 0.42f, 0.57f, EPerilousType::None, true, false, false, false, TEXT("gs_slash__4_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03") },
		{ TEXT("AM_Boss_DelayedStrike"), TEXT("Delayed"), TEXT("Boss_DelayedStrike"), 1.15f, 0.96f, 0.64f, 0.86f, EPerilousType::None, true, false, false, false, TEXT("gs_jump_attack"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Boss_PerilousThrust"), TEXT("Thrust"), TEXT("Boss_PerilousThrust"), 0.80f, 0.38f, 0.26f, 0.33f, EPerilousType::Thrust, true, false, false, false, TEXT("ss_attack__4_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Boss_PerilousSweep"), TEXT("Sweep"), TEXT("Boss_PerilousSweep"), 1.25f, 1.16f, 0.72f, 1.02f, EPerilousType::Sweep, true, false, false, false, TEXT("ss_slash__4_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02") },
		{ TEXT("AM_Dodge"), NAME_None, NAME_None, 1.45f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, true, false, TEXT(""), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash") },
		{ TEXT("AM_HealDrink"), NAME_None, NAME_None, 1.25f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("ss_casting__2_"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/MM_Rifle_Reload.MM_Rifle_Reload") },
		{ TEXT("AM_HitReact"), NAME_None, NAME_None, 1.15f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("ss_impact"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01") },
		{ TEXT("AM_DeflectRecoil"), NAME_None, NAME_None, 1.15f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("gs_impact__2_"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Med_01.MM_HitReact_Front_Med_01") },
		{ TEXT("AM_ParrySuccess"), NAME_None, NAME_None, 1.35f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("gs_blocking"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01") },
		{ TEXT("AM_PostureBroken"), NAME_None, NAME_None, 0.90f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("gs_impact__4_"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Hvy_01.MM_HitReact_Front_Hvy_01") },
		{ TEXT("AM_Deathblow_Attacker"), NAME_None, TEXT("Player_ChargedThrust"), 1.25f, 0.36f, 0.24f, 0.30f, EPerilousType::None, false, false, false, true, TEXT("gs_attack"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Deathblow_Victim"), NAME_None, NAME_None, 1.00f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("two_handed_sword_death__2_"), TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01") },
		{ TEXT("AM_Death"), NAME_None, NAME_None, 1.00f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("two_handed_sword_death"), TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01") },
		{ TEXT("AM_ProstheticCast"), NAME_None, NAME_None, 1.35f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("spell_cast"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01") }
	};

	TMap<FString, UAnimMontage*> CreatedMontages;
	for (const FMontageBuildSpec& Spec : MontageSpecs)
	{
		if (UAnimMontage* M = BuildMontageWithNotifies(Spec, MannySkeleton, MannyMesh, RetargetedAnims))
		{
			CreatedMontages.Add(Spec.MontageName, M);
		}
	}
	UpdateAttackDataCsv(CreatedMontages);

	UBlendSpace* SwordLocomotionBS = CreateSwordLocomotionBlendSpace(MannySkeleton, MannyMesh, RetargetedAnims);
	UAnimBlueprint* AshboundABP = CreateAshboundAnimBlueprint(MannySkeleton, MannyMesh, SwordLocomotionBS, RetargetedAnims);
	USkeletalMesh* Ch24Mesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/Ashbound/Mixamo/Ch24_nonPBR.Ch24_nonPBR"));
	UAnimBlueprint* Ch24RetargetABP = CreateCh24RetargetAnimBP(Ch24Mesh);
	const FString TexSrcDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("SourceArt/Textures"));
	UTexture2D* Ch24DiffTex = ImportTexturePng(TexSrcDir / TEXT("T_Ch24_Diffuse.png"), TEXT("T_Ch24_Diffuse"), false, false);
	UTexture2D* Ch24NormTex = ImportTexturePng(TexSrcDir / TEXT("T_Ch24_Normal.png"), TEXT("T_Ch24_Normal"), true, false);
	UTexture2D* Ch24RoughTex = ImportTexturePng(TexSrcDir / TEXT("T_Ch24_Roughness.png"), TEXT("T_Ch24_Roughness"), false, true);
	UMaterial* ShinobiHumanMat = CreateCh24HumanMaterial(TEXT("M_ShinobiHuman"), Ch24DiffTex, Ch24NormTex, Ch24RoughTex, FLinearColor(0.95f, 0.96f, 1.05f));
	UMaterial* SamuraiHumanMat = CreateCh24HumanMaterial(TEXT("M_SamuraiHuman"), Ch24DiffTex, Ch24NormTex, Ch24RoughTex, FLinearColor(0.96f, 0.88f, 0.72f));
	UMaterial* BossHumanMat = CreateCh24HumanMaterial(TEXT("M_BossHuman"), Ch24DiffTex, Ch24NormTex, Ch24RoughTex, FLinearColor(1.30f, 0.56f, 0.52f));
	UCombatFeedbackDataAsset* FeedbackDA = CreateFeedbackDataAsset(
		Sounds, CreatedMontages,
		DeflectVFX, BlockVFX, FleshVFX, DeathblowVFX,
		FlameVentVFX, FirecrackerVFX, ParryGlintVFX, PerilousGlintVFX);

	UMaterial* ShinobiClothMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_ShinobiCloth"), FLinearColor(0.05f, 0.06f, 0.11f), 0.78f, 0.08f);
	UMaterial* ShinobiArmorMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_ShinobiArmor"), FLinearColor(0.10f, 0.11f, 0.14f), 0.34f, 0.80f);
	UMaterial* SamuraiClothMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_SamuraiCloth"), FLinearColor(0.12f, 0.13f, 0.11f), 0.80f, 0.08f);
	UMaterial* SamuraiArmorMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_SamuraiArmor"), FLinearColor(0.22f, 0.18f, 0.14f), 0.38f, 0.74f);
	UMaterial* BossClothMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_BossCloth"), FLinearColor(0.04f, 0.04f, 0.06f), 0.48f, 0.35f);
	UMaterial* BossArmorMat = CreatePbrMaterial(TEXT("/Game/Ashbound/Materials"), TEXT("M_BossArmor"), FLinearColor(0.28f, 0.03f, 0.03f), 0.28f, 0.84f, FLinearColor(0.03f, 0.005f, 0.005f));

	TMap<FString, UInputAction*> CustomActions;
	UInputMappingContext* AshboundIMC = nullptr;
	CreateEnhancedInputAssets(CustomActions, AshboundIMC);

	UWidgetBlueprint* HudWidgetBP = CreateHudWidgetBlueprint();

	// === Optional Paragon: Greystone Player Hero Integration (auto-activates when /Game/ParagonGreystone is installed) ===
	USkeletalMesh* GreystoneMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone.Greystone"));
	USkeleton* GreystoneSkel = GreystoneMesh ? GreystoneMesh->GetSkeleton() : nullptr;
	UAnimBlueprint* GreystoneABP = nullptr;
	UCombatFeedbackDataAsset* GreystoneFeedbackDA = nullptr;
	TMap<FString, FVector4> CsvTimingOverrides;
	if (GreystoneMesh && GreystoneSkel)
	{
		UE_LOG(LogAshboundSetup, Log, TEXT("Found Paragon: Greystone! Wiring studio-mocap broadsword hero..."));
		auto LoadGSAnim = [](const TCHAR* Name) -> UAnimSequence*
		{
			return LoadOrNull<UAnimSequence>(FString::Printf(TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations/%s.%s"), Name, Name));
		};
		UBlendSpace* GreystoneBS = CreateParagonLocomotionBlendSpace(
			TEXT("/Game/Ashbound/Animations/Greystone"),
			TEXT("BS_Greystone_Locomotion"),
			GreystoneSkel,
			GreystoneMesh,
			LoadGSAnim(TEXT("Idle")),
			LoadGSAnim(TEXT("Jog_Fwd")),
			LoadGSAnim(TEXT("Jog_Bwd")),
			LoadGSAnim(TEXT("Jog_Left")),
			LoadGSAnim(TEXT("Jog_Right")),
			LoadGSAnim(TEXT("TravelMode_Fwd")),
			LoadGSAnim(TEXT("TravelMode_Bwd")),
			LoadGSAnim(TEXT("TravelMode_Left")),
			LoadGSAnim(TEXT("TravelMode_Right")));
		GreystoneABP = CreateParagonAnimBlueprint(
			TEXT("/Game/Ashbound/Animations/Greystone"),
			TEXT("ABP_Greystone"),
			GreystoneSkel,
			GreystoneMesh,
			GreystoneBS,
			LoadGSAnim(TEXT("Jump_Fall")),
			LoadGSAnim(TEXT("Death")));

		const FString GSMontageDir = TEXT("/Game/Ashbound/Animations/Montages/Greystone");
		auto BuildGSMontage = [&](const FString& Name, FName Section, FName AttackId, float PlayRate, float Startup, float Track, float Commit, bool bTrace, bool bCombo, bool bIFrames, bool bCollapse, UAnimSequence* Seq) -> UAnimMontage*
		{
			FMontageBuildSpec Spec{ Name, Section, AttackId, PlayRate, Startup, Track, Commit, EPerilousType::None, bTrace, bCombo, bIFrames, bCollapse, TEXT(""), TEXT("") };
			return BuildMontageFromDirectSequence(GSMontageDir, Spec, GreystoneSkel, GreystoneMesh, Seq);
		};

		// Exact sword_top velocity peaks measured via Saved/analyze_gs_moveset.py
		if (UAnimMontage* M = BuildGSMontage(TEXT("AM_GS_Light_1"), TEXT("Combo1"), TEXT("Player_Light_1"), 1.05f, 0.283f, 0.21f, 0.24f, true, true, false, false, LoadGSAnim(TEXT("Attack_A_Med"))))
		{
			CreatedMontages.Add(TEXT("AM_Player_Light_1"), M);
			CsvTimingOverrides.Add(TEXT("Player_Light_1"), FVector4(1.05f, 0.283f, 0.21f, 0.24f));
		}
		if (UAnimMontage* M = BuildGSMontage(TEXT("AM_GS_Light_2"), TEXT("Combo2"), TEXT("Player_Light_2"), 1.20f, 0.267f, 0.20f, 0.23f, true, true, false, false, LoadGSAnim(TEXT("Attack_B_Med"))))
		{
			CreatedMontages.Add(TEXT("AM_Player_Light_2"), M);
			CsvTimingOverrides.Add(TEXT("Player_Light_2"), FVector4(1.20f, 0.267f, 0.20f, 0.23f));
		}
		if (UAnimMontage* M = BuildGSMontage(TEXT("AM_GS_Light_3"), TEXT("Combo3"), TEXT("Player_Light_3"), 1.35f, 0.283f, 0.21f, 0.24f, true, true, false, false, LoadGSAnim(TEXT("Attack_C_Med"))))
		{
			CreatedMontages.Add(TEXT("AM_Player_Light_3"), M);
			CsvTimingOverrides.Add(TEXT("Player_Light_3"), FVector4(1.35f, 0.283f, 0.21f, 0.24f));
		}
		if (UAnimMontage* M = BuildGSMontage(TEXT("AM_GS_Light_4"), TEXT("Combo4"), TEXT("Player_Light_4"), 0.95f, 0.267f, 0.20f, 0.23f, true, true, false, false, LoadGSAnim(TEXT("Attack_D_Med"))))
		{
			CreatedMontages.Add(TEXT("AM_Player_Light_4"), M);
			CsvTimingOverrides.Add(TEXT("Player_Light_4"), FVector4(0.95f, 0.267f, 0.20f, 0.23f));
		}
		if (UAnimMontage* M = BuildGSMontage(TEXT("AM_GS_HeavyAttack"), TEXT("Heavy"), TEXT("Player_HeavyAttack"), 1.15f, 0.404f, 0.30f, 0.36f, true, true, false, false, LoadGSAnim(TEXT("Attack_PrimaryA"))))
		{
			CreatedMontages.Add(TEXT("AM_Player_HeavyAttack"), M);
			CsvTimingOverrides.Add(TEXT("Player_HeavyAttack"), FVector4(1.15f, 0.404f, 0.30f, 0.36f));
		}
		if (UAnimMontage* M = BuildGSMontage(TEXT("AM_GS_ChargeAttack"), TEXT("Charge"), TEXT("Player_ChargeAttack"), 1.10f, 0.917f, 0.65f, 0.80f, true, false, false, false, LoadGSAnim(TEXT("Ability_R"))))
		{
			CreatedMontages.Add(TEXT("AM_Player_ChargeAttack"), M);
			CsvTimingOverrides.Add(TEXT("Player_ChargeAttack"), FVector4(1.10f, 0.917f, 0.65f, 0.80f));
		}
		UAnimSequence* MixamoSlideAttack = LoadOrNull<UAnimSequence>(TEXT("/Game/Ashbound/Animations/Greystone/Mixamo/GS_AS_MX_GS_SlideAttack.GS_AS_MX_GS_SlideAttack"));
		UAnimSequence* MixamoHighSpin = LoadOrNull<UAnimSequence>(TEXT("/Game/Ashbound/Animations/Greystone/Mixamo/GS_AS_MX_GS_HighSpinAttack.GS_AS_MX_GS_HighSpinAttack"));
		UAnimSequence* MixamoJumpAttack = LoadOrNull<UAnimSequence>(TEXT("/Game/Ashbound/Animations/Greystone/Mixamo/GS_AS_MX_GS_JumpAttack.GS_AS_MX_GS_JumpAttack"));

		if (UAnimMontage* M = BuildGSMontage(
			TEXT("AM_GS_SprintSlash"), TEXT("SprintSlash"), TEXT("Player_SprintSlash"),
			MixamoSlideAttack ? 1.55f : 1.20f,
			MixamoSlideAttack ? 1.400f : 0.444f,
			MixamoSlideAttack ? 0.90f : 0.30f,
			MixamoSlideAttack ? 1.15f : 0.38f,
			true, true, false, false,
			MixamoSlideAttack ? MixamoSlideAttack : LoadGSAnim(TEXT("Attack_PrimaryA"))))
		{
			CreatedMontages.Add(TEXT("AM_Player_SprintSlash"), M);
			CsvTimingOverrides.Add(TEXT("Player_SprintSlash"),
				MixamoSlideAttack ? FVector4(1.55f, 1.400f, 0.90f, 1.15f) : FVector4(1.20f, 0.444f, 0.30f, 0.38f));
		}
		if (UAnimMontage* M = BuildGSMontage(
			TEXT("AM_GS_Whirlwind"), TEXT("Whirlwind"), TEXT("Player_CombatArt_Whirlwind"),
			MixamoHighSpin ? 1.15f : 1.05f,
			MixamoHighSpin ? 0.422f : 0.591f,
			MixamoHighSpin ? 0.30f : 0.42f,
			MixamoHighSpin ? 0.36f : 0.52f,
			true, false, false, false,
			MixamoHighSpin ? MixamoHighSpin : LoadGSAnim(TEXT("Ability_E"))))
		{
			CreatedMontages.Add(TEXT("AM_Player_Whirlwind"), M);
			CsvTimingOverrides.Add(TEXT("Player_CombatArt_Whirlwind"),
				MixamoHighSpin ? FVector4(1.15f, 0.422f, 0.30f, 0.36f) : FVector4(1.05f, 0.591f, 0.42f, 0.52f));
		}
		if (UAnimMontage* M = BuildGSMontage(
			TEXT("AM_GS_ChargedThrust"), TEXT("Thrust"), TEXT("Player_ChargedThrust"),
			MixamoJumpAttack ? 1.45f : 1.25f,
			MixamoJumpAttack ? 1.184f : 0.684f,
			MixamoJumpAttack ? 0.78f : 0.48f,
			MixamoJumpAttack ? 0.98f : 0.60f,
			true, true, false, false,
			MixamoJumpAttack ? MixamoJumpAttack : LoadGSAnim(TEXT("Attack_PrimaryC"))))
		{
			CreatedMontages.Add(TEXT("AM_Player_ChargedThrust"), M);
			CsvTimingOverrides.Add(TEXT("Player_ChargedThrust"),
				MixamoJumpAttack ? FVector4(1.45f, 1.184f, 0.78f, 0.98f) : FVector4(1.25f, 0.684f, 0.48f, 0.60f));
		}
		UAnimMontage* GSJumpKick = BuildGSMontage(TEXT("AM_GS_JumpKick"), TEXT("JumpKick"), TEXT("Player_JumpKick"), 1.05f, 0.284f, 0.18f, 0.24f, true, false, false, false, LoadGSAnim(TEXT("Jump_Melee")));
		if (GSJumpKick)
		{
			CreatedMontages.Add(TEXT("AM_Player_JumpKick"), GSJumpKick);
			CsvTimingOverrides.Add(TEXT("Player_JumpKick"), FVector4(1.05f, 0.284f, 0.18f, 0.24f));
		}

		UAnimSequence* GSDodgeSeq = RetargetUEFNGroundRoll(
			GreystoneMesh,
			TEXT("Greystone"),
			TEXT("/Game/Ashbound/Animations/Greystone"));
		const float GSDodgeRate = GSDodgeSeq ? 1.85f : 1.35f;
		if (!GSDodgeSeq)
		{
			GSDodgeSeq = RetargetSingleMannyClip(
				TEXT("MM_Dash"),
				LoadOrNull<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash")),
				MannyMesh,
				GreystoneMesh,
				TEXT("Greystone"),
				TEXT("/Game/Ashbound/Animations/Greystone"));
		}
		if (!GSDodgeSeq)
		{
			GSDodgeSeq = LoadGSAnim(TEXT("Jump_Start"));
		}

		TMap<FString, UAnimMontage*> GSOverrides;
		GSOverrides.Add(TEXT("Dodge"), BuildGSMontage(TEXT("AM_GS_Dodge"), NAME_None, NAME_None, GSDodgeRate, 0.0f, 0.0f, 0.0f, false, false, true, false, GSDodgeSeq));
		GSOverrides.Add(TEXT("HealDrink"), BuildGSMontage(TEXT("AM_GS_HealDrink"), NAME_None, NAME_None, 1.25f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadGSAnim(TEXT("Cast"))));
		GSOverrides.Add(TEXT("HitReact"), BuildGSMontage(TEXT("AM_GS_HitReact"), NAME_None, NAME_None, 1.15f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadGSAnim(TEXT("HitReact_Front"))));
		GSOverrides.Add(TEXT("DeflectRecoil"), BuildGSMontage(TEXT("AM_GS_DeflectRecoil"), NAME_None, NAME_None, 1.20f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadGSAnim(TEXT("Deflect_InPlace"))));
		GSOverrides.Add(TEXT("ParrySuccess"), BuildGSMontage(TEXT("AM_GS_ParrySuccess"), NAME_None, NAME_None, 1.30f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadGSAnim(TEXT("Deflect_InPlace"))));
		GSOverrides.Add(TEXT("PostureBroken"), BuildGSMontage(TEXT("AM_GS_PostureBroken"), NAME_None, NAME_None, 1.00f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadGSAnim(TEXT("Stun_Start"))));
		GSOverrides.Add(TEXT("DeathblowAttacker"), BuildGSMontage(TEXT("AM_GS_Deathblow_Attacker"), NAME_None, TEXT("Player_ChargedThrust"), 1.25f, 0.684f, 0.48f, 0.60f, false, false, false, true, LoadGSAnim(TEXT("Attack_PrimaryC"))));
		GSOverrides.Add(TEXT("DeathblowVictim"), BuildGSMontage(TEXT("AM_GS_Deathblow_Victim"), NAME_None, NAME_None, 1.00f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadGSAnim(TEXT("Death"))));
		GSOverrides.Add(TEXT("Death"), BuildGSMontage(TEXT("AM_GS_Death"), NAME_None, NAME_None, 1.00f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadGSAnim(TEXT("Death"))));
		GSOverrides.Add(TEXT("JumpKick"), GSJumpKick);
		GSOverrides.Add(TEXT("ProstheticCast"), BuildGSMontage(TEXT("AM_GS_ProstheticCast"), NAME_None, NAME_None, 1.35f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadGSAnim(TEXT("CardCast"))));

		GreystoneFeedbackDA = CreateCharacterFeedbackAsset(TEXT("DA_GreystoneFeedback"), FeedbackDA, GSOverrides);
		UpdateAttackDataCsv(CreatedMontages, CsvTimingOverrides);
	}

	// === Optional Paragon: Kwang Courtyard Enemies (auto-activates when /Game/ParagonKwang is installed) ===
	USkeletalMesh* KwangMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Skins/Tier2/Kwang_Manbun_Zombie/Meshes/KwangFrostwalker.KwangFrostwalker"));
	if (!KwangMesh)
	{
		KwangMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Meshes/KwangAlbino.KwangAlbino"));
	}
	USkeleton* KwangSkel = KwangMesh ? KwangMesh->GetSkeleton() : nullptr;
	UAnimBlueprint* KwangABP = nullptr;
	UCombatFeedbackDataAsset* KwangFeedbackDA = nullptr;
	if (KwangMesh && KwangSkel)
	{
		UE_LOG(LogAshboundSetup, Log, TEXT("Found Paragon: Kwang (%s)! Wiring armored undead samurai courtyard enemies..."), *KwangMesh->GetName());
		auto LoadKWAnim = [](const TCHAR* Name) -> UAnimSequence*
		{
			return LoadOrNull<UAnimSequence>(FString::Printf(TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Animations/%s.%s"), Name, Name));
		};
		UBlendSpace* KwangBS = CreateParagonLocomotionBlendSpace(
			TEXT("/Game/Ashbound/Animations/Kwang"),
			TEXT("BS_Kwang_Locomotion"),
			KwangSkel,
			KwangMesh,
			LoadKWAnim(TEXT("Idle")),
			LoadKWAnim(TEXT("Jog_Fwd")),
			LoadKWAnim(TEXT("Jog_Bwd")),
			LoadKWAnim(TEXT("Jog_Left")),
			LoadKWAnim(TEXT("Jog_Right")),
			LoadKWAnim(TEXT("Jog_Fwd")),
			LoadKWAnim(TEXT("Jog_Bwd")),
			LoadKWAnim(TEXT("Jog_Left")),
			LoadKWAnim(TEXT("Jog_Right")));
		KwangABP = CreateParagonAnimBlueprint(
			TEXT("/Game/Ashbound/Animations/Kwang"),
			TEXT("ABP_Kwang"),
			KwangSkel,
			KwangMesh,
			KwangBS,
			LoadKWAnim(TEXT("Jump_TravelMode_Apex")),
			LoadKWAnim(TEXT("Death_Bwd")));

		const FString KWMontageDir = TEXT("/Game/Ashbound/Animations/Montages/Kwang");
		auto BuildKWMontage = [&](const FString& Name, FName Section, FName AttackId, float PlayRate, float Startup, float Track, float Commit, bool bTrace, bool bCombo, bool bIFrames, bool bCollapse, UAnimSequence* Seq) -> UAnimMontage*
		{
			FMontageBuildSpec Spec{ Name, Section, AttackId, PlayRate, Startup, Track, Commit, EPerilousType::None, bTrace, bCombo, bIFrames, bCollapse, TEXT(""), TEXT("") };
			return BuildMontageFromDirectSequence(KWMontageDir, Spec, KwangSkel, KwangMesh, Seq);
		};

		// Exact weapon_r velocity peaks measured via Saved/analyze_kwang_and_map.py
		if (UAnimMontage* M = BuildKWMontage(TEXT("AM_KW_Slash_1"), TEXT("Slash1"), TEXT("Enemy_Slash_1"), 0.85f, 0.222f, 0.16f, 0.19f, true, false, false, false, LoadKWAnim(TEXT("PrimaryAttack_A_Slow"))))
		{
			CreatedMontages.Add(TEXT("AM_Enemy_Slash_1"), M);
			CsvTimingOverrides.Add(TEXT("Enemy_Slash_1"), FVector4(0.85f, 0.222f, 0.16f, 0.19f));
		}
		if (UAnimMontage* M = BuildKWMontage(TEXT("AM_KW_Slash_2"), TEXT("Slash2"), TEXT("Enemy_Slash_2"), 0.85f, 0.204f, 0.15f, 0.18f, true, false, false, false, LoadKWAnim(TEXT("PrimaryAttack_C_Slow"))))
		{
			CreatedMontages.Add(TEXT("AM_Enemy_Slash_2"), M);
			CsvTimingOverrides.Add(TEXT("Enemy_Slash_2"), FVector4(0.85f, 0.204f, 0.15f, 0.18f));
		}

		TMap<FString, UAnimMontage*> KWOverrides;
		KWOverrides.Add(TEXT("Dodge"), BuildKWMontage(TEXT("AM_KW_Dodge"), NAME_None, NAME_None, 1.15f, 0.0f, 0.0f, 0.0f, false, false, true, false, LoadKWAnim(TEXT("Jump_Start"))));
		KWOverrides.Add(TEXT("HealDrink"), BuildKWMontage(TEXT("AM_KW_HealDrink"), NAME_None, NAME_None, 1.10f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadKWAnim(TEXT("Ability_RMB"))));
		KWOverrides.Add(TEXT("HitReact"), BuildKWMontage(TEXT("AM_KW_HitReact"), NAME_None, NAME_None, 1.15f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadKWAnim(TEXT("Hitreact_Fwd"))));
		KWOverrides.Add(TEXT("DeflectRecoil"), BuildKWMontage(TEXT("AM_KW_DeflectRecoil"), NAME_None, NAME_None, 1.15f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadKWAnim(TEXT("Hitreact_Bwd"))));
		KWOverrides.Add(TEXT("ParrySuccess"), BuildKWMontage(TEXT("AM_KW_ParrySuccess"), NAME_None, NAME_None, 1.15f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadKWAnim(TEXT("Hitreact_Left"))));
		KWOverrides.Add(TEXT("PostureBroken"), BuildKWMontage(TEXT("AM_KW_PostureBroken"), NAME_None, NAME_None, 1.00f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadKWAnim(TEXT("Stun_Start"))));
		KWOverrides.Add(TEXT("DeathblowAttacker"), BuildKWMontage(TEXT("AM_KW_Deathblow_Attacker"), NAME_None, NAME_None, 1.10f, 0.133f, 0.10f, 0.12f, false, false, false, true, LoadKWAnim(TEXT("Ability_R"))));
		KWOverrides.Add(TEXT("DeathblowVictim"), BuildKWMontage(TEXT("AM_KW_Deathblow_Victim"), NAME_None, NAME_None, 1.00f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadKWAnim(TEXT("Death_Bwd"))));
		KWOverrides.Add(TEXT("Death"), BuildKWMontage(TEXT("AM_KW_Death"), NAME_None, NAME_None, 1.00f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadKWAnim(TEXT("Death_Bwd"))));
		KWOverrides.Add(TEXT("JumpKick"), BuildKWMontage(TEXT("AM_KW_JumpKick"), NAME_None, NAME_None, 1.00f, 0.225f, 0.16f, 0.19f, false, false, false, false, LoadKWAnim(TEXT("PrimaryAttack_Air"))));
		KWOverrides.Add(TEXT("ProstheticCast"), BuildKWMontage(TEXT("AM_KW_ProstheticCast"), NAME_None, NAME_None, 1.15f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadKWAnim(TEXT("Ability_RMB"))));

		KwangFeedbackDA = CreateCharacterFeedbackAsset(TEXT("DA_KwangFeedback"), FeedbackDA, KWOverrides);
		UpdateAttackDataCsv(CreatedMontages, CsvTimingOverrides);
	}

	// Create Blueprints: Player, Dummy, Boss, Controller, GameMode
	UBlueprint* PlayerBP = CreateSubclassBlueprint(TEXT("/Game/Ashbound/Blueprints/BP_AshboundPlayer"), AAshboundCharacter::StaticClass());
	if (PlayerBP && PlayerBP->GeneratedClass)
	{
		if (AAshboundCharacter* PlayerCDO = Cast<AAshboundCharacter>(PlayerBP->GeneratedClass->GetDefaultObject()))
		{
			if (GreystoneMesh && GreystoneABP && GreystoneABP->GeneratedClass && PlayerCDO->GetMesh())
			{
				PlayerCDO->GetMesh()->SetSkeletalMesh(GreystoneMesh);
				PlayerCDO->GetMesh()->EmptyOverrideMaterials();
				PlayerCDO->GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
				PlayerCDO->GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
				PlayerCDO->GetMesh()->SetHiddenInGame(false, false);
				PlayerCDO->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				PlayerCDO->GetMesh()->SetAnimInstanceClass(GreystoneABP->GeneratedClass);

				// Greystone brings his own sculpted broadsword, shield, cape, hair, armor, and face scan.
				if (PlayerCDO->GetVisualBodyMesh())
				{
					PlayerCDO->GetVisualBodyMesh()->SetSkeletalMesh(nullptr);
					PlayerCDO->GetVisualBodyMesh()->SetHiddenInGame(true, true);
					PlayerCDO->GetVisualBodyMesh()->SetVisibility(false, true);
				}
				for (UStaticMeshComponent* LegacyGear : { PlayerCDO->GetKatanaMeshComponent(), PlayerCDO->GetScabbardMeshComponent(), PlayerCDO->GetHeadgearMeshComponent(), PlayerCDO->GetBackGearMeshComponent(), PlayerCDO->GetLeftPauldronComponent(), PlayerCDO->GetRightPauldronComponent() })
				{
					if (LegacyGear)
					{
						LegacyGear->SetStaticMesh(nullptr);
						LegacyGear->SetHiddenInGame(true, true);
						LegacyGear->SetVisibility(false, true);
					}
				}
				if (UWeaponTraceComponent* WT = PlayerCDO->GetWeaponTraceComponent())
				{
					WT->BaseSocketName = TEXT("FX_Sword_Bottom");
					WT->TipSocketName = TEXT("FX_Sword_Top");
					WT->FallbackBladeLength = 120.0f;
				}
				if (PlayerCDO->GetCombatStateComponent())
				{
					PlayerCDO->GetCombatStateComponent()->FeedbackData = GreystoneFeedbackDA ? GreystoneFeedbackDA : FeedbackDA;
				}
			}
			else
			{
				if (PlayerCDO->GetMesh())
				{
					PlayerCDO->GetMesh()->SetHiddenInGame(false, false);
					PlayerCDO->GetMesh()->SetVisibility(true, false);
				}
				if (PlayerCDO->GetVisualBodyMesh())
				{
					PlayerCDO->GetVisualBodyMesh()->SetSkeletalMesh(nullptr);
					PlayerCDO->GetVisualBodyMesh()->SetHiddenInGame(true, true);
					PlayerCDO->GetVisualBodyMesh()->SetVisibility(false, true);
				}
				for (UStaticMeshComponent* LegacyGear : { PlayerCDO->GetKatanaMeshComponent(), PlayerCDO->GetScabbardMeshComponent(), PlayerCDO->GetHeadgearMeshComponent(), PlayerCDO->GetBackGearMeshComponent(), PlayerCDO->GetLeftPauldronComponent(), PlayerCDO->GetRightPauldronComponent() })
				{
					if (LegacyGear)
					{
						LegacyGear->SetHiddenInGame(false, false);
						LegacyGear->SetVisibility(true, false);
					}
				}
				if (UWeaponTraceComponent* WT = PlayerCDO->GetWeaponTraceComponent())
				{
					WT->BaseSocketName = TEXT("weapon_base");
					WT->TipSocketName = TEXT("weapon_tip");
					WT->FallbackBladeLength = 105.0f;
				}
				if (MannyMesh && PlayerCDO->GetMesh())
				{
					PlayerCDO->GetMesh()->SetSkeletalMesh(MannyMesh);
					PlayerCDO->GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
					PlayerCDO->GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
					PlayerCDO->GetMesh()->SetMaterial(0, ShinobiClothMat);
					PlayerCDO->GetMesh()->SetMaterial(1, ShinobiArmorMat);
					if (AshboundABP && AshboundABP->GeneratedClass)
					{
						PlayerCDO->GetMesh()->SetAnimInstanceClass(AshboundABP->GeneratedClass);
					}
					if (Ch24Mesh && Ch24RetargetABP && Ch24RetargetABP->GeneratedClass && PlayerCDO->GetVisualBodyMesh())
					{
						PlayerCDO->GetMesh()->SetHiddenInGame(true, false);
						PlayerCDO->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
						PlayerCDO->GetVisualBodyMesh()->SetSkeletalMesh(Ch24Mesh);
						PlayerCDO->GetVisualBodyMesh()->SetAnimInstanceClass(Ch24RetargetABP->GeneratedClass);
						PlayerCDO->GetVisualBodyMesh()->SetRelativeLocation(FVector::ZeroVector);
						PlayerCDO->GetVisualBodyMesh()->SetRelativeRotation(FRotator::ZeroRotator);
						PlayerCDO->GetVisualBodyMesh()->SetHiddenInGame(false, false);
						if (ShinobiHumanMat) PlayerCDO->GetVisualBodyMesh()->SetMaterial(0, ShinobiHumanMat);
					}
				}
				if (KatanaMesh && PlayerCDO->GetKatanaMeshComponent())
				{
					PlayerCDO->GetKatanaMeshComponent()->SetStaticMesh(KatanaMesh);
				}
				if (SayaMesh && PlayerCDO->GetScabbardMeshComponent())
				{
					PlayerCDO->GetScabbardMeshComponent()->SetStaticMesh(SayaMesh);
					PlayerCDO->GetScabbardMeshComponent()->SetRelativeLocation(FVector(2.0f, 10.3f, 14.1f));
					PlayerCDO->GetScabbardMeshComponent()->SetRelativeRotation(FRotator(-67.34f, -90.24f, 40.0f));
				}
				UStaticMesh* BlenderScarf = LoadOrNull<UStaticMesh>(TEXT("/Game/Ashbound/Meshes/Blender/SM_ShinobiScarf.SM_ShinobiScarf"));
				UStaticMesh* BlenderBand = LoadOrNull<UStaticMesh>(TEXT("/Game/Ashbound/Meshes/Blender/SM_ShinobiHeadband.SM_ShinobiHeadband"));
				UMaterial* ScarfRedMatRef = LoadOrNull<UMaterial>(TEXT("/Game/Ashbound/Materials/M_ScarfCrimson.M_ScarfCrimson"));
				const FRotator HeadGearRot = FRotator(FQuat(FRotator(-82.26f, -111.66f, 99.76f)) * FQuat(FRotator(0.0f, 90.0f, 0.0f)));
				const FRotator SpineGearRot = FRotator(FQuat(FRotator(-67.31f, -94.99f, 88.00f)) * FQuat(FRotator(0.0f, 90.0f, 0.0f)));
				if ((BlenderBand || HeadbandMesh) && PlayerCDO->GetHeadgearMeshComponent())
				{
					PlayerCDO->GetHeadgearMeshComponent()->SetStaticMesh(BlenderBand ? BlenderBand : HeadbandMesh);
					PlayerCDO->GetHeadgearMeshComponent()->SetRelativeLocation(FVector(6.9f, -1.5f, -0.1f));
					PlayerCDO->GetHeadgearMeshComponent()->SetRelativeRotation(BlenderBand ? HeadGearRot : FRotator(-82.26f, -111.66f, 99.76f));
					if (BlenderBand && ScarfRedMatRef) PlayerCDO->GetHeadgearMeshComponent()->SetMaterial(0, ScarfRedMatRef);
				}
				if ((BlenderScarf || ScarfMesh) && PlayerCDO->GetBackGearMeshComponent())
				{
					PlayerCDO->GetBackGearMeshComponent()->SetStaticMesh(BlenderScarf ? BlenderScarf : ScarfMesh);
					PlayerCDO->GetBackGearMeshComponent()->SetRelativeLocation(FVector(19.8f, -2.4f, 0.2f));
					PlayerCDO->GetBackGearMeshComponent()->SetRelativeRotation(BlenderScarf ? SpineGearRot : FRotator(-67.31f, -94.99f, 88.00f));
					if (BlenderScarf && ScarfRedMatRef) PlayerCDO->GetBackGearMeshComponent()->SetMaterial(0, ScarfRedMatRef);
				}
				if (SodeMesh && PlayerCDO->GetLeftPauldronComponent())
				{
					PlayerCDO->GetLeftPauldronComponent()->SetStaticMesh(SodeMesh);
					PlayerCDO->GetLeftPauldronComponent()->SetRelativeLocation(FVector(-5.6f, 2.9f, -3.5f));
					PlayerCDO->GetLeftPauldronComponent()->SetRelativeRotation(FRotator(47.13f, -64.01f, -71.26f));
					PlayerCDO->GetLeftPauldronComponent()->SetRelativeScale3D(FVector(0.92f));
				}
				if (SodeMesh && PlayerCDO->GetRightPauldronComponent())
				{
					PlayerCDO->GetRightPauldronComponent()->SetStaticMesh(SodeMesh);
					PlayerCDO->GetRightPauldronComponent()->SetRelativeLocation(FVector(4.9f, 0.5f, 5.3f));
					PlayerCDO->GetRightPauldronComponent()->SetRelativeRotation(FRotator(77.82f, -25.73f, 140.00f));
					PlayerCDO->GetRightPauldronComponent()->SetRelativeScale3D(FVector(0.92f));
				}
				if (PlayerCDO->GetCombatStateComponent())
				{
					PlayerCDO->GetCombatStateComponent()->FeedbackData = FeedbackDA;
				}
			}

			SetObjectPropertyByName(PlayerCDO, TEXT("MoveAction"), LoadOrNull<UInputAction>(TEXT("/Game/Input/Actions/IA_Move.IA_Move")));
			SetObjectPropertyByName(PlayerCDO, TEXT("LookAction"), LoadOrNull<UInputAction>(TEXT("/Game/Input/Actions/IA_Look.IA_Look")));
			SetObjectPropertyByName(PlayerCDO, TEXT("MouseLookAction"), LoadOrNull<UInputAction>(TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook")));
			SetObjectPropertyByName(PlayerCDO, TEXT("JumpAction"), LoadOrNull<UInputAction>(TEXT("/Game/Input/Actions/IA_Jump.IA_Jump")));
			SetObjectPropertyByName(PlayerCDO, TEXT("AttackAction"), CustomActions.FindRef(TEXT("IA_Attack")));
			SetObjectPropertyByName(PlayerCDO, TEXT("ChargedAttackAction"), CustomActions.FindRef(TEXT("IA_ChargedAttack")));
			SetObjectPropertyByName(PlayerCDO, TEXT("GuardAction"), CustomActions.FindRef(TEXT("IA_Guard")));
			SetObjectPropertyByName(PlayerCDO, TEXT("DodgeAction"), CustomActions.FindRef(TEXT("IA_Dodge")));
			SetObjectPropertyByName(PlayerCDO, TEXT("SprintAction"), CustomActions.FindRef(TEXT("IA_Sprint")));
			SetObjectPropertyByName(PlayerCDO, TEXT("LockOnAction"), CustomActions.FindRef(TEXT("IA_LockOn")));
			SetObjectPropertyByName(PlayerCDO, TEXT("SwitchTargetAction"), CustomActions.FindRef(TEXT("IA_SwitchTarget")));
			SetObjectPropertyByName(PlayerCDO, TEXT("HealAction"), CustomActions.FindRef(TEXT("IA_Heal")));
			SetObjectPropertyByName(PlayerCDO, TEXT("InteractAction"), CustomActions.FindRef(TEXT("IA_Interact")));
			SetObjectPropertyByName(PlayerCDO, TEXT("ProstheticAction"), CustomActions.FindRef(TEXT("IA_Prosthetic")));
			SetObjectPropertyByName(PlayerCDO, TEXT("CycleProstheticAction"), CustomActions.FindRef(TEXT("IA_CycleProsthetic")));
			SetObjectPropertyByName(PlayerCDO, TEXT("CombatArtAction"), CustomActions.FindRef(TEXT("IA_CombatArt")));
			SetObjectPropertyByName(PlayerCDO, TEXT("GrappleAction"), CustomActions.FindRef(TEXT("IA_Grapple")));
		}
		FKismetEditorUtilities::CompileBlueprint(PlayerBP);
		SavePackageAsset(PlayerBP);
	}

	auto ConfigureEnemyBP = [&](const FString& Path, UClass* BaseClass, USkeletalMesh* MeshToUse, bool bIsDummy, UMaterialInterface* BodyMat, UMaterialInterface* ArmorMat) -> UBlueprint*
	{
		UBlueprint* BP = CreateSubclassBlueprint(Path, BaseClass);
		if (BP && BP->GeneratedClass)
		{
			if (AAshboundEnemy* CDO = Cast<AAshboundEnemy>(BP->GeneratedClass->GetDefaultObject()))
			{
				if (MeshToUse && CDO->GetMesh())
				{
					CDO->GetMesh()->SetSkeletalMesh(MeshToUse);
					CDO->GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, bIsDummy ? -96.0f : -104.0f));
					CDO->GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
					if (BodyMat)
					{
						CDO->GetMesh()->SetMaterial(0, BodyMat);
					}
					if (ArmorMat)
					{
						CDO->GetMesh()->SetMaterial(1, ArmorMat);
					}
					if (AshboundABP && AshboundABP->GeneratedClass)
					{
						CDO->GetMesh()->SetAnimInstanceClass(AshboundABP->GeneratedClass);
					}
					if (Ch24Mesh && Ch24RetargetABP && Ch24RetargetABP->GeneratedClass && CDO->GetVisualBodyMesh())
					{
						CDO->GetMesh()->SetHiddenInGame(true, false);
						CDO->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
						CDO->GetVisualBodyMesh()->SetSkeletalMesh(Ch24Mesh);
						CDO->GetVisualBodyMesh()->SetAnimInstanceClass(Ch24RetargetABP->GeneratedClass);
						CDO->GetVisualBodyMesh()->SetRelativeLocation(FVector::ZeroVector);
						CDO->GetVisualBodyMesh()->SetRelativeRotation(FRotator::ZeroRotator);
						CDO->GetVisualBodyMesh()->SetHiddenInGame(false, false);
						UMaterial* HumanMat = bIsDummy ? SamuraiHumanMat : BossHumanMat;
						if (HumanMat) CDO->GetVisualBodyMesh()->SetMaterial(0, HumanMat);
					}
				}
				if (KatanaMesh && CDO->GetKatanaMeshComponent())
				{
					CDO->GetKatanaMeshComponent()->SetStaticMesh(KatanaMesh);
				}
				if (SayaMesh && CDO->GetScabbardMeshComponent())
				{
					CDO->GetScabbardMeshComponent()->SetStaticMesh(SayaMesh);
					CDO->GetScabbardMeshComponent()->SetRelativeLocation(FVector(2.0f, 10.3f, 14.1f));
					CDO->GetScabbardMeshComponent()->SetRelativeRotation(FRotator(-67.34f, -90.24f, 40.0f));
				}
				if (UStaticMeshComponent* HeadComp = CDO->GetHeadgearMeshComponent())
				{
					UStaticMesh* BlenderHat = LoadOrNull<UStaticMesh>(TEXT("/Game/Ashbound/Meshes/Blender/SM_SedgeHat.SM_SedgeHat"));
					UStaticMesh* BlenderKabuto = LoadOrNull<UStaticMesh>(TEXT("/Game/Ashbound/Meshes/Blender/SM_KabutoHelmet.SM_KabutoHelmet"));
					UMaterial* BambooMatRef = LoadOrNull<UMaterial>(TEXT("/Game/Ashbound/Materials/M_BambooStraw.M_BambooStraw"));
					const FRotator EnemyHeadRot = FRotator(FQuat(FRotator(-82.26f, -111.66f, 99.76f)) * FQuat(FRotator(0.0f, 90.0f, 0.0f)));
					UStaticMesh* ChosenHead = bIsDummy ? (BlenderHat ? BlenderHat : SedgeHatMesh) : (BlenderKabuto ? BlenderKabuto : KabutoMesh);
					const bool bUsingBlender = bIsDummy ? (BlenderHat != nullptr) : (BlenderKabuto != nullptr);
					HeadComp->SetStaticMesh(ChosenHead);
					HeadComp->SetRelativeLocation(bIsDummy ? FVector(12.2f, -2.6f, -0.2f) : FVector(5.9f, -1.3f, -0.1f));
					HeadComp->SetRelativeRotation(bUsingBlender ? EnemyHeadRot : FRotator(-82.26f, -111.66f, 99.76f));
					if (bIsDummy && bUsingBlender && BambooMatRef) HeadComp->SetMaterial(0, BambooMatRef);
					if (!bIsDummy && bUsingBlender && ArmorMat) HeadComp->SetMaterial(0, ArmorMat);
				}
				if (UStaticMeshComponent* BackComp = CDO->GetBackGearMeshComponent())
				{
					if (!bIsDummy && MantleMesh)
					{
						BackComp->SetStaticMesh(MantleMesh);
						BackComp->SetRelativeLocation(FVector(9.7f, -3.0f, 0.9f));
						BackComp->SetRelativeRotation(FRotator(-67.31f, -94.99f, 88.00f));
					}
					else
					{
						BackComp->SetStaticMesh(nullptr);
					}
				}
				if (SodeMesh && CDO->GetLeftPauldronComponent())
				{
					CDO->GetLeftPauldronComponent()->SetStaticMesh(SodeMesh);
					CDO->GetLeftPauldronComponent()->SetRelativeLocation(FVector(-5.6f, 2.9f, -3.5f));
					CDO->GetLeftPauldronComponent()->SetRelativeRotation(FRotator(47.13f, -64.01f, -71.26f));
					CDO->GetLeftPauldronComponent()->SetRelativeScale3D(bIsDummy ? FVector(1.0f) : FVector(1.22f));
					if (ArmorMat) CDO->GetLeftPauldronComponent()->SetMaterial(0, ArmorMat);
				}
				if (SodeMesh && CDO->GetRightPauldronComponent())
				{
					CDO->GetRightPauldronComponent()->SetStaticMesh(SodeMesh);
					CDO->GetRightPauldronComponent()->SetRelativeLocation(FVector(4.9f, 0.5f, 5.3f));
					CDO->GetRightPauldronComponent()->SetRelativeRotation(FRotator(77.82f, -25.73f, 140.00f));
					CDO->GetRightPauldronComponent()->SetRelativeScale3D(bIsDummy ? FVector(1.0f) : FVector(1.22f));
					if (ArmorMat) CDO->GetRightPauldronComponent()->SetMaterial(0, ArmorMat);
				}
				if (CDO->GetCombatStateComponent())
				{
					CDO->GetCombatStateComponent()->FeedbackData = FeedbackDA;
				}
				if (CDO->GetCombatAIComponent())
				{
					CDO->GetCombatAIComponent()->bIsFeelGauntletDummy = bIsDummy;
				}
			}
			FKismetEditorUtilities::CompileBlueprint(BP);
			SavePackageAsset(BP);
		}
		return BP;
	};

	UBlueprint* DummyBP = CreateSubclassBlueprint(TEXT("/Game/Ashbound/Blueprints/BP_AshboundDummy"), AAshboundEnemy::StaticClass());
	if (KwangMesh && KwangABP && KwangABP->GeneratedClass && DummyBP && DummyBP->GeneratedClass)
	{
		if (AAshboundEnemy* DummyCDO = Cast<AAshboundEnemy>(DummyBP->GeneratedClass->GetDefaultObject()))
		{
			if (DummyCDO->GetMesh())
			{
				DummyCDO->GetMesh()->SetSkeletalMesh(KwangMesh);
				DummyCDO->GetMesh()->EmptyOverrideMaterials();
				DummyCDO->GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
				DummyCDO->GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
				DummyCDO->GetMesh()->SetHiddenInGame(false, false);
				DummyCDO->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				DummyCDO->GetMesh()->SetAnimInstanceClass(KwangABP->GeneratedClass);
			}
			if (DummyCDO->GetVisualBodyMesh())
			{
				DummyCDO->GetVisualBodyMesh()->SetSkeletalMesh(nullptr);
				DummyCDO->GetVisualBodyMesh()->SetHiddenInGame(true, true);
				DummyCDO->GetVisualBodyMesh()->SetVisibility(false, true);
			}
			for (UStaticMeshComponent* LegacyGear : { DummyCDO->GetKatanaMeshComponent(), DummyCDO->GetScabbardMeshComponent(), DummyCDO->GetHeadgearMeshComponent(), DummyCDO->GetBackGearMeshComponent(), DummyCDO->GetLeftPauldronComponent(), DummyCDO->GetRightPauldronComponent() })
			{
				if (LegacyGear)
				{
					LegacyGear->SetStaticMesh(nullptr);
					LegacyGear->SetHiddenInGame(true, true);
					LegacyGear->SetVisibility(false, true);
				}
			}
			if (UWeaponTraceComponent* WT = DummyCDO->GetWeaponTraceComponent())
			{
				WT->BaseSocketName = TEXT("FX_weapon_base");
				WT->TipSocketName = TEXT("FX_weapon_tip");
				WT->FallbackBladeLength = 125.0f;
			}
			if (DummyCDO->GetCombatStateComponent())
			{
				DummyCDO->GetCombatStateComponent()->FeedbackData = KwangFeedbackDA ? KwangFeedbackDA : FeedbackDA;
			}
			if (DummyCDO->GetCombatAIComponent())
			{
				DummyCDO->GetCombatAIComponent()->bIsFeelGauntletDummy = true;
			}
		}
		FKismetEditorUtilities::CompileBlueprint(DummyBP);
		SavePackageAsset(DummyBP);
	}
	else
	{
		DummyBP = ConfigureEnemyBP(TEXT("/Game/Ashbound/Blueprints/BP_AshboundDummy"), AAshboundEnemy::StaticClass(), MannyMesh, true, SamuraiClothMat, SamuraiArmorMat);
	}
	// === Optional Paragon: Sevarog Reaper Boss (auto-activates when /Game/ParagonSevarog is installed) ===
	USkeletalMesh* SevarogMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Meshes/Sevarog.Sevarog"));
	USkeleton* SevarogSkel = SevarogMesh ? SevarogMesh->GetSkeleton() : nullptr;
	UAnimBlueprint* SevarogABP = nullptr;
	UCombatFeedbackDataAsset* SevarogFeedbackDA = nullptr;
	if (SevarogMesh && SevarogSkel)
	{
		UE_LOG(LogAshboundSetup, Log, TEXT("Found Paragon: Sevarog (%s)! Wiring towering Elden Ring reaper boss..."), *SevarogMesh->GetName());
		auto LoadSEVAnim = [](const TCHAR* Name) -> UAnimSequence*
		{
			return LoadOrNull<UAnimSequence>(FString::Printf(TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/%s.%s"), Name, Name));
		};
		UBlendSpace* SevarogBS = CreateParagonLocomotionBlendSpace(
			TEXT("/Game/Ashbound/Animations/Sevarog"),
			TEXT("BS_Sevarog_Locomotion"),
			SevarogSkel,
			SevarogMesh,
			LoadSEVAnim(TEXT("Idle")),
			LoadSEVAnim(TEXT("Jog_Fwd")),
			LoadSEVAnim(TEXT("Jog_Bwd")),
			LoadSEVAnim(TEXT("Jog_Left")),
			LoadSEVAnim(TEXT("Jog_Right")),
			LoadSEVAnim(TEXT("Run_Fwd")),
			LoadSEVAnim(TEXT("Run_Bwd")),
			LoadSEVAnim(TEXT("Run_Left")),
			LoadSEVAnim(TEXT("Run_Right")));
		SevarogABP = CreateParagonAnimBlueprint(
			TEXT("/Game/Ashbound/Animations/Sevarog"),
			TEXT("ABP_Sevarog"),
			SevarogSkel,
			SevarogMesh,
			SevarogBS,
			LoadSEVAnim(TEXT("Jump_Fall_Loop")),
			LoadSEVAnim(TEXT("Death_front")));

		const FString SEVMontageDir = TEXT("/Game/Ashbound/Animations/Montages/Sevarog");
		auto BuildSEVMontage = [&](const FString& Name, FName Section, FName AttackId, EPerilousType Perilous, float PlayRate, float Startup, float Track, float Commit, bool bTrace, bool bCombo, bool bIFrames, bool bCollapse, UAnimSequence* Seq) -> UAnimMontage*
		{
			FMontageBuildSpec Spec{ Name, Section, AttackId, PlayRate, Startup, Track, Commit, Perilous, bTrace, bCombo, bIFrames, bCollapse, TEXT(""), TEXT("") };
			return BuildMontageFromDirectSequence(SEVMontageDir, Spec, SevarogSkel, SevarogMesh, Seq);
		};

		// Exact root_weapon_end_r velocity peaks measured via Saved/analyze_sevarog.py
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_Combo_1"), TEXT("BossCombo1"), TEXT("Boss_Combo_1"), EPerilousType::None, 0.88f, 0.272f, 0.20f, 0.24f, true, false, false, false, LoadSEVAnim(TEXT("Swing1_Medium"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_Combo_1"), M);
			CsvTimingOverrides.Add(TEXT("Boss_Combo_1"), FVector4(0.88f, 0.272f, 0.20f, 0.24f));
		}
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_Combo_2"), TEXT("BossCombo2"), TEXT("Boss_Combo_2"), EPerilousType::None, 0.88f, 0.227f, 0.17f, 0.20f, true, false, false, false, LoadSEVAnim(TEXT("Swing2_Medium"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_Combo_2"), M);
			CsvTimingOverrides.Add(TEXT("Boss_Combo_2"), FVector4(0.88f, 0.227f, 0.17f, 0.20f));
		}
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_DelayedStrike"), TEXT("Delayed"), TEXT("Boss_DelayedStrike"), EPerilousType::None, 0.85f, 0.492f, 0.36f, 0.44f, true, false, false, false, LoadSEVAnim(TEXT("Swing3_Slow"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_DelayedStrike"), M);
			CsvTimingOverrides.Add(TEXT("Boss_DelayedStrike"), FVector4(0.85f, 0.492f, 0.36f, 0.44f));
		}
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_PerilousThrust"), TEXT("Thrust"), TEXT("Boss_PerilousThrust"), EPerilousType::Thrust, 0.85f, 0.470f, 0.34f, 0.42f, true, false, false, false, LoadSEVAnim(TEXT("Swing1_Slow"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_PerilousThrust"), M);
			CsvTimingOverrides.Add(TEXT("Boss_PerilousThrust"), FVector4(0.85f, 0.470f, 0.34f, 0.42f));
		}
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_PerilousSweep"), TEXT("Sweep"), TEXT("Boss_PerilousSweep"), EPerilousType::Sweep, 0.95f, 0.714f, 0.52f, 0.64f, true, false, false, false, LoadSEVAnim(TEXT("Ultimate_Swing_120fps"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_PerilousSweep"), M);
			CsvTimingOverrides.Add(TEXT("Boss_PerilousSweep"), FVector4(0.95f, 0.714f, 0.52f, 0.64f));
		}
		// Extra Elden Ring moveset peaks measured via Saved/analyze_sevarog_extra.py
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_FastFlurry_1"), TEXT("Flurry1"), TEXT("Boss_FastFlurry_1"), EPerilousType::None, 1.05f, 0.300f, 0.21f, 0.26f, true, false, false, false, LoadSEVAnim(TEXT("Swing1_FAST_v2"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_FastFlurry_1"), M);
			CsvTimingOverrides.Add(TEXT("Boss_FastFlurry_1"), FVector4(1.05f, 0.300f, 0.21f, 0.26f));
		}
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_FastFlurry_2"), TEXT("Flurry2"), TEXT("Boss_FastFlurry_2"), EPerilousType::None, 1.05f, 0.283f, 0.20f, 0.25f, true, false, false, false, LoadSEVAnim(TEXT("Swing2_FAST_v2"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_FastFlurry_2"), M);
			CsvTimingOverrides.Add(TEXT("Boss_FastFlurry_2"), FVector4(1.05f, 0.283f, 0.20f, 0.25f));
		}
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_FastFlurry_3"), TEXT("Flurry3"), TEXT("Boss_FastFlurry_3"), EPerilousType::None, 1.00f, 0.217f, 0.16f, 0.19f, true, false, false, false, LoadSEVAnim(TEXT("Swing3_FAST_v2"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_FastFlurry_3"), M);
			CsvTimingOverrides.Add(TEXT("Boss_FastFlurry_3"), FVector4(1.00f, 0.217f, 0.16f, 0.19f));
		}
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_RollCatch_Cleaver"), TEXT("RollCatch"), TEXT("Boss_RollCatch_Cleaver"), EPerilousType::None, 0.72f, 0.450f, 0.33f, 0.40f, true, false, false, false, LoadSEVAnim(TEXT("Swing2_Slow"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_RollCatch_Cleaver"), M);
			CsvTimingOverrides.Add(TEXT("Boss_RollCatch_Cleaver"), FVector4(0.72f, 0.450f, 0.33f, 0.40f));
		}
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_HeavyOverhead"), TEXT("Overhead"), TEXT("Boss_HeavyOverhead"), EPerilousType::None, 0.92f, 0.220f, 0.16f, 0.19f, true, false, false, false, LoadSEVAnim(TEXT("Swing3_Medium"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_HeavyOverhead"), M);
			CsvTimingOverrides.Add(TEXT("Boss_HeavyOverhead"), FVector4(0.92f, 0.220f, 0.16f, 0.19f));
		}
		if (UAnimMontage* M = BuildSEVMontage(TEXT("AM_SEV_AerialSlam"), TEXT("AerialSlam"), TEXT("Boss_AerialSlam"), EPerilousType::Sweep, 0.95f, 0.267f, 0.19f, 0.23f, true, false, false, false, LoadSEVAnim(TEXT("Swing_In_Air"))))
		{
			CreatedMontages.Add(TEXT("AM_Boss_AerialSlam"), M);
			CsvTimingOverrides.Add(TEXT("Boss_AerialSlam"), FVector4(0.95f, 0.267f, 0.19f, 0.23f));
		}

		TMap<FString, UAnimMontage*> SEVOverrides;
		SEVOverrides.Add(TEXT("Dodge"), BuildSEVMontage(TEXT("AM_SEV_Dodge"), NAME_None, NAME_None, EPerilousType::None, 1.15f, 0.0f, 0.0f, 0.0f, false, false, true, false, LoadSEVAnim(TEXT("Jump_Start"))));
		SEVOverrides.Add(TEXT("HitReact"), BuildSEVMontage(TEXT("AM_SEV_HitReact"), NAME_None, NAME_None, EPerilousType::None, 1.25f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadSEVAnim(TEXT("Hitreact_Right"))));
		SEVOverrides.Add(TEXT("DeflectRecoil"), BuildSEVMontage(TEXT("AM_SEV_DeflectRecoil"), NAME_None, NAME_None, EPerilousType::None, 1.20f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadSEVAnim(TEXT("Hitreact_Right"))));
		SEVOverrides.Add(TEXT("PostureBroken"), BuildSEVMontage(TEXT("AM_SEV_PostureBroken"), NAME_None, NAME_None, EPerilousType::None, 1.00f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadSEVAnim(TEXT("Stun_Start"))));
		SEVOverrides.Add(TEXT("DeathblowVictim"), BuildSEVMontage(TEXT("AM_SEV_Deathblow_Victim"), NAME_None, NAME_None, EPerilousType::None, 1.00f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadSEVAnim(TEXT("Death_front"))));
		SEVOverrides.Add(TEXT("Death"), BuildSEVMontage(TEXT("AM_SEV_Death"), NAME_None, NAME_None, EPerilousType::None, 1.00f, 0.0f, 0.0f, 0.0f, false, false, false, false, LoadSEVAnim(TEXT("Death_front"))));
		SEVOverrides.Add(TEXT("JumpKick"), BuildSEVMontage(TEXT("AM_SEV_JumpKick"), NAME_None, NAME_None, EPerilousType::None, 1.00f, 0.267f, 0.18f, 0.22f, false, false, false, false, LoadSEVAnim(TEXT("Swing_In_Air"))));

		SevarogFeedbackDA = CreateCharacterFeedbackAsset(TEXT("DA_SevarogFeedback"), FeedbackDA, SEVOverrides);
		UpdateAttackDataCsv(CreatedMontages, CsvTimingOverrides);
	}

	UBlueprint* BossBP = CreateSubclassBlueprint(TEXT("/Game/Ashbound/Blueprints/BP_AshboundBoss"), AAshboundBossCharacter::StaticClass());
	if (SevarogMesh && SevarogABP && SevarogABP->GeneratedClass && BossBP && BossBP->GeneratedClass)
	{
		if (AAshboundBossCharacter* BossCDO = Cast<AAshboundBossCharacter>(BossBP->GeneratedClass->GetDefaultObject()))
		{
			BossCDO->BossDisplayName = FText::FromString(TEXT("SEVAROG, REAPER OF ASH"));
			if (BossCDO->GetMesh())
			{
				BossCDO->GetMesh()->SetSkeletalMesh(SevarogMesh);
				BossCDO->GetMesh()->EmptyOverrideMaterials();
				BossCDO->GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -104.0f));
				BossCDO->GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
				BossCDO->GetMesh()->SetRelativeScale3D(FVector(1.08f));
				BossCDO->GetMesh()->SetHiddenInGame(false, false);
				BossCDO->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				BossCDO->GetMesh()->SetAnimInstanceClass(SevarogABP->GeneratedClass);
			}
			if (BossCDO->GetVisualBodyMesh())
			{
				BossCDO->GetVisualBodyMesh()->SetSkeletalMesh(nullptr);
				BossCDO->GetVisualBodyMesh()->SetHiddenInGame(true, true);
				BossCDO->GetVisualBodyMesh()->SetVisibility(false, true);
			}
			for (UStaticMeshComponent* LegacyGear : { BossCDO->GetKatanaMeshComponent(), BossCDO->GetScabbardMeshComponent(), BossCDO->GetHeadgearMeshComponent(), BossCDO->GetBackGearMeshComponent(), BossCDO->GetLeftPauldronComponent(), BossCDO->GetRightPauldronComponent() })
			{
				if (LegacyGear)
				{
					LegacyGear->SetStaticMesh(nullptr);
					LegacyGear->SetHiddenInGame(true, true);
					LegacyGear->SetVisibility(false, true);
				}
			}
			if (UWeaponTraceComponent* WT = BossCDO->GetWeaponTraceComponent())
			{
				WT->BaseSocketName = TEXT("Weapon_02");
				WT->TipSocketName = TEXT("Weapon_01");
				WT->FallbackBladeLength = 155.0f;
				WT->TraceRadius = 42.0f;
			}
			if (UPostureComponent* Post = BossCDO->GetPostureComponent())
			{
				Post->MaxHealth = 420.0f;
				Post->MaxPosture = 220.0f;
				Post->MaxDeathblowNodes = 2;
			}
			if (BossCDO->GetCombatStateComponent())
			{
				BossCDO->GetCombatStateComponent()->FeedbackData = SevarogFeedbackDA ? SevarogFeedbackDA : FeedbackDA;
			}
			if (BossCDO->GetCombatAIComponent())
			{
				BossCDO->GetCombatAIComponent()->bIsFeelGauntletDummy = false;
			}
		}
		FKismetEditorUtilities::CompileBlueprint(BossBP);
		SavePackageAsset(BossBP);
	}
	else
	{
		BossBP = ConfigureEnemyBP(TEXT("/Game/Ashbound/Blueprints/BP_AshboundBoss"), AAshboundBossCharacter::StaticClass(), QuinnMesh ? QuinnMesh : MannyMesh, false, BossClothMat, BossArmorMat);
	}

	UBlueprint* ControllerBP = CreateSubclassBlueprint(TEXT("/Game/Ashbound/Blueprints/BP_AshboundPlayerController"), AAshboundPlayerController::StaticClass());
	if (ControllerBP && ControllerBP->GeneratedClass)
	{
		AAshboundPlayerController* CtrlCDO = Cast<AAshboundPlayerController>(ControllerBP->GeneratedClass->GetDefaultObject());
		if (CtrlCDO)
		{
			if (FArrayProperty* ImcArrProp = FindFProperty<FArrayProperty>(AAshboundPlayerController::StaticClass(), TEXT("DefaultMappingContexts")))
			{
				TArray<UInputMappingContext*>* Imcs = ImcArrProp->ContainerPtrToValuePtr<TArray<UInputMappingContext*>>(CtrlCDO);
				Imcs->Reset();
				if (UInputMappingContext* Def = LoadOrNull<UInputMappingContext>(TEXT("/Game/Input/IMC_Default.IMC_Default")))
				{
					Imcs->Add(Def);
				}
				if (UInputMappingContext* Mouse = LoadOrNull<UInputMappingContext>(TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook")))
				{
					Imcs->Add(Mouse);
				}
				if (AshboundIMC)
				{
					Imcs->Add(AshboundIMC);
				}
			}
			if (HudWidgetBP && HudWidgetBP->GeneratedClass)
			{
				CtrlCDO->HUDWidgetClass = HudWidgetBP->GeneratedClass;
			}
		}
		FKismetEditorUtilities::CompileBlueprint(ControllerBP);
		SavePackageAsset(ControllerBP);
	}

	UBlueprint* GameModeBP = CreateSubclassBlueprint(TEXT("/Game/Ashbound/Blueprints/BP_AshboundGameMode"), AAshboundGameMode::StaticClass());
	if (GameModeBP && GameModeBP->GeneratedClass)
	{
		AAshboundGameMode* GmCDO = Cast<AAshboundGameMode>(GameModeBP->GeneratedClass->GetDefaultObject());
		if (GmCDO)
		{
			if (PlayerBP && PlayerBP->GeneratedClass)
			{
				GmCDO->DefaultPawnClass = PlayerBP->GeneratedClass;
			}
			if (ControllerBP && ControllerBP->GeneratedClass)
			{
				GmCDO->PlayerControllerClass = ControllerBP->GeneratedClass;
			}
		}
		FKismetEditorUtilities::CompileBlueprint(GameModeBP);
		SavePackageAsset(GameModeBP);
	}

	BuildArenaLevel(PlayerBP, DummyBP, BossBP, GameModeBP);

	UE_LOG(LogAshboundSetup, Log, TEXT("=== Ashbound Automated UE5.9 Setup Complete ==="));
	return 0;
}
