#include "AshboundImportNewAssetsCommandlet.h"

#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace1D.h"
#include "Animation/Skeleton.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_ComponentToLocalSpace.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AutomatedAssetImportData.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Animation/AshboundAnimInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Factories/BlendSpaceFactory1D.h"
#include "Factories/FbxAnimSequenceImportData.h"
#include "Factories/FbxFactory.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxSkeletalMeshImportData.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "Factories/SoundFactory.h"
#include "Factories/TextureFactory.h"
#include "Factories/TrueTypeFontFactory.h"
#include "IAssetTools.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionClamp.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionLocalPosition.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Sound/SoundWave.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/BoxElem.h"
#include "UObject/SavePackage.h"

namespace AshboundImportNew
{
	static bool SavePkg(UObject* Asset)
	{
		if (!Asset) { return false; }
		UPackage* Pkg = Asset->GetOutermost();
		Pkg->MarkPackageDirty();
		const FString File = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const bool bOk = UPackage::SavePackage(Pkg, Asset, *File, Args);
		if (!bOk)
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Failed to save %s"), *File);
		}
		return bOk;
	}

	static UTexture2D* ImportTexture(const FString& SrcFile, const FString& DestPkg, const FString& AssetName, bool bSRGB, TextureCompressionSettings Compression)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *SrcFile))
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Missing texture file: %s"), *SrcFile);
			return nullptr;
		}
		UPackage* Pkg = CreatePackage(*DestPkg);
		if (FPackageName::DoesPackageExist(DestPkg)) { Pkg->FullyLoad(); }
		UTextureFactory* Factory = NewObject<UTextureFactory>();
		Factory->SuppressImportOverwriteDialog();
		Factory->bFlipNormalMapGreenChannel = false;
		const FString Ext = FPaths::GetExtension(SrcFile).ToLower();
		const uint8* Ptr = Bytes.GetData();
		UTexture2D* Tex = Cast<UTexture2D>(Factory->FactoryCreateBinary(
			UTexture2D::StaticClass(), Pkg, *AssetName, RF_Public | RF_Standalone, nullptr, *Ext, Ptr, Ptr + Bytes.Num(), GWarn));
		if (Tex)
		{
			Tex->SRGB = bSRGB;
			Tex->CompressionSettings = Compression;
			Tex->UpdateResource();
			FAssetRegistryModule::AssetCreated(Tex);
			if (!SavePkg(Tex))
			{
				return nullptr;
			}
			UE_LOG(LogTemp, Display, TEXT("[ImportNew] Texture OK: %s"), *DestPkg);
		}
		return Tex;
	}

	static UMaterial* CreatePBRMaterial(const FString& DestPkg, const FString& MatName,
		UTexture2D* BaseColor, UTexture2D* NormalTex, UTexture2D* PackedTex,
		bool bPackedIsORM, const FLinearColor& TintColor = FLinearColor::White, float RoughnessScale = 1.0f)
	{
		UPackage* Pkg = CreatePackage(*DestPkg);
		if (FPackageName::DoesPackageExist(DestPkg)) { Pkg->FullyLoad(); }
		UMaterial* Mat = FindObject<UMaterial>(Pkg, *MatName);
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(Pkg, *MatName, RF_Public | RF_Standalone);
		}
		Mat->GetExpressionCollection().Empty();

		if (BaseColor)
		{
			auto* BaseSample = NewObject<UMaterialExpressionTextureSample>(Mat);
			BaseSample->Texture = BaseColor;
			BaseSample->SamplerType = SAMPLERTYPE_Color;
			BaseSample->MaterialExpressionEditorX = -520;
			BaseSample->MaterialExpressionEditorY = -200;
			Mat->GetExpressionCollection().AddExpression(BaseSample);

			if (!TintColor.Equals(FLinearColor::White))
			{
				auto* Tint = NewObject<UMaterialExpressionVectorParameter>(Mat);
				Tint->ParameterName = TEXT("AlbedoTint");
				Tint->DefaultValue = TintColor;
				Tint->MaterialExpressionEditorX = -520;
				Tint->MaterialExpressionEditorY = -20;
				Mat->GetExpressionCollection().AddExpression(Tint);

				auto* Mul = NewObject<UMaterialExpressionMultiply>(Mat);
				Mul->A.Connect(0, BaseSample);
				Mul->B.Connect(0, Tint);
				Mul->MaterialExpressionEditorX = -240;
				Mul->MaterialExpressionEditorY = -140;
				Mat->GetExpressionCollection().AddExpression(Mul);
				Mat->GetEditorOnlyData()->BaseColor.Connect(0, Mul);
			}
			else
			{
				Mat->GetEditorOnlyData()->BaseColor.Connect(0, BaseSample);
			}
		}

		if (PackedTex)
		{
			auto* PackSample = NewObject<UMaterialExpressionTextureSample>(Mat);
			PackSample->Texture = PackedTex;
			PackSample->SamplerType = SAMPLERTYPE_Masks;
			PackSample->MaterialExpressionEditorX = -520;
			PackSample->MaterialExpressionEditorY = 200;
			Mat->GetExpressionCollection().AddExpression(PackSample);

			auto* RoughMask = NewObject<UMaterialExpressionComponentMask>(Mat);
			RoughMask->Input.Connect(0, PackSample);
			RoughMask->R = 0; RoughMask->G = 1; RoughMask->B = 0; RoughMask->A = 0;
			RoughMask->MaterialExpressionEditorX = -260;
			RoughMask->MaterialExpressionEditorY = 220;
			Mat->GetExpressionCollection().AddExpression(RoughMask);

			if (!FMath::IsNearlyEqual(RoughnessScale, 1.0f))
			{
				auto* RScale = NewObject<UMaterialExpressionConstant>(Mat);
				RScale->R = RoughnessScale;
				RScale->MaterialExpressionEditorX = -260;
				RScale->MaterialExpressionEditorY = 300;
				Mat->GetExpressionCollection().AddExpression(RScale);

				auto* RMul = NewObject<UMaterialExpressionMultiply>(Mat);
				RMul->A.Connect(0, RoughMask);
				RMul->B.Connect(0, RScale);
				RMul->MaterialExpressionEditorX = -120;
				RMul->MaterialExpressionEditorY = 220;
				Mat->GetExpressionCollection().AddExpression(RMul);
				Mat->GetEditorOnlyData()->Roughness.Connect(0, RMul);
			}
			else
			{
				Mat->GetEditorOnlyData()->Roughness.Connect(0, RoughMask);
			}

			auto* MetalMask = NewObject<UMaterialExpressionComponentMask>(Mat);
			MetalMask->Input.Connect(0, PackSample);
			MetalMask->R = 0; MetalMask->G = 0; MetalMask->B = 1; MetalMask->A = 0;
			MetalMask->MaterialExpressionEditorX = -260;
			MetalMask->MaterialExpressionEditorY = 380;
			Mat->GetExpressionCollection().AddExpression(MetalMask);
			Mat->GetEditorOnlyData()->Metallic.Connect(0, MetalMask);

			if (bPackedIsORM)
			{
				auto* AOMask = NewObject<UMaterialExpressionComponentMask>(Mat);
				AOMask->Input.Connect(0, PackSample);
				AOMask->R = 1; AOMask->G = 0; AOMask->B = 0; AOMask->A = 0;
				AOMask->MaterialExpressionEditorX = -260;
				AOMask->MaterialExpressionEditorY = 140;
				Mat->GetExpressionCollection().AddExpression(AOMask);
				Mat->GetEditorOnlyData()->AmbientOcclusion.Connect(0, AOMask);
			}
		}

		if (NormalTex)
		{
			auto* NrmSample = NewObject<UMaterialExpressionTextureSample>(Mat);
			NrmSample->Texture = NormalTex;
			NrmSample->SamplerType = SAMPLERTYPE_Normal;
			NrmSample->MaterialExpressionEditorX = -520;
			NrmSample->MaterialExpressionEditorY = 480;
			Mat->GetExpressionCollection().AddExpression(NrmSample);
			Mat->GetEditorOnlyData()->Normal.Connect(0, NrmSample);
		}

		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		FAssetRegistryModule::AssetCreated(Mat);
		if (!SavePkg(Mat))
		{
			return nullptr;
		}
		UE_LOG(LogTemp, Display, TEXT("[ImportNew] Material OK: %s"), *DestPkg);
		return Mat;
	}

	static USkeletalMesh* ImportSkeletalFbxAutomated(const FString& SrcFile, const FString& DestRoot, const FString& MeshName)
	{
		if (!FPaths::FileExists(SrcFile))
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Missing SK FBX: %s"), *SrcFile);
			return nullptr;
		}
		IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
		UFbxFactory* Factory = NewObject<UFbxFactory>();
		Factory->ImportUI = NewObject<UFbxImportUI>(Factory);
		Factory->ImportUI->bAutomatedImportShouldDetectType = false;
		Factory->ImportUI->bImportMesh = true;
		Factory->ImportUI->bImportAsSkeletal = true;
		Factory->ImportUI->bImportAnimations = false;
		Factory->ImportUI->bImportMaterials = false;
		Factory->ImportUI->bImportTextures = false;
		Factory->ImportUI->bCreatePhysicsAsset = false;
		Factory->ImportUI->MeshTypeToImport = FBXIT_SkeletalMesh;
		Factory->ImportUI->OriginalImportType = FBXIT_SkeletalMesh;
		Factory->ImportUI->SkeletalMeshImportData->bConvertScene = true;
		Factory->ImportUI->SkeletalMeshImportData->bForceFrontXAxis = false;

		UAutomatedAssetImportData* Data = NewObject<UAutomatedAssetImportData>();
		Data->bReplaceExisting = true;
		Data->DestinationPath = DestRoot;
		Data->Factory = Factory;
		Data->Filenames.Add(SrcFile);

		TArray<UObject*> Results = AssetTools.ImportAssetsAutomated(Data);
		USkeletalMesh* Skel = nullptr;
		for (UObject* Obj : Results)
		{
			if (USkeletalMesh* SM = Cast<USkeletalMesh>(Obj)) { Skel = SM; }
		}
		if (!Skel)
		{
			Skel = LoadObject<USkeletalMesh>(nullptr, *(DestRoot / MeshName + TEXT(".") + MeshName));
		}
		if (Skel)
		{
			SavePkg(Skel);
			if (USkeleton* S = Skel->GetSkeleton()) { SavePkg(S); }
			UE_LOG(LogTemp, Display, TEXT("[ImportNew] SkeletalMesh OK: %s (Name=%s Ext=%s)"),
				*Skel->GetPathName(), *Skel->GetName(), *Skel->GetBounds().BoxExtent.ToString());
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Failed to import SkeletalMesh from %s"), *SrcFile);
		}
		return Skel;
	}

	static int32 ImportAnimsBatchAutomated(const FString& SrcDir, const FString& DestRoot, const TArray<FString>& FbxFilenames, USkeleton* Skeleton)
	{
		if (!Skeleton || FbxFilenames.IsEmpty())
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Missing skeleton or empty anim list for %s"), *DestRoot);
			return 0;
		}
		IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
		UFbxFactory* AnimFactory = NewObject<UFbxFactory>();
		AnimFactory->ImportUI = NewObject<UFbxImportUI>(AnimFactory);
		AnimFactory->ImportUI->bImportAsSkeletal = false;
		AnimFactory->ImportUI->bImportMesh = false;
		AnimFactory->ImportUI->bImportAnimations = true;
		AnimFactory->ImportUI->bImportMaterials = false;
		AnimFactory->ImportUI->bImportTextures = false;
		AnimFactory->ImportUI->MeshTypeToImport = FBXIT_Animation;
		AnimFactory->ImportUI->OriginalImportType = FBXIT_Animation;
		AnimFactory->ImportUI->Skeleton = Skeleton;
		if (AnimFactory->ImportUI->AnimSequenceImportData)
		{
			AnimFactory->ImportUI->AnimSequenceImportData->AnimationLength = FBXALIT_ExportedTime;
			AnimFactory->ImportUI->AnimSequenceImportData->bConvertScene = true;
			AnimFactory->ImportUI->AnimSequenceImportData->bForceFrontXAxis = false;
			AnimFactory->ImportUI->AnimSequenceImportData->bSnapToClosestFrameBoundary = true;
			AnimFactory->ImportUI->AnimSequenceImportData->bImportCustomAttribute = false;
		}

		UAutomatedAssetImportData* AnimImport = NewObject<UAutomatedAssetImportData>();
		AnimImport->bReplaceExisting = true;
		AnimImport->DestinationPath = DestRoot;
		AnimImport->Factory = AnimFactory;
		for (const FString& Fn : FbxFilenames)
		{
			const FString Full = SrcDir / Fn;
			if (FPaths::FileExists(Full))
			{
				AnimImport->Filenames.Add(Full);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("[ImportNew] Missing anim FBX: %s"), *Full);
			}
		}

		TArray<UObject*> Imported = AssetTools.ImportAssetsAutomated(AnimImport);
		int32 Count = 0;
		for (UObject* Obj : Imported)
		{
			if (UAnimSequence* Seq = Cast<UAnimSequence>(Obj))
			{
				SavePkg(Seq);
				++Count;
				UE_LOG(LogTemp, Display, TEXT("[ImportNew] Anim OK: %s (Len=%.2fs)"), *Seq->GetPathName(), Seq->GetPlayLength());
			}
		}
		if (Count == 0)
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Zero animations imported into %s!"), *DestRoot);
		}
		return Count;
	}

	static UStaticMesh* ImportStaticFbx(const FString& SrcFile, const FString& DestPkg, const FString& AssetName, UMaterial* Mat, float ScaleFactor = 100.0f, bool bAddSimpleBox = true)
	{
		if (!FPaths::FileExists(SrcFile))
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Missing SM FBX: %s"), *SrcFile);
			return nullptr;
		}
		UPackage* Pkg = CreatePackage(*DestPkg);
		if (FPackageName::DoesPackageExist(DestPkg)) { Pkg->FullyLoad(); }

		UFbxFactory* Factory = NewObject<UFbxFactory>();
		if (!Factory)
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Failed to create FBX factory for %s"), *SrcFile);
			return nullptr;
		}
		Factory->ImportUI = NewObject<UFbxImportUI>(Factory);
		if (!Factory->ImportUI || !Factory->ImportUI->StaticMeshImportData)
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Failed to initialize static mesh import settings for %s"), *SrcFile);
			return nullptr;
		}
		Factory->SetDetectImportTypeOnImport(false);
		Factory->ImportUI->bAutomatedImportShouldDetectType = false;
		Factory->ImportUI->MeshTypeToImport = FBXIT_StaticMesh;
		Factory->ImportUI->OriginalImportType = FBXIT_StaticMesh;
		Factory->ImportUI->bImportMesh = true;
		Factory->ImportUI->bImportAsSkeletal = false;
		Factory->ImportUI->bImportAnimations = false;
		Factory->ImportUI->bImportMaterials = false;
		Factory->ImportUI->bImportTextures = false;
		Factory->ImportUI->StaticMeshImportData->bCombineMeshes = true;
		Factory->ImportUI->StaticMeshImportData->bAutoGenerateCollision = false;
		Factory->ImportUI->StaticMeshImportData->bConvertScene = true;
		Factory->ImportUI->StaticMeshImportData->bConvertSceneUnit = true;
		Factory->ImportUI->StaticMeshImportData->ImportUniformScale = ScaleFactor;

		bool bCancelled = false;
		UObject* Imported = Factory->ImportObject(UStaticMesh::StaticClass(), Pkg, *AssetName, RF_Public | RF_Standalone, SrcFile, nullptr, bCancelled);
		UStaticMesh* Mesh = Cast<UStaticMesh>(Imported);
		if (Mesh)
		{
			if (Mat)
			{
				if (Mesh->GetStaticMaterials().IsEmpty())
				{
					Mesh->GetStaticMaterials().Add(FStaticMaterial(Mat));
				}
				else
				{
					for (int32 I = 0; I < Mesh->GetStaticMaterials().Num(); ++I)
					{
						Mesh->SetMaterial(I, Mat);
					}
				}
			}
			Mesh->Build(false);
			// UE5 Factory->ImportObject can ignore ImportUniformScale on 1m-unit Blender FBXs; enforce BuildScale3D if mesh came in <1m.
			if (ScaleFactor > 1.0f && Mesh->GetNumSourceModels() > 0 && Mesh->GetBoundingBox().GetSize().GetMax() < 100.0)
			{
				Mesh->GetSourceModel(0).BuildSettings.BuildScale3D = FVector(ScaleFactor);
				Mesh->Build(false);
				UE_LOG(LogTemp, Display, TEXT("[ImportNew] Applied BuildScale3D=%.1f to %s (new max=%.0f cm)"),
					ScaleFactor, *DestPkg, Mesh->GetBoundingBox().GetSize().GetMax());
			}
			if (bAddSimpleBox)
			{
				Mesh->CreateBodySetup();
				if (UBodySetup* BS = Mesh->GetBodySetup())
				{
					BS->CollisionTraceFlag = CTF_UseSimpleAsComplex;
					BS->AggGeom.EmptyElements();
					const FBox Box = Mesh->GetBoundingBox();
					if (Box.IsValid)
					{
						FKBoxElem Elem;
						const FVector Ext = Box.GetExtent();
						Elem.Center = Box.GetCenter();
						Elem.X = FMath::Max(10.0f, Ext.X * 2.0f);
						Elem.Y = FMath::Max(10.0f, Ext.Y * 2.0f);
						Elem.Z = FMath::Max(10.0f, Ext.Z * 2.0f);
						BS->AggGeom.BoxElems.Add(Elem);
					}
					BS->InvalidatePhysicsData();
					BS->CreatePhysicsMeshes();
				}
			}
			FAssetRegistryModule::AssetCreated(Mesh);
			if (!SavePkg(Mesh))
			{
				return nullptr;
			}
			const FBox B = Mesh->GetBoundingBox();
			UE_LOG(LogTemp, Display, TEXT("[ImportNew] StaticMesh OK: %s (Size=%.0fx%.0fx%.0f cm)"),
				*DestPkg, B.GetSize().X, B.GetSize().Y, B.GetSize().Z);
		}
		return Mesh;
	}

	static void EnsureSocket(USkeleton* Skel, FName SocketName, FName BoneName)
	{
		if (!Skel) { return; }
		if (Skel->FindSocket(SocketName)) { return; }
		if (Skel->GetReferenceSkeleton().FindBoneIndex(BoneName) == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("[ImportNew] Bone %s missing on %s for socket %s"), *BoneName.ToString(), *Skel->GetName(), *SocketName.ToString());
			return;
		}
		USkeletalMeshSocket* Sock = NewObject<USkeletalMeshSocket>(Skel);
		Sock->SocketName = SocketName;
		Sock->BoneName = BoneName;
		Skel->Sockets.Add(Sock);
		SavePkg(Skel);
		UE_LOG(LogTemp, Display, TEXT("[ImportNew] Created socket %s on bone %s (%s)"), *SocketName.ToString(), *BoneName.ToString(), *Skel->GetName());
	}

	static void ImportCreatureSet(
		const FString& SrcDir,
		const FString& DestRoot,
		const FString& MeshName,
		const FString& TexPrefix,
		const FString& MatName,
		const TArray<FString>& AnimFiles,
		const TArray<TPair<FName, FName>>& Sockets)
	{
		UTexture2D* Base = LoadObject<UTexture2D>(nullptr, *(DestRoot / (TexPrefix + TEXT("_BaseColor"))));
		if (!Base) { Base = ImportTexture(SrcDir / (TexPrefix + TEXT("_BaseColor.png")), DestRoot / (TexPrefix + TEXT("_BaseColor")), TexPrefix + TEXT("_BaseColor"), true, TC_Default); }
		UTexture2D* MR = LoadObject<UTexture2D>(nullptr, *(DestRoot / (TexPrefix + TEXT("_MetalRough"))));
		if (!MR) { MR = ImportTexture(SrcDir / (TexPrefix + TEXT("_MetalRough.png")), DestRoot / (TexPrefix + TEXT("_MetalRough")), TexPrefix + TEXT("_MetalRough"), false, TC_Masks); }
		UTexture2D* Nrm = LoadObject<UTexture2D>(nullptr, *(DestRoot / (TexPrefix + TEXT("_Normal"))));
		if (!Nrm) { Nrm = ImportTexture(SrcDir / (TexPrefix + TEXT("_Normal.png")), DestRoot / (TexPrefix + TEXT("_Normal")), TexPrefix + TEXT("_Normal"), false, TC_Normalmap); }
		UMaterial* Mat = LoadObject<UMaterial>(nullptr, *(DestRoot / MatName));
		if (!Mat) { Mat = CreatePBRMaterial(DestRoot / MatName, MatName, Base, Nrm, MR, /*bPackedIsORM=*/false); }

		USkeletalMesh* SkelMesh = LoadObject<USkeletalMesh>(nullptr, *(DestRoot / MeshName));
		if (!SkelMesh)
		{
			SkelMesh = ImportSkeletalFbxAutomated(SrcDir / (MeshName + TEXT(".fbx")), DestRoot, MeshName);
		}
		if (!SkelMesh) { return; }
		if (Mat && SkelMesh->GetMaterials().Num() > 0)
		{
			for (FSkeletalMaterial& SM : SkelMesh->GetMaterials()) { SM.MaterialInterface = Mat; }
			SavePkg(SkelMesh);
		}
		USkeleton* Skel = SkelMesh->GetSkeleton();
		for (const auto& S : Sockets) { EnsureSocket(Skel, S.Key, S.Value); }
		ImportAnimsBatchAutomated(SrcDir, DestRoot, AnimFiles, Skel);
	}
	static bool WireRiderPoseInABP()
	{
		UAnimBlueprint* ABP = LoadObject<UAnimBlueprint>(nullptr, TEXT("/Game/Ashbound/Animations/Greystone/ABP_Greystone"));
		if (!ABP)
		{
			UE_LOG(LogTemp, Error, TEXT("[RiderWire] Missing ABP_Greystone"));
			return false;
		}
		UEdGraph* AnimGraph = nullptr;
		for (UEdGraph* G : ABP->FunctionGraphs)
		{
			if (G && G->GetFName() == TEXT("AnimGraph")) { AnimGraph = G; break; }
		}
		if (!AnimGraph)
		{
			UE_LOG(LogTemp, Error, TEXT("[RiderWire] Missing AnimGraph in ABP_Greystone"));
			return false;
		}
		const UEdGraphSchema* Schema = AnimGraph->GetSchema();
		if (!Schema) { return false; }

		// Idempotency: remove previous ASHBOUND_RIDER_V1 chain cleanly if re-running!
		TArray<UEdGraphNode*> OldNodes;
		for (UEdGraphNode* N : AnimGraph->Nodes)
		{
			if (N && N->NodeComment.Contains(TEXT("ASHBOUND_RIDER_V1")))
			{
				OldNodes.Add(N);
			}
		}
		if (OldNodes.Num() > 0)
		{
			UE_LOG(LogTemp, Display, TEXT("[RiderWire] Removing %d previous ASHBOUND_RIDER_V1 nodes for clean rebuild"), OldNodes.Num());
			// Find the single entry upstream & downstream pose pins across the old block before deleting
			UEdGraphPin* OldUpstream = nullptr;
			UEdGraphPin* OldDownstream = nullptr;
			for (UEdGraphNode* N : OldNodes)
			{
				if (UAnimGraphNode_ModifyBone* MB = Cast<UAnimGraphNode_ModifyBone>(N))
				{
					for (UEdGraphPin* P : MB->Pins)
					{
						if (P->PinType.PinCategory != TEXT("struct")) { continue; }
						if (P->Direction == EGPD_Input && P->PinName == TEXT("ComponentPose") && P->LinkedTo.Num() > 0 && !OldNodes.Contains(P->LinkedTo[0]->GetOwningNode()))
						{
							OldUpstream = P->LinkedTo[0];
						}
						else if (P->Direction == EGPD_Output && P->LinkedTo.Num() > 0 && !OldNodes.Contains(P->LinkedTo[0]->GetOwningNode()))
						{
							OldDownstream = P->LinkedTo[0];
						}
					}
				}
			}
			for (UEdGraphNode* N : OldNodes)
			{
				N->BreakAllNodeLinks();
				AnimGraph->RemoveNode(N);
			}
			if (OldUpstream && OldDownstream)
			{
				Schema->TryCreateConnection(OldUpstream, OldDownstream);
			}
		}

		UAnimGraphNode_ComponentToLocalSpace* C2L = nullptr;
		for (UEdGraphNode* N : AnimGraph->Nodes)
		{
			if (auto* Found = Cast<UAnimGraphNode_ComponentToLocalSpace>(N)) { C2L = Found; break; }
		}
		if (!C2L)
		{
			UE_LOG(LogTemp, Error, TEXT("[RiderWire] Missing ComponentToLocalSpace node in ABP_Greystone"));
			return false;
		}
		auto FindPosePin = [](UEdGraphNode* Node, EEdGraphPinDirection Dir) -> UEdGraphPin*
		{
			for (UEdGraphPin* P : Node->Pins)
			{
				if (P && P->Direction == Dir && (P->PinName == TEXT("ComponentPose") || P->PinName == TEXT("Pose")))
				{
					return P;
				}
			}
			return nullptr;
		};
		auto FindBoolAlphaPin = [](UAnimGraphNode_ModifyBone* MB) -> UEdGraphPin*
		{
			for (UEdGraphPin* P : MB->Pins)
			{
				if (P && P->Direction == EGPD_Input && P->PinName == TEXT("bAlphaBoolEnabled")) { return P; }
			}
			return nullptr;
		};

		UEdGraphPin* TargetIn = FindPosePin(C2L, EGPD_Input);
		if (!TargetIn || TargetIn->LinkedTo.Num() == 0)
		{
			UE_LOG(LogTemp, Error, TEXT("[RiderWire] ComponentToLocalSpace input pose is unlinked"));
			return false;
		}
		UEdGraphPin* ChainOut = TargetIn->LinkedTo[0];
		TargetIn->BreakAllPinLinks();

		auto SpawnVar = [&](FName PropName, int32 X, int32 Y) -> UEdGraphPin*
		{
			FGraphNodeCreator<UK2Node_VariableGet> VC(*AnimGraph);
			UK2Node_VariableGet* VG = VC.CreateNode();
			VG->NodePosX = X;
			VG->NodePosY = Y;
			VG->NodeComment = TEXT("ASHBOUND_RIDER_V1");
			VG->VariableReference.SetSelfMember(PropName);
			VC.Finalize();
			for (UEdGraphPin* P : VG->Pins)
			{
				if (P && P->Direction == EGPD_Output) { return P; }
			}
			return nullptr;
		};

		struct FRiderBoneCfg
		{
			const TCHAR* Bone;
			FName PropName;
			bool bIsTranslation;
		};
		const FRiderBoneCfg Cfgs[] = {
			{ TEXT("pelvis"),     TEXT("RiderPelvisOffset"), true  },
			{ TEXT("thigh_l"),    TEXT("RiderThighLRot"),    false },
			{ TEXT("thigh_r"),    TEXT("RiderThighRRot"),    false },
			{ TEXT("calf_l"),     TEXT("RiderCalfLRot"),     false },
			{ TEXT("calf_r"),     TEXT("RiderCalfRRot"),     false },
			{ TEXT("foot_l"),     TEXT("RiderFootLRot"),     false },
			{ TEXT("foot_r"),     TEXT("RiderFootRRot"),     false },
			{ TEXT("spine_02"),   TEXT("RiderSpineRot"),     false },
			{ TEXT("upperarm_l"), TEXT("RiderUpperArmLRot"), false },
			{ TEXT("lowerarm_l"), TEXT("RiderLowerArmLRot"), false },
			{ TEXT("upperarm_r"), TEXT("RiderUpperArmRRot"), false },
			{ TEXT("lowerarm_r"), TEXT("RiderLowerArmRRot"), false },
		};

		int32 CurX = C2L->NodePosX - 240 * UE_ARRAY_COUNT(Cfgs);
		const int32 BaseY = C2L->NodePosY + 420;
		UEdGraphPin* SharedMountedPin = SpawnVar(TEXT("bIsMounted"), CurX - 180, BaseY + 250);
		if (!SharedMountedPin) { return false; }

		bool bOk = true;
		for (const FRiderBoneCfg& C : Cfgs)
		{
			FGraphNodeCreator<UAnimGraphNode_ModifyBone> Creator(*AnimGraph);
			UAnimGraphNode_ModifyBone* MB = Creator.CreateNode();
			MB->NodePosX = CurX;
			MB->NodePosY = BaseY;
			MB->NodeComment = TEXT("ASHBOUND_RIDER_V1");
			MB->Node.BoneToModify = FBoneReference(C.Bone);
			MB->Node.ScaleMode = EBoneModificationMode::BMM_Ignore;
			if (C.bIsTranslation)
			{
				MB->Node.TranslationMode = EBoneModificationMode::BMM_Additive;
				MB->Node.TranslationSpace = EBoneControlSpace::BCS_ComponentSpace;
				MB->Node.RotationMode = EBoneModificationMode::BMM_Ignore;
			}
			else
			{
				MB->Node.TranslationMode = EBoneModificationMode::BMM_Ignore;
				MB->Node.RotationMode = EBoneModificationMode::BMM_Additive;
				MB->Node.RotationSpace = EBoneControlSpace::BCS_ComponentSpace;
			}
			MB->Node.AlphaInputType = EAnimAlphaInputType::Bool;
			MB->Node.bAlphaBoolEnabled = false;
			MB->Node.AlphaBoolBlend.BlendInTime = 0.14f;
			MB->Node.AlphaBoolBlend.BlendOutTime = 0.14f;
			Creator.Finalize();

			UEdGraphPin* MBIn = FindPosePin(MB, EGPD_Input);
			UEdGraphPin* MBOut = FindPosePin(MB, EGPD_Output);
			if (!MBIn || !MBOut || !Schema->TryCreateConnection(ChainOut, MBIn))
			{
				UE_LOG(LogTemp, Error, TEXT("[RiderWire] Failed pose link on %s"), C.Bone);
				bOk = false;
				break;
			}
			ChainOut = MBOut;

			UEdGraphPin* ValPin = SpawnVar(C.PropName, CurX, BaseY + 170);
			UEdGraphPin* DstPin = MB->FindPin(C.bIsTranslation ? TEXT("Translation") : TEXT("Rotation"));
			if (!ValPin || !DstPin || !Schema->TryCreateConnection(ValPin, DstPin))
			{
				UE_LOG(LogTemp, Error, TEXT("[RiderWire] Failed var link %s -> %s"), *C.PropName.ToString(), C.Bone);
				bOk = false;
			}
			if (UEdGraphPin* AlphaPin = FindBoolAlphaPin(MB); !AlphaPin || !Schema->TryCreateConnection(SharedMountedPin, AlphaPin))
			{
				UE_LOG(LogTemp, Error, TEXT("[RiderWire] Failed bIsMounted link on %s"), C.Bone);
				bOk = false;
			}
			CurX += 240;
		}
		if (!bOk || !Schema->TryCreateConnection(ChainOut, TargetIn))
		{
			UE_LOG(LogTemp, Error, TEXT("[RiderWire] Failed final link to ComponentToLocalSpace!"));
			return false;
		}

		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(ABP);
		FKismetEditorUtilities::CompileBlueprint(ABP);
		const bool bSaved = (ABP->Status != BS_Error) && SavePkg(ABP);
		UE_LOG(LogTemp, Display, TEXT("[RiderWire] ABP_Greystone wired with 12 Torrent Rider ModifyBone nodes! Status=%d Saved=%d"), (int32)ABP->Status, bSaved ? 1 : 0);
		return bSaved;
	}
	static int32 FixCreatureSkeletalMaterials()
	{
		struct FMatRebuild
		{
			const TCHAR* MatPkg;
			const TCHAR* MatName;
			const TCHAR* BasePkg;
			const TCHAR* NrmPkg;
			const TCHAR* PackPkg;
			bool bIsORM;
			FLinearColor Tint;
			float RoughScale;
			const TCHAR* MeshPath;
			bool bSkeletal;
		};
		const FMatRebuild List[] = {
			{ TEXT("/Game/Ashbound/Mounts/Warhorse/M_Warhorse"),             TEXT("M_Warhorse"),             TEXT("/Game/Ashbound/Mounts/Warhorse/T_Warhorse_BaseColor"),           TEXT("/Game/Ashbound/Mounts/Warhorse/T_Warhorse_Normal"),           TEXT("/Game/Ashbound/Mounts/Warhorse/T_Warhorse_MetalRough"),           false, FLinearColor::White, 1.0f,  TEXT("/Game/Ashbound/Mounts/Warhorse/SK_Warhorse"),           true  },
			{ TEXT("/Game/Ashbound/Creatures/AshwingDrake/M_AshwingDrake"),  TEXT("M_AshwingDrake"),         TEXT("/Game/Ashbound/Creatures/AshwingDrake/T_AshwingDrake_BaseColor"), TEXT("/Game/Ashbound/Creatures/AshwingDrake/T_AshwingDrake_Normal"), TEXT("/Game/Ashbound/Creatures/AshwingDrake/T_AshwingDrake_MetalRough"), false, FLinearColor::White, 1.0f,  TEXT("/Game/Ashbound/Creatures/AshwingDrake/SK_AshwingDrake"), true  },
			{ TEXT("/Game/Ashbound/Creatures/GiantSpider/M_GiantSpider"),    TEXT("M_GiantSpider"),          TEXT("/Game/Ashbound/Creatures/GiantSpider/T_GiantSpider_BaseColor"),   TEXT("/Game/Ashbound/Creatures/GiantSpider/T_GiantSpider_Normal"),   TEXT("/Game/Ashbound/Creatures/GiantSpider/T_GiantSpider_MetalRough"),   false, FLinearColor::White, 1.0f,  TEXT("/Game/Ashbound/Creatures/GiantSpider/SK_GiantSpider"),  true  },
			{ TEXT("/Game/Ashbound/Creatures/DireWolf/M_DireWolf"),          TEXT("M_DireWolf"),             TEXT("/Game/Ashbound/Creatures/DireWolf/T_DireWolf_BaseColor"),         TEXT("/Game/Ashbound/Creatures/DireWolf/T_DireWolf_Normal"),         TEXT("/Game/Ashbound/Creatures/DireWolf/T_DireWolf_MetalRough"),         false, FLinearColor::White, 1.0f,  TEXT("/Game/Ashbound/Creatures/DireWolf/SK_DireWolf"),        true  },
			{ TEXT("/Game/Ashbound/Props/Buildings/M_SM_GraniteWatchtower"), TEXT("M_SM_GraniteWatchtower"), TEXT("/Game/Ashbound/Props/Buildings/T_SM_GraniteWatchtower_Base"),     TEXT("/Game/Ashbound/Props/Buildings/T_SM_GraniteWatchtower_Normal"),TEXT("/Game/Ashbound/Props/Buildings/T_SM_GraniteWatchtower_ORM"),      true,  FLinearColor(0.68f, 0.70f, 0.74f, 1.0f), 1.15f, TEXT("/Game/Ashbound/Props/Buildings/SM_GraniteWatchtower"), false },
			{ TEXT("/Game/Ashbound/Props/Buildings/M_SM_WolfholdBarracks"),  TEXT("M_SM_WolfholdBarracks"),  TEXT("/Game/Ashbound/Props/Buildings/T_SM_WolfholdBarracks_Base"),      TEXT("/Game/Ashbound/Props/Buildings/T_SM_WolfholdBarracks_Normal"), TEXT("/Game/Ashbound/Props/Buildings/T_SM_WolfholdBarracks_ORM"),       true,  FLinearColor(0.64f, 0.63f, 0.66f, 1.0f), 1.15f, TEXT("/Game/Ashbound/Props/Buildings/SM_WolfholdBarracks"),  false },
			{ TEXT("/Game/Ashbound/Props/Medieval/M_SM_Barrel"),             TEXT("M_SM_Barrel"),            TEXT("/Game/Ashbound/Props/Medieval/T_SM_Barrel_Base"),                 TEXT("/Game/Ashbound/Props/Medieval/T_SM_Barrel_Normal"),            TEXT("/Game/Ashbound/Props/Medieval/T_SM_Barrel_ORM"),                  true,  FLinearColor(0.76f, 0.72f, 0.68f, 1.0f), 1.10f, TEXT("/Game/Ashbound/Props/Medieval/SM_Barrel"),             false },
			{ TEXT("/Game/Ashbound/Props/Medieval/M_SM_Crates"),             TEXT("M_SM_Crates"),            TEXT("/Game/Ashbound/Props/Medieval/T_SM_Crates_Base"),                 TEXT("/Game/Ashbound/Props/Medieval/T_SM_Crates_Normal"),            TEXT("/Game/Ashbound/Props/Medieval/T_SM_Crates_ORM"),                  true,  FLinearColor(0.76f, 0.72f, 0.68f, 1.0f), 1.10f, TEXT("/Game/Ashbound/Props/Medieval/SM_Crates"),             false },
			{ TEXT("/Game/Ashbound/Props/Medieval/M_SM_GrainSacks"),         TEXT("M_SM_GrainSacks"),        TEXT("/Game/Ashbound/Props/Medieval/T_SM_GrainSacks_Base"),             TEXT("/Game/Ashbound/Props/Medieval/T_SM_GrainSacks_Normal"),        TEXT("/Game/Ashbound/Props/Medieval/T_SM_GrainSacks_ORM"),              true,  FLinearColor(0.76f, 0.72f, 0.68f, 1.0f), 1.10f, TEXT("/Game/Ashbound/Props/Medieval/SM_GrainSacks"),         false },
			{ TEXT("/Game/Ashbound/Props/Medieval/M_SM_HayBale"),            TEXT("M_SM_HayBale"),           TEXT("/Game/Ashbound/Props/Medieval/T_SM_HayBale_Base"),                TEXT("/Game/Ashbound/Props/Medieval/T_SM_HayBale_Normal"),           TEXT("/Game/Ashbound/Props/Medieval/T_SM_HayBale_ORM"),                 true,  FLinearColor(0.76f, 0.72f, 0.68f, 1.0f), 1.10f, TEXT("/Game/Ashbound/Props/Medieval/SM_HayBale"),            false },
		};
		int32 Fixed = 0;
		for (const FMatRebuild& E : List)
		{
			UTexture2D* Base = LoadObject<UTexture2D>(nullptr, E.BasePkg);
			UTexture2D* Nrm  = LoadObject<UTexture2D>(nullptr, E.NrmPkg);
			UTexture2D* Pack = LoadObject<UTexture2D>(nullptr, E.PackPkg);
			if (Base) { Base->SRGB = true; Base->CompressionSettings = TC_Default; }
			if (Nrm)  { Nrm->SRGB = false; Nrm->CompressionSettings = TC_Normalmap; }
			if (Pack) { Pack->SRGB = false; Pack->CompressionSettings = TC_Masks; }
			UMaterial* Mat = CreatePBRMaterial(E.MatPkg, E.MatName, Base, Nrm, Pack, E.bIsORM, E.Tint, E.RoughScale);
			if (!Mat) { continue; }
			if (E.bSkeletal)
			{
				bool bNeedsRecompile = false;
				Mat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_SkeletalMesh);
			}
			else
			{
				bool bNeedsRecompile = false;
				Mat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_InstancedStaticMeshes);
			}
			Mat->PreEditChange(nullptr);
			Mat->PostEditChange();
			Mat->MarkPackageDirty();
			SavePkg(Mat);
			if (E.bSkeletal)
			{
				if (USkeletalMesh* Skel = LoadObject<USkeletalMesh>(nullptr, E.MeshPath))
				{
					for (FSkeletalMaterial& SM : Skel->GetMaterials()) { SM.MaterialInterface = Mat; }
					SavePkg(Skel);
				}
			}
			else
			{
				if (UStaticMesh* St = LoadObject<UStaticMesh>(nullptr, E.MeshPath))
				{
					for (int32 I = 0; I < St->GetStaticMaterials().Num(); ++I) { St->SetMaterial(I, Mat); }
					SavePkg(St);
				}
			}
			++Fixed;
			UE_LOG(LogTemp, Display, TEXT("[FixMats] Rebuilt w/ SAMPLERTYPE_Masks: %s (Base=%d Nrm=%d Pack=%d)"),
				E.MatPkg, Base != nullptr, Nrm != nullptr, Pack != nullptr);
		}
		return Fixed == UE_ARRAY_COUNT(List) ? 0 : 1;
	}
	static int32 ImportAvonmereHouse()
	{
		const FString BldTex = TEXT("C:/Dev/Ashbound_Sources/props/MedievalBuildings/Medieval_Buildings_Sampler/Textures");
		const FString DestRoot = TEXT("/Game/Ashbound/Props/Buildings");
		UTexture2D* Base = ImportTexture(BldTex / TEXT("Avonmere_House_II_BaseColor.jpg"), DestRoot / TEXT("T_SM_AvonmereHouse_Base"), TEXT("T_SM_AvonmereHouse_Base"), true, TC_Default);
		UTexture2D* ORM  = ImportTexture(BldTex / TEXT("Avonmere_House_II_ORM.jpg"), DestRoot / TEXT("T_SM_AvonmereHouse_ORM"), TEXT("T_SM_AvonmereHouse_ORM"), false, TC_Masks);
		UTexture2D* Nrm  = ImportTexture(BldTex / TEXT("Avonmere_House_II_Normal.png"), DestRoot / TEXT("T_SM_AvonmereHouse_Normal"), TEXT("T_SM_AvonmereHouse_Normal"), false, TC_Normalmap);
		if (!Base || !ORM || !Nrm)
		{
			UE_LOG(LogTemp, Error, TEXT("[ImportNew] Avonmere texture import incomplete; skipping material and mesh import."));
			return 1;
		}
		// Darkened moody slate/plaster tint so it fits Stormveil Dusk Ash Refuge seamlessly!
		UMaterial* Mat = CreatePBRMaterial(DestRoot / TEXT("M_SM_AvonmereHouse"), TEXT("M_SM_AvonmereHouse"), Base, Nrm, ORM, true, FLinearColor(0.56f, 0.54f, 0.58f, 1.0f), 1.18f);
		if (!Mat)
		{
			return 1;
		}
		bool bNeedsRecompile = false;
		Mat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_InstancedStaticMeshes);
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		if (!SavePkg(Mat))
		{
			return 1;
		}
		// bConvertSceneUnit=true already converts Blender 1m units -> 100cm UE units; pass ScaleFactor=1.0f to avoid 100x double-scaling.
		UStaticMesh* Mesh = ImportStaticFbx(TEXT("C:/Dev/Ashbound_Sources/props/Ready/SM_AvonmereHouse.fbx"), DestRoot / TEXT("SM_AvonmereHouse"), TEXT("SM_AvonmereHouse"), Mat, 1.0f, true);
		if (!Mesh)
		{
			return 1;
		}
		if (Mesh->GetStaticMaterials().IsEmpty())
		{
			Mesh->GetStaticMaterials().Add(FStaticMaterial(Mat));
		}
		else
		{
			for (int32 I = 0; I < Mesh->GetStaticMaterials().Num(); ++I)
			{
				Mesh->SetMaterial(I, Mat);
			}
		}
		return SavePkg(Mesh) ? 0 : 1;
	}

	static USoundWave* ImportWavAsset(const FString& SrcFile, const FString& DestPkg, const FString& AssetName, bool bLooping)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *SrcFile))
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV5] Missing WAV: %s"), *SrcFile);
			return nullptr;
		}
		UPackage* Pkg = CreatePackage(*DestPkg);
		if (FPackageName::DoesPackageExist(DestPkg)) { Pkg->FullyLoad(); }
		USoundFactory* Factory = NewObject<USoundFactory>();
		Factory->SuppressImportDialogs();
		const uint8* Ptr = Bytes.GetData();
		USoundWave* SW = Cast<USoundWave>(Factory->FactoryCreateBinary(
			USoundWave::StaticClass(), Pkg, *AssetName, RF_Public | RF_Standalone, nullptr, TEXT("wav"), Ptr, Ptr + Bytes.Num(), GWarn));
		if (SW)
		{
			SW->bLooping = bLooping;
			FAssetRegistryModule::AssetCreated(SW);
			if (!SavePkg(SW)) { return nullptr; }
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV5] SoundWave OK: %s (Loop=%d Dur=%.2fs)"), *DestPkg, bLooping ? 1 : 0, SW->Duration);
		}
		return SW;
	}

	static UFont* ImportSerifFont(const FString& TtfPath, const FString& FacePkg, const FString& FaceName, const FString& FontPkg, const FString& FontName)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *TtfPath))
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV5] Missing TTF: %s"), *TtfPath);
			return nullptr;
		}
		// Import UFontFace binary payload directly so packaged/runtime Slate loads cleanly!
		UPackage* FPkg = CreatePackage(*FacePkg);
		if (FPackageName::DoesPackageExist(FacePkg)) { FPkg->FullyLoad(); }
		UFontFace* Face = FindObject<UFontFace>(FPkg, *FaceName);
		if (!Face)
		{
			Face = NewObject<UFontFace>(FPkg, *FaceName, RF_Public | RF_Standalone);
		}
		Face->SourceFilename = TtfPath;
		Face->LoadingPolicy = EFontLoadingPolicy::Inline;
		Face->FontFaceData = FFontFaceData::MakeFontFaceData(MoveTemp(Bytes));
		FAssetRegistryModule::AssetCreated(Face);
		if (!SavePkg(Face)) { return nullptr; }

		UPackage* UPkg = CreatePackage(*FontPkg);
		if (FPackageName::DoesPackageExist(FontPkg)) { UPkg->FullyLoad(); }
		UFont* FontObj = FindObject<UFont>(UPkg, *FontName);
		if (!FontObj)
		{
			FontObj = NewObject<UFont>(UPkg, *FontName, RF_Public | RF_Standalone);
		}
		FontObj->FontCacheType = EFontCacheType::Runtime;
		FontObj->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.Reset();
		FTypefaceEntry Entry;
		Entry.Name = TEXT("Default");
		Entry.Font = FFontData(Face);
		FontObj->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.Add(Entry);
		FAssetRegistryModule::AssetCreated(FontObj);
		if (!SavePkg(FontObj)) { return nullptr; }
		UE_LOG(LogTemp, Display, TEXT("[UpgradeV5] Font OK: %s (Face=%s)"), *FontPkg, *FacePkg);
		return FontObj;
	}

	static int32 UpgradeV5Assets()
	{
		UE_LOG(LogTemp, Display, TEXT("[UpgradeV5] === Starting AAA Polish Asset Pipeline ==="));
		bool bAllOk = true;

		// 1. Ambient soundscape + reactive boss music
		const FString AudSrc = TEXT("C:/Dev/Ashbound_Sources/audio_v5");
		const FString AudDst = TEXT("/Game/Ashbound/Audio/Ambient");
		USoundWave* Wind   = ImportWavAsset(AudSrc / TEXT("SFX_Amb_WindLoop.wav"),    AudDst / TEXT("SFX_Amb_WindLoop"),    TEXT("SFX_Amb_WindLoop"),    true);
		USoundWave* Crows  = ImportWavAsset(AudSrc / TEXT("SFX_Amb_CrowCall.wav"),    AudDst / TEXT("SFX_Amb_CrowCall"),    TEXT("SFX_Amb_CrowCall"),    false);
		USoundWave* MusBas = ImportWavAsset(AudSrc / TEXT("MUS_Boss_BaseLoop.wav"),   AudDst / TEXT("MUS_Boss_BaseLoop"),   TEXT("MUS_Boss_BaseLoop"),   true);
		USoundWave* MusPrc = ImportWavAsset(AudSrc / TEXT("MUS_Boss_PercLoop.wav"),   AudDst / TEXT("MUS_Boss_PercLoop"),   TEXT("MUS_Boss_PercLoop"),   true);
		USoundWave* Stngr  = ImportWavAsset(AudSrc / TEXT("SFX_Boss_GateStinger.wav"),AudDst / TEXT("SFX_Boss_GateStinger"),TEXT("SFX_Boss_GateStinger"),false);
		bAllOk &= (Wind && Crows && MusBas && MusPrc && Stngr);

		for (const TCHAR* DAPath : {
			TEXT("/Game/Ashbound/Data/DA_CombatFeedback"),
			TEXT("/Game/Ashbound/Data/DA_GreystoneFeedback"),
			TEXT("/Game/Ashbound/Data/DA_KwangFeedback"),
			TEXT("/Game/Ashbound/Data/DA_SevarogFeedback") })
		{
			UCombatFeedbackDataAsset* DA = LoadObject<UCombatFeedbackDataAsset>(nullptr, DAPath);
			if (!DA)
			{
				UE_LOG(LogTemp, Error, TEXT("[UpgradeV5] Missing feedback asset: %s"), DAPath);
				bAllOk = false;
				continue;
			}
			if (Wind)   { DA->AmbWindLoopSFX = Wind; }
			if (Crows)  { DA->AmbCrowsSFX = Crows; }
			if (MusBas) { DA->BossMusicLoopSFX = MusBas; }
			if (MusPrc) { DA->BossMusicPercSFX = MusPrc; }
			if (Stngr)  { DA->BossGateStingerSFX = Stngr; }
			DA->MarkPackageDirty();
			bAllOk &= SavePkg(DA);
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV5] Wired ambient + boss music -> %s"), DAPath);
		}

		// 2. Regal dark-fantasy Constantia serif font assets
		UFont* SerifReg  = ImportSerifFont(TEXT("C:/Dev/Ashbound_Sources/ui/AshboundSerif.ttf"),
			TEXT("/Game/Ashbound/UI/Fonts/FF_AshboundSerif"), TEXT("FF_AshboundSerif"),
			TEXT("/Game/Ashbound/UI/Fonts/F_AshboundSerif"),  TEXT("F_AshboundSerif"));
		UFont* SerifBold = ImportSerifFont(TEXT("C:/Dev/Ashbound_Sources/ui/AshboundSerifBold.ttf"),
			TEXT("/Game/Ashbound/UI/Fonts/FF_AshboundSerifBold"), TEXT("FF_AshboundSerifBold"),
			TEXT("/Game/Ashbound/UI/Fonts/F_AshboundSerifBold"),  TEXT("F_AshboundSerifBold"));
		bAllOk &= (SerifReg && SerifBold);

		// 3. Satin-matte oiled bay coat + weathered steel roughness on M_Warhorse (kills shiny plastic sheen!)
		{
			UTexture2D* Base = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Mounts/Warhorse/T_Warhorse_BaseColor"));
			UTexture2D* Nrm  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Mounts/Warhorse/T_Warhorse_Normal"));
			UTexture2D* Pack = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Mounts/Warhorse/T_Warhorse_MetalRough"));
			if (Base) { Base->SRGB = true; Base->CompressionSettings = TC_Default; }
			if (Nrm)  { Nrm->SRGB = false; Nrm->CompressionSettings = TC_Normalmap; }
			if (Pack) { Pack->SRGB = false; Pack->CompressionSettings = TC_Masks; }
			UMaterial* HMat = CreatePBRMaterial(TEXT("/Game/Ashbound/Mounts/Warhorse/M_Warhorse"), TEXT("M_Warhorse"), Base, Nrm, Pack, false,
				FLinearColor(0.76f, 0.72f, 0.68f, 1.0f), 1.48f);
			if (HMat)
			{
				UMaterialExpressionConstant* SpecC = NewObject<UMaterialExpressionConstant>(HMat);
				SpecC->R = 0.28f;
				HMat->GetExpressionCollection().AddExpression(SpecC);
				HMat->GetEditorOnlyData()->Specular.Connect(0, SpecC);
				bool bNeedsRecompile = false;
				HMat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_SkeletalMesh);
				HMat->PreEditChange(nullptr);
				HMat->PostEditChange();
				bAllOk &= SavePkg(HMat);
				if (USkeletalMesh* Skel = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Ashbound/Mounts/Warhorse/SK_Warhorse")))
				{
					for (FSkeletalMaterial& SM : Skel->GetMaterials()) { SM.MaterialInterface = HMat; }
					bAllOk &= SavePkg(Skel);
				}
				UE_LOG(LogTemp, Display, TEXT("[UpgradeV5] Rebuilt satin-matte M_Warhorse (RoughScale=1.48, Spec=0.28)"));
			}
			else { bAllOk = false; }
		}

		// 4. True 1D BlendSpace for silky-smooth Warhorse gait crossfading (Idle -> Walk -> Trot -> Canter -> Gallop!)
		{
			USkeleton* HorseSkel = LoadObject<USkeleton>(nullptr, TEXT("/Game/Ashbound/Mounts/Warhorse/SK_Warhorse_Skeleton"));
			if (HorseSkel)
			{
				const FString BSPkg = TEXT("/Game/Ashbound/Mounts/Warhorse/BS_Warhorse_Locomotion");
				UPackage* Pkg = CreatePackage(*BSPkg);
				if (FPackageName::DoesPackageExist(BSPkg)) { Pkg->FullyLoad(); }
				UBlendSpace1D* BS = FindObject<UBlendSpace1D>(Pkg, TEXT("BS_Warhorse_Locomotion"));
				if (!BS)
				{
					UBlendSpaceFactory1D* Factory = NewObject<UBlendSpaceFactory1D>();
					Factory->TargetSkeleton = HorseSkel;
					BS = Cast<UBlendSpace1D>(Factory->FactoryCreateNew(UBlendSpace1D::StaticClass(), Pkg, TEXT("BS_Warhorse_Locomotion"), RF_Public | RF_Standalone, nullptr, GWarn));
				}
				if (BS)
				{
					FBlendParameter& Param = const_cast<FBlendParameter&>(BS->GetBlendParameter(0));
					Param.DisplayName = TEXT("Speed");
					Param.Min = 0.0f;
					Param.Max = 1220.0f;
					Param.GridNum = 5;
					for (int32 I = BS->GetNumberOfBlendSamples() - 1; I >= 0; --I)
					{
						BS->DeleteSample(I);
					}
					int32 AddedSamples = 0;
					auto AddS = [&](const TCHAR* Path, float Speed)
					{
						UAnimSequence* Seq = LoadObject<UAnimSequence>(nullptr, Path);
						if (!Seq)
						{
							UE_LOG(LogTemp, Error, TEXT("[UpgradeV5] Missing gait animation: %s"), Path);
							return;
						}
						if (Seq->GetSkeleton() != HorseSkel)
						{
							UE_LOG(LogTemp, Error, TEXT("[UpgradeV5] Gait animation skeleton mismatch: %s"), Path);
							return;
						}
						BS->AddSample(Seq, FVector(Speed, 0.0f, 0.0f));
						++AddedSamples;
					};
					AddS(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Idle"),   0.0f);
					AddS(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Walk"),   220.0f);
					AddS(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Trot"),   480.0f);
					AddS(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Canter"), 740.0f);
					AddS(TEXT("/Game/Ashbound/Mounts/Warhorse/AS_Horse_Gallop"), 1120.0f);
					if (AddedSamples != 5)
					{
						UE_LOG(LogTemp, Error, TEXT("[UpgradeV5] BS_Warhorse_Locomotion incomplete: %d/5 samples"), AddedSamples);
						bAllOk = false;
					}
					else
					{
						BS->ValidateSampleData();
						BS->ResampleData();
						BS->MarkPackageDirty();
						FAssetRegistryModule::AssetCreated(BS);
						bAllOk &= SavePkg(BS);
						UE_LOG(LogTemp, Display, TEXT("[UpgradeV5] Built BS_Warhorse_Locomotion (5 gait samples, 0..1220)"));
					}
				}
			}
			else { bAllOk = false; }
		}

		// 5. Subtle damp dark-earth hoof scuff decal material (zero white confetti!)
		{
			const FString DecPkg = TEXT("/Game/Ashbound/Materials/M_HoofScuffDecal");
			UPackage* Pkg = CreatePackage(*DecPkg);
			if (FPackageName::DoesPackageExist(DecPkg)) { Pkg->FullyLoad(); }
			UMaterial* Dec = FindObject<UMaterial>(Pkg, TEXT("M_HoofScuffDecal"));
			if (!Dec) { Dec = NewObject<UMaterial>(Pkg, TEXT("M_HoofScuffDecal"), RF_Public | RF_Standalone); }
			Dec->GetExpressionCollection().Empty();
			Dec->MaterialDomain = MD_DeferredDecal;
			Dec->BlendMode = BLEND_Translucent;

			auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Dec);
			auto* Mask = NewObject<UMaterialExpressionCustom>(Dec);
			Mask->OutputType = CMOT_Float1;
			Mask->Code = TEXT("float2 p = (UV - 0.5) * float2(1.15, 0.90); float d = length(p); float ring = exp(-pow((d - 0.24) / 0.14, 2.0)); return saturate(ring * (1.0 - smoothstep(0.28, 0.46, d)) * 0.55);");
			Mask->Inputs.Empty();
			FCustomInput InUV; InUV.InputName = TEXT("UV"); Mask->Inputs.Add(InUV);
			Mask->Inputs[0].Input.Connect(0, UV);

			auto* DirtCol = NewObject<UMaterialExpressionConstant3Vector>(Dec);
			DirtCol->Constant = FLinearColor(0.05f, 0.036f, 0.024f, 1.0f);
			auto* RoughC = NewObject<UMaterialExpressionConstant>(Dec);
			RoughC->R = 0.88f;

			Dec->GetExpressionCollection().AddExpression(UV);
			Dec->GetExpressionCollection().AddExpression(Mask);
			Dec->GetExpressionCollection().AddExpression(DirtCol);
			Dec->GetExpressionCollection().AddExpression(RoughC);
			Dec->GetEditorOnlyData()->BaseColor.Connect(0, DirtCol);
			Dec->GetEditorOnlyData()->Roughness.Connect(0, RoughC);
			Dec->GetEditorOnlyData()->Opacity.Connect(0, Mask);
			Dec->PreEditChange(nullptr);
			Dec->PostEditChange();
			FAssetRegistryModule::AssetCreated(Dec);
			bAllOk &= SavePkg(Dec);
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV5] Built M_HoofScuffDecal"));
		}

		return bAllOk ? 0 : 1;
	}

	static bool UpgradeGrassWind()
	{
		const FString MatPath = TEXT("/Game/Materials/Custom/M_MS_CustomFoliage.M_MS_CustomFoliage");
		UMaterial* Mat = LoadObject<UMaterial>(nullptr, *MatPath);
		if (!Mat)
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV6] Missing M_MS_CustomFoliage"));
			return false;
		}
		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		if (!Ed) { return false; }

		// Safety: refuse to overwrite unrelated WPO logic (only replace empty or our own ASHBOUND_WIND_V1 graph).
		if (Ed->WorldPositionOffset.Expression && !Ed->WorldPositionOffset.Expression->Desc.Contains(TEXT("ASHBOUND_WIND_V1")))
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV6] M_MS_CustomFoliage WPO already connected to non-Ashbound node %s"), *Ed->WorldPositionOffset.Expression->GetName());
			return false;
		}

		// Idempotency: remove previous ASHBOUND_WIND_V1 expressions cleanly before rebuilding.
		TArray<UMaterialExpression*> ToRemove;
		for (UMaterialExpression* Expr : Mat->GetExpressionCollection().Expressions)
		{
			if (Expr && Expr->Desc.Contains(TEXT("ASHBOUND_WIND_V1")))
			{
				ToRemove.Add(Expr);
			}
		}
		Ed->WorldPositionOffset.Expression = nullptr;
		for (UMaterialExpression* Expr : ToRemove)
		{
			Mat->GetExpressionCollection().RemoveExpression(Expr);
		}

		auto Tag = [](UMaterialExpression* E) { E->Desc = TEXT("ASHBOUND_WIND_V1"); return E; };
		auto* WP = NewObject<UMaterialExpressionWorldPosition>(Mat);
		Tag(WP);
		auto* LP = NewObject<UMaterialExpressionLocalPosition>(Mat);
		LP->IncludedOffsets = EPositionIncludedOffsets::ExcludeOffsets;
		LP->LocalOrigin = ELocalPositionOrigin::Instance;
		Tag(LP);
		auto* TimeN = NewObject<UMaterialExpressionTime>(Mat);
		Tag(TimeN);
		auto* StrParam = NewObject<UMaterialExpressionScalarParameter>(Mat);
		StrParam->ParameterName = TEXT("WindStrength");
		StrParam->DefaultValue = 0.0f; // Keeps Burnt_Grass ground planes completely static!
		Tag(StrParam);

		auto* Wind = NewObject<UMaterialExpressionCustom>(Mat);
		Wind->OutputType = CMOT_Float3;
		Wind->Code = TEXT(
			"float h = saturate(LP.z / 30.0); "
			"float mask = h * h; "
			"float t = T * 1.65; "
			"float phase = dot(WP.xy, float2(0.0032, 0.0024)); "
			"float gust = 0.55 + 0.45 * sin(T * 0.48 + dot(WP.xy, float2(0.00055, -0.00038))); "
			"float swayX = sin(t + phase) * 3.8 + sin(t * 2.3 + phase * 1.9) * 1.2; "
			"float swayY = cos(t * 0.85 + phase * 1.3) * 2.1; "
			"return float3(swayX, swayY, -abs(swayX) * 0.14) * mask * gust * Strength;");
		Wind->Inputs.Empty();
		FCustomInput InWP;  InWP.InputName = TEXT("WP"); Wind->Inputs.Add(InWP);
		FCustomInput InLP;  InLP.InputName = TEXT("LP"); Wind->Inputs.Add(InLP);
		FCustomInput InT;   InT.InputName = TEXT("T");   Wind->Inputs.Add(InT);
		FCustomInput InStr; InStr.InputName = TEXT("Strength"); Wind->Inputs.Add(InStr);
		Wind->Inputs[0].Input.Connect(0, WP);
		Wind->Inputs[1].Input.Connect(0, LP);
		Wind->Inputs[2].Input.Connect(0, TimeN);
		Wind->Inputs[3].Input.Connect(0, StrParam);
		Tag(Wind);

		Mat->GetExpressionCollection().AddExpression(WP);
		Mat->GetExpressionCollection().AddExpression(LP);
		Mat->GetExpressionCollection().AddExpression(TimeN);
		Mat->GetExpressionCollection().AddExpression(StrParam);
		Mat->GetExpressionCollection().AddExpression(Wind);
		Ed->WorldPositionOffset.Connect(0, Wind);
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		bool bOk = SavePkg(Mat);
		UE_LOG(LogTemp, Display, TEXT("[UpgradeV6] Wired WindStrength WPO onto M_MS_CustomFoliage (default=0.0, saved=%d)"), bOk ? 1 : 0);

		const TPair<const TCHAR*, float> GrassMIs[] = {
			{ TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/MI_Dry_Grass_tbbqejqr.MI_Dry_Grass_tbbqejqr"), 1.0f },
			{ TEXT("/Game/MS/3D/Dry_Grass_tbbqejqr/MI_Dry_Grass_tbbqejqr_Billboard.MI_Dry_Grass_tbbqejqr_Billboard"), 0.65f },
		};
		for (const auto& Entry : GrassMIs)
		{
			UMaterialInstanceConstant* MIC = LoadObject<UMaterialInstanceConstant>(nullptr, Entry.Key);
			if (!MIC)
			{
				UE_LOG(LogTemp, Error, TEXT("[UpgradeV6] Missing grass MI: %s"), Entry.Key);
				bOk = false;
				continue;
			}
			MIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("WindStrength")), Entry.Value);
			MIC->PreEditChange(nullptr);
			MIC->PostEditChange();
			bOk &= SavePkg(MIC);
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV6] Enabled WindStrength=%.2f on %s"), Entry.Value, Entry.Key);
		}
		return bOk;
	}

	static bool WireUpperBodyMountedSlashInABP()
	{
		UAnimBlueprint* ABP = LoadObject<UAnimBlueprint>(nullptr, TEXT("/Game/Ashbound/Animations/Greystone/ABP_Greystone"));
		if (!ABP)
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV6] Missing ABP_Greystone"));
			return false;
		}
		UEdGraph* AnimGraph = nullptr;
		for (UEdGraph* G : ABP->FunctionGraphs)
		{
			if (G && G->GetFName() == TEXT("AnimGraph")) { AnimGraph = G; break; }
		}
		if (!AnimGraph)
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV6] Missing AnimGraph in ABP_Greystone"));
			return false;
		}
		const UEdGraphSchema* Schema = AnimGraph->GetSchema();
		if (!Schema) { return false; }

		// Idempotency: restore original LocoOut -> Slot -> Downstream links if re-running!
		TArray<UEdGraphNode*> OldNodes;
		for (UEdGraphNode* N : AnimGraph->Nodes)
		{
			if (N && N->NodeComment.Contains(TEXT("ASHBOUND_MOUNTED_SLASH_V1")))
			{
				OldNodes.Add(N);
			}
		}
		if (OldNodes.Num() > 0)
		{
			UEdGraphPin* OldLocoOut = nullptr;
			UEdGraphPin* OldDownstreamIn = nullptr;
			UAnimGraphNode_Slot* ExistingSlot = nullptr;
			for (UEdGraphNode* N : OldNodes)
			{
				if (UAnimGraphNode_SaveCachedPose* SCP = Cast<UAnimGraphNode_SaveCachedPose>(N))
				{
					if (SCP->CacheName == TEXT("AshboundLocoBase"))
					{
						for (UEdGraphPin* P : SCP->Pins)
						{
							if (P && P->Direction == EGPD_Input && P->LinkedTo.Num() > 0)
							{
								OldLocoOut = P->LinkedTo[0];
							}
						}
					}
				}
				else if (UAnimGraphNode_BlendListByBool* BB = Cast<UAnimGraphNode_BlendListByBool>(N))
				{
					for (UEdGraphPin* P : BB->Pins)
					{
						if (P && P->Direction == EGPD_Output && P->LinkedTo.Num() > 0)
						{
							OldDownstreamIn = P->LinkedTo[0];
						}
					}
				}
			}
			for (UEdGraphNode* N : AnimGraph->Nodes)
			{
				if (UAnimGraphNode_Slot* S = Cast<UAnimGraphNode_Slot>(N); S && S->Node.SlotName == TEXT("DefaultSlot"))
				{
					ExistingSlot = S;
					break;
				}
			}
			for (UEdGraphNode* N : OldNodes)
			{
				N->BreakAllNodeLinks();
				AnimGraph->RemoveNode(N);
			}
			if (ExistingSlot && OldLocoOut && OldDownstreamIn)
			{
				for (UEdGraphPin* P : ExistingSlot->Pins)
				{
					if (P && P->Direction == EGPD_Input) { P->BreakAllPinLinks(); Schema->TryCreateConnection(OldLocoOut, P); }
					if (P && P->Direction == EGPD_Output) { P->BreakAllPinLinks(); Schema->TryCreateConnection(P, OldDownstreamIn); }
				}
			}
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV6] Removed %d previous ASHBOUND_MOUNTED_SLASH_V1 nodes"), OldNodes.Num());
		}

		UAnimGraphNode_Slot* DefaultSlot = nullptr;
		for (UEdGraphNode* N : AnimGraph->Nodes)
		{
			if (UAnimGraphNode_Slot* S = Cast<UAnimGraphNode_Slot>(N))
			{
				UE_LOG(LogTemp, Display, TEXT("[UpgradeV6] Found Slot node: %s (SlotName=%s)"), *S->GetName(), *S->Node.SlotName.ToString());
				if (S->Node.SlotName == TEXT("DefaultSlot")) { DefaultSlot = S; }
			}
		}
		if (!DefaultSlot)
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV6] Missing DefaultSlot node in ABP_Greystone"));
			return false;
		}
		UEdGraphPin* SlotIn = nullptr;
		UEdGraphPin* SlotOut = nullptr;
		for (UEdGraphPin* P : DefaultSlot->Pins)
		{
			if (!P) { continue; }
			if (P->Direction == EGPD_Input && P->PinName == TEXT("Source")) { SlotIn = P; }
			else if (P->Direction == EGPD_Output && P->PinName == TEXT("Pose")) { SlotOut = P; }
		}
		if (!SlotIn || !SlotOut || SlotIn->LinkedTo.Num() != 1 || SlotOut->LinkedTo.Num() != 1)
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV6] Unexpected DefaultSlot links (In=%d Out=%d)"),
				SlotIn ? SlotIn->LinkedTo.Num() : -1, SlotOut ? SlotOut->LinkedTo.Num() : -1);
			return false;
		}

		UEdGraphPin* LocoOut = SlotIn->LinkedTo[0];
		UEdGraphPin* DownstreamIn = SlotOut->LinkedTo[0];
		SlotIn->BreakAllPinLinks();
		SlotOut->BreakAllPinLinks();

		// Validate pins before breaking links, and collect created nodes for clean rollback on error.
		TArray<UEdGraphNode*> CreatedNodes;
		const int32 BaseX = DefaultSlot->NodePosX;
		const int32 BaseY = DefaultSlot->NodePosY;
		auto MakeSave = [&](const TCHAR* Name, int32 X, int32 Y) -> UAnimGraphNode_SaveCachedPose*
		{
			FGraphNodeCreator<UAnimGraphNode_SaveCachedPose> C(*AnimGraph);
			auto* N = C.CreateNode();
			N->NodePosX = X; N->NodePosY = Y;
			N->NodeComment = TEXT("ASHBOUND_MOUNTED_SLASH_V1");
			N->CacheName = Name;
			C.Finalize();
			CreatedNodes.Add(N);
			return N;
		};
		auto MakeUse = [&](UAnimGraphNode_SaveCachedPose* Src, int32 X, int32 Y) -> UAnimGraphNode_UseCachedPose*
		{
			FGraphNodeCreator<UAnimGraphNode_UseCachedPose> C(*AnimGraph);
			auto* N = C.CreateNode();
			N->NodePosX = X; N->NodePosY = Y;
			N->NodeComment = TEXT("ASHBOUND_MOUNTED_SLASH_V1");
			N->SaveCachedPoseNode = Src;
			N->Node.CachePoseName = FName(*Src->CacheName);
			C.Finalize();
			CreatedNodes.Add(N);
			return N;
		};
		auto FirstPin = [](UEdGraphNode* Node, EEdGraphPinDirection Dir) -> UEdGraphPin*
		{
			for (UEdGraphPin* P : Node->Pins) { if (P && P->Direction == Dir) { return P; } }
			return nullptr;
		};
		auto FindPinNamed = [](UEdGraphNode* Node, const TCHAR* Name) -> UEdGraphPin*
		{
			for (UEdGraphPin* P : Node->Pins) { if (P && P->PinName == Name) { return P; } }
			return nullptr;
		};

		// Evaluate DefaultSlot exactly once via SaveCachedPose so notifies never double-fire!
		auto* SaveLoco = MakeSave(TEXT("AshboundLocoBase"), BaseX - 360, BaseY - 140);
		auto* UseLocoForSlot = MakeUse(SaveLoco, BaseX - 180, BaseY);
		auto* SaveSlot = MakeSave(TEXT("AshboundSlotPose"), BaseX + 220, BaseY);
		auto* UseLocoBase = MakeUse(SaveLoco, BaseX + 220, BaseY + 180);
		auto* UseSlotUpper = MakeUse(SaveSlot, BaseX + 220, BaseY + 260);
		auto* UseSlotGround = MakeUse(SaveSlot, BaseX + 520, BaseY + 80);

		FGraphNodeCreator<UAnimGraphNode_LayeredBoneBlend> LC(*AnimGraph);
		auto* Layered = LC.CreateNode();
		Layered->NodePosX = BaseX + 500; Layered->NodePosY = BaseY + 220;
		Layered->NodeComment = TEXT("ASHBOUND_MOUNTED_SLASH_V1");
		Layered->Node.LayerSetup.Reset();
		FInputBlendPose UpperLayer;
		FBranchFilter SpineFilter;
		SpineFilter.BoneName = TEXT("spine_01");
		SpineFilter.BlendDepth = 0;
		UpperLayer.BranchFilters.Add(SpineFilter);
		Layered->Node.LayerSetup.Add(UpperLayer);
		Layered->Node.BlendWeights.Reset();
		Layered->Node.BlendWeights.Add(1.0f);
		Layered->Node.bMeshSpaceRotationBlend = true;
		LC.Finalize();
		CreatedNodes.Add(Layered);

		FGraphNodeCreator<UAnimGraphNode_BlendListByBool> BC(*AnimGraph);
		auto* BlendBool = BC.CreateNode();
		BlendBool->NodePosX = BaseX + 820; BlendBool->NodePosY = BaseY + 120;
		BlendBool->NodeComment = TEXT("ASHBOUND_MOUNTED_SLASH_V1");
		BC.Finalize();
		CreatedNodes.Add(BlendBool);

		FGraphNodeCreator<UK2Node_VariableGet> VC(*AnimGraph);
		auto* GetMounted = VC.CreateNode();
		GetMounted->NodePosX = BaseX + 640; GetMounted->NodePosY = BaseY + 420;
		GetMounted->NodeComment = TEXT("ASHBOUND_MOUNTED_SLASH_V1");
		GetMounted->VariableReference.SetSelfMember(TEXT("bIsMounted"));
		VC.Finalize();
		CreatedNodes.Add(GetMounted);

		bool bOk = true;
		bOk &= Schema->TryCreateConnection(LocoOut, FirstPin(SaveLoco, EGPD_Input));
		bOk &= Schema->TryCreateConnection(FirstPin(UseLocoForSlot, EGPD_Output), SlotIn);
		bOk &= Schema->TryCreateConnection(SlotOut, FirstPin(SaveSlot, EGPD_Input));
		bOk &= Schema->TryCreateConnection(FirstPin(UseLocoBase, EGPD_Output), FindPinNamed(Layered, TEXT("BasePose")));
		bOk &= Schema->TryCreateConnection(FirstPin(UseSlotUpper, EGPD_Output), FindPinNamed(Layered, TEXT("BlendPoses_0")));
		bOk &= Schema->TryCreateConnection(FirstPin(Layered, EGPD_Output), FindPinNamed(BlendBool, TEXT("BlendPose_0"))); // True = mounted upper-body!
		bOk &= Schema->TryCreateConnection(FirstPin(UseSlotGround, EGPD_Output), FindPinNamed(BlendBool, TEXT("BlendPose_1"))); // False = full-body grounded!
		bOk &= Schema->TryCreateConnection(FirstPin(GetMounted, EGPD_Output), FindPinNamed(BlendBool, TEXT("bActiveValue")));
		bOk &= Schema->TryCreateConnection(FirstPin(BlendBool, EGPD_Output), DownstreamIn);

		if (!bOk)
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV6] One or more AnimGraph connections failed in ABP_Greystone — rolling back!"));
			for (UEdGraphPin* P : Layered->Pins) { UE_LOG(LogTemp, Error, TEXT("  Layered pin: %s (%d)"), *P->PinName.ToString(), (int32)P->Direction); }
			for (UEdGraphPin* P : BlendBool->Pins) { UE_LOG(LogTemp, Error, TEXT("  BlendBool pin: %s (%d)"), *P->PinName.ToString(), (int32)P->Direction); }
			for (UEdGraphNode* Node : CreatedNodes)
			{
				if (Node) { Node->BreakAllNodeLinks(); AnimGraph->RemoveNode(Node); }
			}
			SlotIn->BreakAllPinLinks();
			SlotOut->BreakAllPinLinks();
			Schema->TryCreateConnection(LocoOut, SlotIn);
			Schema->TryCreateConnection(SlotOut, DownstreamIn);
			return false;
		}

		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(ABP);
		FKismetEditorUtilities::CompileBlueprint(ABP);
		const bool bSaved = (ABP->Status != BS_Error) && SavePkg(ABP);
		UE_LOG(LogTemp, Display, TEXT("[UpgradeV6] Wired upper-body mounted slash (LayeredBoneBlend @ spine_01) in ABP_Greystone! Status=%d Saved=%d"),
			(int32)ABP->Status, bSaved ? 1 : 0);
		return bSaved;
	}

	static int32 UpgradeV6Assets()
	{
		UE_LOG(LogTemp, Display, TEXT("[UpgradeV6] === Starting Grass Wind Sway + Upper-Body Mounted Slash ==="));
		const bool bWindOk = UpgradeGrassWind();
		const bool bABPOk = WireUpperBodyMountedSlashInABP();
		return (bWindOk && bABPOk) ? 0 : 1;
	}

	static UTexture2D* ImportUITexture(const FString& SrcPng, const FString& DestPkg, const FString& Name)
	{
		UTexture2D* Tex = ImportTexture(SrcPng, DestPkg, Name, true, TC_Default);
		if (Tex)
		{
			Tex->LODGroup = TEXTUREGROUP_UI;
			Tex->NeverStream = true;
			Tex->AddressX = TA_Clamp;
			Tex->AddressY = TA_Clamp;
			Tex->UpdateResource();
			if (!SavePkg(Tex))
			{
				UE_LOG(LogTemp, Error, TEXT("[UpgradeV7] Failed to save UI texture settings: %s"), *DestPkg);
				return nullptr;
			}
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV7] Imported UI texture OK: %s"), *DestPkg);
		}
		return Tex;
	}

	static int32 UpgradeV7Assets()
	{
		UE_LOG(LogTemp, Display, TEXT("[UpgradeV7] === Starting AAA Visual Cohesion Pass ==="));
		bool bAllOk = true;

		// 1. Feathered banner scrim, forged slot gradient, and dark parchment map vignette
		const FString UISrc = TEXT("C:/Dev/Ashbound_Sources/ui");
		bAllOk &= (ImportUITexture(UISrc / TEXT("T_TitleBannerScrim.png"), TEXT("/Game/Ashbound/UI/T_TitleBannerScrim"), TEXT("T_TitleBannerScrim")) != nullptr);
		bAllOk &= (ImportUITexture(UISrc / TEXT("T_SlotGradient.png"),     TEXT("/Game/Ashbound/UI/T_SlotGradient"),     TEXT("T_SlotGradient")) != nullptr);
		bAllOk &= (ImportUITexture(UISrc / TEXT("T_MapVignette.png"),      TEXT("/Game/Ashbound/UI/T_MapVignette"),      TEXT("T_MapVignette")) != nullptr);

		// 2. M_Warhorse: micro-grain coat/leather roughness breakup + deeper oiled bay tone (matches Paragon hero detail!)
		{
			UTexture2D* Base = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Mounts/Warhorse/T_Warhorse_BaseColor"));
			UTexture2D* Nrm  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Mounts/Warhorse/T_Warhorse_Normal"));
			UTexture2D* Pack = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Mounts/Warhorse/T_Warhorse_MetalRough"));
			if (!Base || !Nrm || !Pack)
			{
				UE_LOG(LogTemp, Error, TEXT("[UpgradeV7] Missing Warhorse texture(s) (Base=%d Nrm=%d Pack=%d)"),
					Base != nullptr, Nrm != nullptr, Pack != nullptr);
				bAllOk = false;
			}
			else
			{
				Base->SRGB = true; Base->CompressionSettings = TC_Default; Base->UpdateResource(); bAllOk &= SavePkg(Base);
				Nrm->SRGB = false; Nrm->CompressionSettings = TC_Normalmap; Nrm->UpdateResource(); bAllOk &= SavePkg(Nrm);
				Pack->SRGB = false; Pack->CompressionSettings = TC_Masks; Pack->UpdateResource(); bAllOk &= SavePkg(Pack);
				UMaterial* HMat = CreatePBRMaterial(TEXT("/Game/Ashbound/Mounts/Warhorse/M_Warhorse"), TEXT("M_Warhorse"), Base, Nrm, Pack, false,
					FLinearColor(0.70f, 0.64f, 0.59f, 1.0f), 1.35f);
				if (HMat)
				{
					// High-frequency hash micro-grain (ZERO sinusoidal zebra stripes!) blended gently with satin leather roughness.
					auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(HMat);
					auto* Grain = NewObject<UMaterialExpressionCustom>(HMat);
					Grain->OutputType = CMOT_Float1;
					Grain->Code = TEXT("float2 c = floor(UV * 512.0); float h = frac(sin(dot(c, float2(12.9898, 78.233))) * 43758.5453); return lerp(0.64, 0.84, h);");
					Grain->Inputs.Empty();
					FCustomInput GIn; GIn.InputName = TEXT("UV"); Grain->Inputs.Add(GIn);
					Grain->Inputs[0].Input.Connect(0, UV);
					auto* SpecC = NewObject<UMaterialExpressionConstant>(HMat);
					SpecC->R = 0.28f;
					HMat->GetExpressionCollection().AddExpression(UV);
					HMat->GetExpressionCollection().AddExpression(Grain);
					HMat->GetExpressionCollection().AddExpression(SpecC);
					HMat->GetEditorOnlyData()->Roughness.Connect(0, Grain);
					HMat->GetEditorOnlyData()->Specular.Connect(0, SpecC);
					bool bNeedsRecompile = false;
					HMat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_SkeletalMesh);
					HMat->PreEditChange(nullptr);
					HMat->PostEditChange();
					bAllOk &= SavePkg(HMat);
					if (USkeletalMesh* Skel = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Ashbound/Mounts/Warhorse/SK_Warhorse")))
					{
						for (FSkeletalMaterial& SM : Skel->GetMaterials()) { SM.MaterialInterface = HMat; }
						bAllOk &= SavePkg(Skel);
					}
					else
					{
						UE_LOG(LogTemp, Error, TEXT("[UpgradeV7] Missing SK_Warhorse"));
						bAllOk = false;
					}
					UE_LOG(LogTemp, Display, TEXT("[UpgradeV7] Rebuilt micro-grain satin M_Warhorse (hash grain, zero stripes)"));
				}
				else { bAllOk = false; }
			}
		}

		// 3. M_AshwingDrake: weather pale cream wing membranes into dark smoked-parchment dragon hide!
		{
			UTexture2D* Base = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Creatures/AshwingDrake/T_AshwingDrake_BaseColor"));
			UTexture2D* Nrm  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Creatures/AshwingDrake/T_AshwingDrake_Normal"));
			UTexture2D* Pack = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/Creatures/AshwingDrake/T_AshwingDrake_MetalRough"));
			if (!Base || !Nrm || !Pack)
			{
				UE_LOG(LogTemp, Error, TEXT("[UpgradeV7] Missing AshwingDrake texture(s) (Base=%d Nrm=%d Pack=%d)"),
					Base != nullptr, Nrm != nullptr, Pack != nullptr);
				bAllOk = false;
			}
			else
			{
				Base->SRGB = true; Base->CompressionSettings = TC_Default; Base->UpdateResource(); bAllOk &= SavePkg(Base);
				Nrm->SRGB = false; Nrm->CompressionSettings = TC_Normalmap; Nrm->UpdateResource(); bAllOk &= SavePkg(Nrm);
				Pack->SRGB = false; Pack->CompressionSettings = TC_Masks; Pack->UpdateResource(); bAllOk &= SavePkg(Pack);
				UMaterial* DMat = CreatePBRMaterial(TEXT("/Game/Ashbound/Creatures/AshwingDrake/M_AshwingDrake"), TEXT("M_AshwingDrake"), Base, Nrm, Pack, false,
					FLinearColor(0.56f, 0.49f, 0.44f, 1.0f), 1.38f);
				if (DMat)
				{
					auto* SpecC = NewObject<UMaterialExpressionConstant>(DMat);
					SpecC->R = 0.30f;
					DMat->GetExpressionCollection().AddExpression(SpecC);
					DMat->GetEditorOnlyData()->Specular.Connect(0, SpecC);
					bool bNeedsRecompile = false;
					DMat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_SkeletalMesh);
					DMat->PreEditChange(nullptr);
					DMat->PostEditChange();
					bAllOk &= SavePkg(DMat);
					if (USkeletalMesh* Skel = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Ashbound/Creatures/AshwingDrake/SK_AshwingDrake")))
					{
						for (FSkeletalMaterial& SM : Skel->GetMaterials()) { SM.MaterialInterface = DMat; }
						bAllOk &= SavePkg(Skel);
					}
					else
					{
						UE_LOG(LogTemp, Error, TEXT("[UpgradeV7] Missing SK_AshwingDrake"));
						bAllOk = false;
					}
					UE_LOG(LogTemp, Display, TEXT("[UpgradeV7] Rebuilt weathered smoked-parchment M_AshwingDrake"));
				}
				else { bAllOk = false; }
			}
		}

		// 4. M_VFX_AmbientAsh & M_VFX_AshEmbers: soften stray white diagonal streaks into subtle dark warm ember motes!
		for (const TCHAR* VFXPkg : { TEXT("/Game/Ashbound/Materials/M_VFX_AmbientAsh"), TEXT("/Game/Ashbound/Materials/M_VFX_AshEmbers") })
		{
			const bool bIsEmber = FString(VFXPkg).Contains(TEXT("Embers"));
			if (UMaterial* AshMat = LoadObject<UMaterial>(nullptr, VFXPkg))
			{
				AshMat->GetExpressionCollection().Empty();
				AshMat->BlendMode = BLEND_Translucent;
				AshMat->SetShadingModel(MSM_Unlit);
				auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(AshMat);
				auto* AlphaC = NewObject<UMaterialExpressionCustom>(AshMat);
				AlphaC->OutputType = CMOT_Float1;
				AlphaC->Code = bIsEmber
					? TEXT("float d = length(UV - 0.5) * 2.0; return saturate(pow(saturate(1.0 - d), 2.6) * 0.45);")
					: TEXT("float d = length(UV - 0.5) * 2.0; return saturate(pow(saturate(1.0 - d), 2.4) * 0.30);");
				AlphaC->Inputs.Empty();
				FCustomInput AUV; AUV.InputName = TEXT("UV"); AlphaC->Inputs.Add(AUV);
				AlphaC->Inputs[0].Input.Connect(0, UV);
				auto* ColC = NewObject<UMaterialExpressionConstant3Vector>(AshMat);
				ColC->Constant = bIsEmber ? FLinearColor(0.85f, 0.36f, 0.10f, 1.0f) : FLinearColor(0.28f, 0.20f, 0.14f, 1.0f);
				AshMat->GetExpressionCollection().AddExpression(UV);
				AshMat->GetExpressionCollection().AddExpression(AlphaC);
				AshMat->GetExpressionCollection().AddExpression(ColC);
				AshMat->GetEditorOnlyData()->EmissiveColor.Connect(0, ColC);
				AshMat->GetEditorOnlyData()->Opacity.Connect(0, AlphaC);
				bool bNeedsRecompile = false;
				AshMat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_NiagaraSprites);
				AshMat->PreEditChange(nullptr);
				AshMat->PostEditChange();
				bAllOk &= SavePkg(AshMat);
				UE_LOG(LogTemp, Display, TEXT("[UpgradeV7] Softened %s"), VFXPkg);
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("[UpgradeV7] Missing VFX material: %s"), VFXPkg);
				bAllOk = false;
			}
		}

		// 5. SM_ArchWay_01_N1: replace WorldGridMaterial with real weathered stone Megascans material!
		{
			UStaticMesh* ArchSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CustomAssets/Arch/SM_ArchWay_01_N1"));
			UMaterialInterface* StoneMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MS/3D/Quarry_Cliff_ubhubhyda/Smart/MI_ubhubhyda_Smart"));
			if (!StoneMat) { StoneMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashbound/World/M_AshboundWorldPBR")); }
			if (ArchSM && StoneMat)
			{
				bool bReplacedAny = false;
				for (FStaticMaterial& SM : ArchSM->GetStaticMaterials())
				{
					if (!SM.MaterialInterface || SM.MaterialInterface->GetName().Contains(TEXT("WorldGrid")))
					{
						SM.MaterialInterface = StoneMat;
						bReplacedAny = true;
					}
				}
				if (bReplacedAny)
				{
					ArchSM->MarkPackageDirty();
					bAllOk &= SavePkg(ArchSM);
					UE_LOG(LogTemp, Display, TEXT("[UpgradeV7] Fixed SM_ArchWay_01_N1 stone material -> %s"), *StoneMat->GetPathName());
				}
				else
				{
					UE_LOG(LogTemp, Display, TEXT("[UpgradeV7] SM_ArchWay_01_N1 already using non-WorldGrid material"));
				}
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("[UpgradeV7] Missing SM_ArchWay_01_N1 or stone material"));
				bAllOk = false;
			}
		}

		return bAllOk ? 0 : 1;
	}

	static int32 UpgradeV8Assets()
	{
		UE_LOG(LogTemp, Display, TEXT("[UpgradeV8] === Starting Material, Lighting & VFX Cohesion Pass ==="));
		bool bAllOk = true;

		// 1. Pin UI icon textures non-streaming in TEXTUREGROUP_UI so frame 1 never renders grey cards.
		for (const TCHAR* IconPkg : {
			TEXT("/Game/Ashbound/UI/Icons/T_Icon_Sword"),
			TEXT("/Game/Ashbound/UI/Icons/T_Icon_Axe"),
			TEXT("/Game/Ashbound/UI/Icons/T_Icon_WarHammer"),
			TEXT("/Game/Ashbound/UI/Icons/T_Icon_Armor") })
		{
			if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, IconPkg))
			{
				Tex->NeverStream = true;
				Tex->LODGroup = TEXTUREGROUP_UI;
				Tex->UpdateResource();
				Tex->MarkPackageDirty();
				bAllOk &= SavePkg(Tex);
				UE_LOG(LogTemp, Display, TEXT("[UpgradeV8] Pinned UI icon: %s"), IconPkg);
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("[UpgradeV8] Missing UI icon: %s"), IconPkg);
				bAllOk = false;
			}
		}

		// 2. Kill blinding over-bright albedo/specular on Furnace & Lanterns (ACES clipped them pure white!).
		if (UMaterialInstanceConstant* FurnMIC = LoadObject<UMaterialInstanceConstant>(nullptr, TEXT("/Game/Meshes/Furnace/MI_Furnace")))
		{
			FurnMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ALBEDO_Intensity")), 0.72f);
			FurnMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SPECULAR")), 0.28f);
			FurnMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FUZZ_EdgeBrightness")), 0.22f);
			FurnMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ALBEDO_Overlay_Strength")), 0.35f);
			FurnMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ALBEDO_Color_Overlay")), FLinearColor(0.46f, 0.42f, 0.39f, 1.0f));
			FurnMIC->PreEditChange(nullptr);
			FurnMIC->PostEditChange();
			bAllOk &= SavePkg(FurnMIC);
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV8] Tamed MI_Furnace (albedo=0.72, spec=0.28, soot overlay)"));
		}
		else { UE_LOG(LogTemp, Error, TEXT("[UpgradeV8] Missing MI_Furnace")); bAllOk = false; }

		if (UMaterialInstanceConstant* Lant1 = LoadObject<UMaterialInstanceConstant>(nullptr, TEXT("/Game/Meshes/Lantern/MI_Lantern_01")))
		{
			Lant1->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ALBEDO_Intensity")), 0.85f);
			Lant1->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SPECULAR")), 0.28f);
			Lant1->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FUZZ_EdgeBrightness")), 0.22f);
			Lant1->PreEditChange(nullptr);
			Lant1->PostEditChange();
			bAllOk &= SavePkg(Lant1);
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV8] Tamed MI_Lantern_01"));
		}
		else { UE_LOG(LogTemp, Error, TEXT("[UpgradeV8] Missing MI_Lantern_01")); bAllOk = false; }

		if (UMaterialInstanceConstant* Lant0 = LoadObject<UMaterialInstanceConstant>(nullptr, TEXT("/Game/CustomAssets/Lantern_00/MI_Lantern_00")))
		{
			Lant0->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Albedo Modulation Intensity")), 0.85f);
			Lant0->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("RoughnessAmount")), 0.72f);
			Lant0->PreEditChange(nullptr);
			Lant0->PostEditChange();
			bAllOk &= SavePkg(Lant0);
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV8] Tamed MI_Lantern_00"));
		}
		else { UE_LOG(LogTemp, Error, TEXT("[UpgradeV8] Missing MI_Lantern_00")); bAllOk = false; }

		// 3. Remove bright white shore-wetness stripe on Gothic Church Arch & weather to warm-grey stone.
		if (UMaterialInstanceConstant* ArchMIC = LoadObject<UMaterialInstanceConstant>(nullptr, TEXT("/Game/MS/3D/Modular_Church_Ruin_Stone_Arch_02_xjurabvs/MI_Modular_Church_Ruin_Stone_Arch_02_xjurabvs_01")))
		{
			ArchMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Shore Wetness Height 01")), 0.0f);
			ArchMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Shore Wetness Height 02")), 0.0f);
			ArchMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Shore Wetness - Roughness Overwrite")), 0.86f);
			ArchMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Shore Wetness - Additional Spec")), 0.0f);
			ArchMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Specular Max")), 0.36f);
			ArchMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Normal Spec occlusion Amount")), 0.8f);
			ArchMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("RGB Noise - Intensity")), 0.35f);
			ArchMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Shore Wetness Base Color 01")), FLinearColor(0.20f, 0.19f, 0.18f, 1.0f));
			ArchMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Shore Wetness Base Color 02")), FLinearColor(0.15f, 0.14f, 0.13f, 1.0f));
			ArchMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Base - Albedo Tint")), FLinearColor(0.64f, 0.61f, 0.57f, 1.0f));
			ArchMIC->PreEditChange(nullptr);
			ArchMIC->PostEditChange();
			bAllOk &= SavePkg(ArchMIC);
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV8] Weathered MI_Modular_Church_Ruin_Stone_Arch_02_xjurabvs_01 (cleared white shore wetness)"));
		}
		else { UE_LOG(LogTemp, Error, TEXT("[UpgradeV8] Missing ArchGothic MIC")); bAllOk = false; }

		// 4. Rebuild M_VFX_FlameFire as soft warm translucent ember flame (kills white-green additive blowout inside hearth!).
		if (UMaterial* FlameMat = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/Materials/M_VFX_FlameFire")))
		{
			FlameMat->GetExpressionCollection().Empty();
			FlameMat->BlendMode = BLEND_Translucent;
			FlameMat->SetShadingModel(MSM_Unlit);
			auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(FlameMat);
			auto* AlphaC = NewObject<UMaterialExpressionCustom>(FlameMat);
			AlphaC->OutputType = CMOT_Float1;
			AlphaC->Code = TEXT("float2 p = float2((UV.x - 0.5) * 2.1, UV.y); float r = length(float2(p.x, (p.y - 0.32) * 1.35)); float fadeTop = saturate(1.0 - UV.y); return saturate(pow(saturate(1.0 - r), 1.9) * fadeTop * 0.72);");
			AlphaC->Inputs.Empty();
			FCustomInput FUV; FUV.InputName = TEXT("UV"); AlphaC->Inputs.Add(FUV);
			AlphaC->Inputs[0].Input.Connect(0, UV);
			auto* ColC = NewObject<UMaterialExpressionCustom>(FlameMat);
			ColC->OutputType = CMOT_Float3;
			ColC->Code = TEXT("float h = saturate(UV.y); return lerp(float3(1.0, 0.62, 0.14), float3(0.75, 0.18, 0.03), h);");
			ColC->Inputs.Empty();
			FCustomInput CUV; CUV.InputName = TEXT("UV"); ColC->Inputs.Add(CUV);
			ColC->Inputs[0].Input.Connect(0, UV);
			FlameMat->GetExpressionCollection().AddExpression(UV);
			FlameMat->GetExpressionCollection().AddExpression(AlphaC);
			FlameMat->GetExpressionCollection().AddExpression(ColC);
			FlameMat->GetEditorOnlyData()->EmissiveColor.Connect(0, ColC);
			FlameMat->GetEditorOnlyData()->Opacity.Connect(0, AlphaC);
			bool bNeedsRecompile = false;
			FlameMat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_NiagaraSprites);
			FlameMat->PreEditChange(nullptr);
			FlameMat->PostEditChange();
			bAllOk &= SavePkg(FlameMat);
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV8] Rebuilt translucent amber M_VFX_FlameFire"));
		}
		else { UE_LOG(LogTemp, Error, TEXT("[UpgradeV8] Missing M_VFX_FlameFire")); bAllOk = false; }

		// 5. Fix WorldGridMaterial checkerboard on CustomAssets Bridge/Arch meshes using real weathered Megascans stone!
		if (UMaterialInterface* StoneMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MS/3D/Quarry_Cliff_ubhubhyda/Smart/MI_ubhubhyda_Smart")))
		{
			for (const TCHAR* MeshPkg : {
				TEXT("/Game/CustomAssets/Bridge/SM_BridgeColumn_CenterPiece_01_N1"),
				TEXT("/Game/CustomAssets/Bridge/SM_BridgeColumn_TopSection_01_N1"),
				TEXT("/Game/CustomAssets/Bridge/SM_BridgeColumn_03_N1"),
				TEXT("/Game/CustomAssets/Bridge/SM_StairArch_01_N1"),
				TEXT("/Game/CustomAssets/Arch/SM_ArchTop_01_N1"),
				TEXT("/Game/CustomAssets/Arch/SM_Vines_01_N1") })
			{
				if (UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, MeshPkg))
				{
					bool bChanged = false;
					for (FStaticMaterial& Slot : SM->GetStaticMaterials())
					{
						if (!Slot.MaterialInterface || Slot.MaterialInterface->GetName().Contains(TEXT("WorldGrid")))
						{
							Slot.MaterialInterface = StoneMat;
							bChanged = true;
						}
					}
					if (bChanged)
					{
						SM->MarkPackageDirty();
						bAllOk &= SavePkg(SM);
						UE_LOG(LogTemp, Display, TEXT("[UpgradeV8] Replaced WorldGridMaterial on %s"), MeshPkg);
					}
				}
				else
				{
					UE_LOG(LogTemp, Error, TEXT("[UpgradeV8] Missing CustomAssets mesh: %s"), MeshPkg);
					bAllOk = false;
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("[UpgradeV8] Missing MI_ubhubhyda_Smart stone material"));
			bAllOk = false;
		}

		// 6. Ensure M_AshboundTerrain / Arch / SM_Townsign keep crisp non-glossy response & soften M_VFX_GoldSpark.
		if (UMaterial* SparkMat = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/Materials/M_VFX_GoldSpark")))
		{
			SparkMat->GetExpressionCollection().Empty();
			SparkMat->BlendMode = BLEND_Translucent;
			SparkMat->SetShadingModel(MSM_Unlit);
			auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(SparkMat);
			auto* AlphaC = NewObject<UMaterialExpressionCustom>(SparkMat);
			AlphaC->OutputType = CMOT_Float1;
			AlphaC->Code = TEXT("float d = length(UV - 0.5) * 2.0; return saturate(pow(saturate(1.0 - d), 2.5) * 0.55);");
			AlphaC->Inputs.Empty();
			FCustomInput SUV; SUV.InputName = TEXT("UV"); AlphaC->Inputs.Add(SUV);
			AlphaC->Inputs[0].Input.Connect(0, UV);
			auto* ColC = NewObject<UMaterialExpressionConstant3Vector>(SparkMat);
			ColC->Constant = FLinearColor(0.95f, 0.58f, 0.16f, 1.0f);
			SparkMat->GetExpressionCollection().AddExpression(UV);
			SparkMat->GetExpressionCollection().AddExpression(AlphaC);
			SparkMat->GetExpressionCollection().AddExpression(ColC);
			SparkMat->GetEditorOnlyData()->EmissiveColor.Connect(0, ColC);
			SparkMat->GetEditorOnlyData()->Opacity.Connect(0, AlphaC);
			bool bNeedsRecompile = false;
			SparkMat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_NiagaraSprites);
			SparkMat->PreEditChange(nullptr);
			SparkMat->PostEditChange();
			bAllOk &= SavePkg(SparkMat);
			UE_LOG(LogTemp, Display, TEXT("[UpgradeV8] Softened M_VFX_GoldSpark"));
		}
		else { UE_LOG(LogTemp, Error, TEXT("[UpgradeV8] Missing M_VFX_GoldSpark")); bAllOk = false; }

		return bAllOk ? 0 : 1;
	}
}

UAshboundImportNewAssetsCommandlet::UAshboundImportNewAssetsCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UAshboundImportNewAssetsCommandlet::Main(const FString& Params)
{
	using namespace AshboundImportNew;
	if (Params.Contains(TEXT("UpgradeV8")))
	{
		return UpgradeV8Assets();
	}
	if (Params.Contains(TEXT("UpgradeV7")))
	{
		return UpgradeV7Assets();
	}
	if (Params.Contains(TEXT("UpgradeV6")))
	{
		return UpgradeV6Assets();
	}
	if (Params.Contains(TEXT("UpgradeV5")))
	{
		return UpgradeV5Assets();
	}
	if (Params.Contains(TEXT("ImportAvonmere")))
	{
		return ImportAvonmereHouse();
	}
	if (Params.Contains(TEXT("FixCreatureMats")))
	{
		return FixCreatureSkeletalMaterials();
	}
	if (Params.Contains(TEXT("WireRiderOnly")))
	{
		return WireRiderPoseInABP() ? 0 : 1;
	}
	UE_LOG(LogTemp, Display, TEXT("[ImportNew] === STARTING NEW ASSETS IMPORT (v2 Automated Anims + LOD0 Buildings/Props) ==="));

	ImportCreatureSet(
		TEXT("C:/Dev/Ashbound_Sources/mounts/WarhorseReady"),
		TEXT("/Game/Ashbound/Mounts/Warhorse"),
		TEXT("SK_Warhorse"),
		TEXT("T_Warhorse"),
		TEXT("M_Warhorse"),
		{
			TEXT("AS_Horse_Idle.fbx"), TEXT("AS_Horse_Walk.fbx"), TEXT("AS_Horse_Trot.fbx"),
			TEXT("AS_Horse_Canter.fbx"), TEXT("AS_Horse_Gallop.fbx"), TEXT("AS_Horse_JumpStart.fbx"),
			TEXT("AS_Horse_JumpAir.fbx"), TEXT("AS_Horse_JumpLand.fbx"), TEXT("AS_Horse_Rear.fbx"),
		},
		{
			{ TEXT("saddle_socket"), TEXT("saddle_socket") },
			{ TEXT("stirrup_L"),     TEXT("stirrup_L") },
			{ TEXT("stirrup_R"),     TEXT("stirrup_R") },
		}
	);

	ImportCreatureSet(
		TEXT("C:/Dev/Ashbound_Sources/bosses/AshwingReady"),
		TEXT("/Game/Ashbound/Creatures/AshwingDrake"),
		TEXT("SK_AshwingDrake"),
		TEXT("T_AshwingDrake"),
		TEXT("M_AshwingDrake"),
		{
			TEXT("AS_Drake_Idle.fbx"), TEXT("AS_Drake_Walk.fbx"), TEXT("AS_Drake_Roar.fbx"),
			TEXT("AS_Drake_Bite.fbx"), TEXT("AS_Drake_Takeoff.fbx"), TEXT("AS_Drake_Fly.fbx"),
			TEXT("AS_Drake_Death.fbx"),
		},
		{
			{ TEXT("breath_socket"), TEXT("breath_socket") },
		}
	);

	ImportCreatureSet(
		TEXT("C:/Dev/Ashbound_Sources/bosses/SpiderReady"),
		TEXT("/Game/Ashbound/Creatures/GiantSpider"),
		TEXT("SK_GiantSpider"),
		TEXT("T_GiantSpider"),
		TEXT("M_GiantSpider"),
		{
			TEXT("AS_Spider_Idle.fbx"), TEXT("AS_Spider_Walk.fbx"), TEXT("AS_Spider_Run.fbx"),
			TEXT("AS_Spider_Bite.fbx"), TEXT("AS_Spider_Death.fbx"),
		},
		{}
	);

	ImportCreatureSet(
		TEXT("C:/Dev/Ashbound_Sources/bosses/DireWolfReady"),
		TEXT("/Game/Ashbound/Creatures/DireWolf"),
		TEXT("SK_DireWolf"),
		TEXT("T_DireWolf"),
		TEXT("M_DireWolf"),
		{
			TEXT("AS_Wolf_Idle.fbx"), TEXT("AS_Wolf_Walk.fbx"), TEXT("AS_Wolf_Run.fbx"),
			TEXT("AS_Wolf_Bite.fbx"), TEXT("AS_Wolf_Death.fbx"),
		},
		{
			{ TEXT("mouth_socket"), TEXT("mouth_socket") },
		}
	);

	// Re-import clean single-LOD0 Buildings & Props at real cm scale (100x meters)!
	const FString ReadyDir = TEXT("C:/Dev/Ashbound_Sources/props/Ready");
	auto ReimportBuilding = [&](const FString& DestMeshName)
	{
		const FString DestRoot = TEXT("/Game/Ashbound/Props/Buildings");
		UMaterial* Mat = LoadObject<UMaterial>(nullptr, *(DestRoot / (TEXT("M_") + DestMeshName)));
		ImportStaticFbx(ReadyDir / (DestMeshName + TEXT(".fbx")), DestRoot / DestMeshName, DestMeshName, Mat, 100.0f, true);
	};
	ReimportBuilding(TEXT("SM_GraniteWatchtower"));
	ReimportBuilding(TEXT("SM_WolfholdBarracks"));

	auto ReimportProp = [&](const FString& DestMeshName)
	{
		const FString DestRoot = TEXT("/Game/Ashbound/Props/Medieval");
		UMaterial* Mat = LoadObject<UMaterial>(nullptr, *(DestRoot / (TEXT("M_") + DestMeshName)));
		ImportStaticFbx(ReadyDir / (DestMeshName + TEXT(".fbx")), DestRoot / DestMeshName, DestMeshName, Mat, 100.0f, true);
	};
	ReimportProp(TEXT("SM_Barrel"));
	ReimportProp(TEXT("SM_Crates"));
	ReimportProp(TEXT("SM_GrainSacks"));
	ReimportProp(TEXT("SM_HayBale"));

	UE_LOG(LogTemp, Display, TEXT("[ImportNew] === v2 IMPORT COMPLETE ==="));
	return 0;
}
