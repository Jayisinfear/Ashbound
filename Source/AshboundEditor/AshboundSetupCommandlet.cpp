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
#include "UI/AshboundHUDWidget.h"
#include "World/BossArenaGate.h"
#include "World/GrapplePoint.h"
#include "World/SculptorsIdol.h"

#include "AI/NavigationSystemBase.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimTypes.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AutomatedAssetImportData.h"
#include "Blueprint/WidgetTree.h"
#include "Builders/CubeBuilder.h"
#include "Components/Border.h"
#include "Components/BrushComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/ProgressBar.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Atmosphere/AtmosphericFog.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Factories/AnimBlueprintFactory.h"
#include "Factories/AnimMontageFactory.h"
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
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "NiagaraSystem.h"
#include "ObjectTools.h"
#include "RetargetEditor/IKRetargetBatchOperation.h"
#include "RetargetEditor/IKRetargeterController.h"
#include "Retargeter/IKRetargeter.h"
#include "Rig/IKRigDefinition.h"
#include "RigEditor/IKRigController.h"
#include "Sound/SoundWave.h"
#include "StaticMeshAttributes.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"

DEFINE_LOG_CATEGORY_STATIC(LogAshboundSetup, Log, All);

namespace
{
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

		const FRotator GripRot(75.0f, 0.0f, 0.0f);
		const FVector BaseLoc(2.0f, 5.0f, 0.0f);
		const FVector TipOffset = GripRot.RotateVector(FVector(0.0f, 0.0f, 102.0f));
		EnsureSocket(TEXT("weapon_base"), TEXT("hand_r"), BaseLoc, GripRot);
		EnsureSocket(TEXT("weapon_tip"), TEXT("hand_r"), BaseLoc + TipOffset, GripRot);

		Skeleton->MarkPackageDirty();
		return SavePackageAsset(Skeleton);
	}

	UStaticMesh* CreateKatanaMeshAsset()
	{
		const FString PkgPath = TEXT("/Game/Ashbound/Meshes/SM_AshboundKatana");
		UPackage* Pkg = PreparePackage(PkgPath);
		UStaticMesh* Mesh = FindObject<UStaticMesh>(Pkg, TEXT("SM_AshboundKatana"));
		if (!Mesh)
		{
			Mesh = NewObject<UStaticMesh>(Pkg, TEXT("SM_AshboundKatana"), RF_Public | RF_Standalone);
		}

		FMeshDescription MeshDesc;
		FStaticMeshAttributes Attrs(MeshDesc);
		Attrs.Register();

		const FPolygonGroupID PG = MeshDesc.CreatePolygonGroup();
		Attrs.GetPolygonGroupMaterialSlotNames()[PG] = TEXT("KatanaSteel");

		// Sleek Katana oriented along +Z (matches weapon_base -> weapon_tip socket)
		AddBoxTriangles(MeshDesc, Attrs, PG, FVector3f(-1.3f, -1.6f, -22.0f), FVector3f(1.3f, 1.6f, 0.0f));   // Tsuka hilt
		AddBoxTriangles(MeshDesc, Attrs, PG, FVector3f(-4.2f, -4.2f, 0.0f), FVector3f(4.2f, 4.2f, 1.4f));      // Tsuba guard
		AddBoxTriangles(MeshDesc, Attrs, PG, FVector3f(-0.45f, -1.35f, 1.4f), FVector3f(0.45f, 1.35f, 102.0f)); // Blade

		TArray<const FMeshDescription*> Descs = { &MeshDesc };
		Mesh->GetStaticMaterials().Reset();
		UMaterialInterface* Mat = LoadOrNull<UMaterialInterface>(TEXT("/Game/LevelPrototyping/Materials/M_FlatCol.M_FlatCol"));
		if (!Mat)
		{
			Mat = LoadOrNull<UMaterialInterface>(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		Mesh->GetStaticMaterials().Add(FStaticMaterial(Mat, TEXT("KatanaSteel")));

		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bFastBuild = true;
		Params.bAllowCpuAccess = true;
		Mesh->BuildFromMeshDescriptions(Descs, Params);

		FAssetRegistryModule::AssetCreated(Mesh);
		SavePackageAsset(Mesh);
		return Mesh;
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

	UNiagaraSystem* DuplicateNiagaraSystem(const FString& SrcPath, const FString& DestFolder, const FString& DestName)
	{
		UNiagaraSystem* Existing = LoadOrNull<UNiagaraSystem>(DestFolder / DestName + TEXT(".") + DestName);
		if (Existing)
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

	void ImportAndRetargetMixamoPack(TMap<FString, UAnimSequence*>& OutRetargetedAnims)
	{
		const FString MixamoDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("SourceArt/Mixamo/SwordAndShieldPack"));
		const FString XBotPath = MixamoDir / TEXT("X Bot.fbx");
		if (!FPaths::FileExists(XBotPath))
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("Mixamo X Bot.fbx not found at %s; skipping Mixamo retargeting."), *XBotPath);
			return;
		}

		IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();

		// 1. Import X Bot skeletal mesh + skeleton
		USkeletalMesh* MixamoMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/Ashbound/Mixamo/X_Bot.X_Bot"));
		if (!MixamoMesh)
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
			MeshImport->Filenames.Add(XBotPath);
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

		USkeleton* MixamoSkeleton = MixamoMesh ? MixamoMesh->GetSkeleton() : LoadOrNull<USkeleton>(TEXT("/Game/Ashbound/Mixamo/X_Bot_Skeleton.X_Bot_Skeleton"));
		if (!MixamoMesh || !MixamoSkeleton)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("Could not obtain Mixamo X Bot mesh/skeleton."));
			return;
		}

		// 2. Import selected core Mixamo sword & shield combat clips
		const TArray<FString> SelectedClips = {
			TEXT("sword and shield slash.fbx"),
			TEXT("sword and shield slash (2).fbx"),
			TEXT("sword and shield slash (3).fbx"),
			TEXT("sword and shield slash (4).fbx"),
			TEXT("sword and shield slash (5).fbx"),
			TEXT("sword and shield attack.fbx"),
			TEXT("sword and shield attack (2).fbx"),
			TEXT("sword and shield attack (3).fbx"),
			TEXT("sword and shield attack (4).fbx"),
			TEXT("sword and shield block.fbx"),
			TEXT("sword and shield block (2).fbx"),
			TEXT("sword and shield kick.fbx"),
			TEXT("sword and shield impact.fbx"),
			TEXT("sword and shield impact (2).fbx"),
			TEXT("sword and shield death.fbx"),
			TEXT("sword and shield death (2).fbx"),
			TEXT("sword and shield jump.fbx"),
			TEXT("sword and shield power up.fbx")
		};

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
		AnimImport->DestinationPath = TEXT("/Game/Ashbound/Mixamo/Anims");
		AnimImport->Factory = AnimFactory;

		for (const FString& Clip : SelectedClips)
		{
			const FString FullPath = MixamoDir / Clip;
			if (FPaths::FileExists(FullPath))
			{
				AnimImport->Filenames.Add(FullPath);
			}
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

		USkeletalMesh* MannyMesh = LoadOrNull<USkeletalMesh>(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
		if (!MannyMesh || SourceAnimsToRetarget.Num() == 0)
		{
			return;
		}

		// 3. Auto-generate IK Rigs + Retargeter
		auto MakeIKRig = [&](const FString& PkgPath, USkeletalMesh* Mesh) -> UIKRigDefinition*
		{
			UPackage* Pkg = PreparePackage(PkgPath);
			const FString AssetNameStr = FPackageName::GetShortName(PkgPath);
			UIKRigDefinition* Rig = FindObject<UIKRigDefinition>(Pkg, *AssetNameStr);
			if (!Rig)
			{
				Rig = NewObject<UIKRigDefinition>(Pkg, FName(*AssetNameStr), RF_Public | RF_Standalone);
			}
			UIKRigController* Ctrl = UIKRigController::GetController(Rig);
			Ctrl->SetSkeletalMesh(Mesh);
			Ctrl->ApplyAutoGeneratedRetargetDefinition();
			FAssetRegistryModule::AssetCreated(Rig);
			SavePackageAsset(Rig);
			return Rig;
		};

		UIKRigDefinition* MixamoRig = MakeIKRig(TEXT("/Game/Ashbound/Mixamo/IK_Mixamo"), MixamoMesh);
		UIKRigDefinition* MannyRig = MakeIKRig(TEXT("/Game/Ashbound/Mixamo/IK_Manny"), MannyMesh);

		const FString RtgPkgPath = TEXT("/Game/Ashbound/Mixamo/RTG_MixamoToManny");
		UPackage* RtgPkg = PreparePackage(RtgPkgPath);
		UIKRetargeter* Retargeter = FindObject<UIKRetargeter>(RtgPkg, TEXT("RTG_MixamoToManny"));
		if (!Retargeter)
		{
			Retargeter = NewObject<UIKRetargeter>(RtgPkg, TEXT("RTG_MixamoToManny"), RF_Public | RF_Standalone);
		}
		UIKRetargeterController* RtgCtrl = UIKRetargeterController::GetController(Retargeter);
		RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Source, MixamoRig);
		RtgCtrl->SetIKRig(ERetargetSourceOrTarget::Target, MannyRig);
		RtgCtrl->RemoveAllOps();
		RtgCtrl->AddDefaultOps();
		RtgCtrl->AutoMapChains(EAutoMapChainType::Fuzzy, true);
		FAssetRegistryModule::AssetCreated(Retargeter);
		SavePackageAsset(Retargeter);

		FIKRetargetBatchOperationInputs BatchInputs;
		BatchInputs.AssetsToRetarget = SourceAnimsToRetarget;
		BatchInputs.SourceMesh = MixamoMesh;
		BatchInputs.TargetMesh = MannyMesh;
		BatchInputs.IKRetargetAsset = Retargeter;
		BatchInputs.TargetPath = TEXT("/Game/Ashbound/Animations/Retargeted");
		BatchInputs.bOverwriteExistingFiles = true;
		BatchInputs.bIncludeReferencedAssets = false;

		const TArray<FIKRetargetBatchAssetResult> Results = UIKRetargetBatchOperation::RunBatchRetargetWithResults(BatchInputs);
		for (const FIKRetargetBatchAssetResult& Res : Results)
		{
			if (Res.Status == EIKRetargetBatchAssetStatus::Retargeted)
			{
				if (UAnimSequence* RetSeq = Cast<UAnimSequence>(Res.RetargetedAsset.GetAsset()))
				{
					SavePackageAsset(RetSeq);
					OutRetargetedAnims.Add(RetSeq->GetName(), RetSeq);
				}
			}
		}
		UE_LOG(LogAshboundSetup, Log, TEXT("Retargeted %d Mixamo clips onto Manny."), OutRetargetedAnims.Num());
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
			for (const TPair<FString, UAnimSequence*>& Pair : RetargetedMixamoAnims)
			{
				if (Pair.Key.Contains(Spec.PreferredMixamoClipKey))
				{
					SrcSeq = Pair.Value;
					break;
				}
			}
		}
		if (!SrcSeq && !Spec.FallbackMannyAnimPath.IsEmpty())
		{
			SrcSeq = LoadOrNull<UAnimSequence>(Spec.FallbackMannyAnimPath);
		}
		if (!SrcSeq)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("No source anim found for %s"), *Spec.MontageName);
			return nullptr;
		}

		const FString PkgPath = TEXT("/Game/Ashbound/Animations/Montages") / Spec.MontageName;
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
		Montage->RateScale = Spec.PlayRate;

		const float AnimLen = FMath::Max(0.35f, Montage->GetPlayLength());
		auto AddNotifyState = [&](UAnimNotifyState* StateObj, float StartTime, float Duration)
		{
			FAnimNotifyEvent& Ev = Montage->Notifies.AddDefaulted_GetRef();
			Ev.NotifyName = FName(*StateObj->GetClass()->GetName());
			Ev.Link(Montage, StartTime);
			Ev.SetTime(FMath::Clamp(StartTime, 0.01f, AnimLen - 0.05f));
			Ev.SetDuration(FMath::Clamp(Duration, 0.04f, FMath::Max(0.05f, AnimLen - Ev.GetTime())));
			Ev.NotifyStateClass = StateObj;
		};

		auto AddNotifyInstant = [&](UAnimNotify* NotifyObj, float Time)
		{
			FAnimNotifyEvent& Ev = Montage->Notifies.AddDefaulted_GetRef();
			Ev.NotifyName = FName(*NotifyObj->GetClass()->GetName());
			Ev.Link(Montage, Time);
			Ev.SetTime(FMath::Clamp(Time, 0.01f, AnimLen - 0.02f));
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
			AddNotifyState(Trace, FMath::Max(0.05f, Spec.StartupSec), FMath::Min(0.24f, FMath::Max(0.10f, AnimLen * 0.25f)));
		}

		if (Spec.bAddComboCancel)
		{
			UANS_ComboCancelWindow* ComboCancel = NewObject<UANS_ComboCancelWindow>(Montage);
			const float CancelStart = FMath::Clamp(Spec.StartupSec + 0.18f, 0.15f, AnimLen * 0.65f);
			AddNotifyState(ComboCancel, CancelStart, FMath::Max(0.12f, AnimLen - CancelStart - 0.04f));
		}

		if (Spec.bAddDodgeIFrames)
		{
			UANS_IFrameWindow* IFrames = NewObject<UANS_IFrameWindow>(Montage);
			IFrames->bEnableMikiriWindow = false;
			AddNotifyState(IFrames, 0.01f, FMath::Min(0.26f, AnimLen * 0.65f));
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

	UAnimBlueprint* CreateAshboundAnimBlueprint(USkeleton* MannySkeleton)
	{
		const FString DestPath = TEXT("/Game/Ashbound/Animations/ABP_Ashbound");
		if (UAnimBlueprint* Existing = LoadOrNull<UAnimBlueprint>(DestPath + TEXT(".ABP_Ashbound")))
		{
			return Existing;
		}
		UAnimBlueprint* SrcABP = LoadOrNull<UAnimBlueprint>(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed"));
		if (!SrcABP)
		{
			return nullptr;
		}
		IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
		UAnimBlueprint* NewABP = Cast<UAnimBlueprint>(AssetTools.DuplicateAsset(TEXT("ABP_Ashbound"), TEXT("/Game/Ashbound/Animations"), SrcABP));
		if (!NewABP)
		{
			return nullptr;
		}

		// Try reparenting cleanly to UAshboundAnimInstance; fallback to keeping valid ABP_Unarmed copy if variable conflict occurs
		UClass* OriginalParent = NewABP->ParentClass;
		NewABP->ParentClass = UAshboundAnimInstance::StaticClass();
		FBlueprintEditorUtils::RefreshAllNodes(NewABP);
		FKismetEditorUtilities::CompileBlueprint(NewABP);
		if (NewABP->Status == BS_Error)
		{
			UE_LOG(LogAshboundSetup, Warning, TEXT("ABP_Unarmed reparent hit variable conflict; keeping clean ABP_Ashbound clone of ABP_Unarmed."));
			NewABP->ParentClass = OriginalParent;
			FBlueprintEditorUtils::RefreshAllNodes(NewABP);
			FKismetEditorUtilities::CompileBlueprint(NewABP);
		}
		FAssetRegistryModule::AssetCreated(NewABP);
		SavePackageAsset(NewABP);
		return NewABP;
	}

	UCombatFeedbackDataAsset* CreateFeedbackDataAsset(
		const TMap<FString, USoundWave*>& Sounds,
		const TMap<FString, UAnimMontage*>& Montages,
		UNiagaraSystem* DeflectVFX,
		UNiagaraSystem* BlockVFX,
		UNiagaraSystem* FleshVFX,
		UNiagaraSystem* DeathblowVFX)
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

		DA->DeflectSparkVFX = DeflectVFX;
		DA->BlockSparkVFX = BlockVFX;
		DA->FleshHitVFX = FleshVFX;
		DA->DeathblowVFX = DeathblowVFX;

		DA->DeflectCameraShake = UAshboundDeflectCameraShake::StaticClass();
		DA->HeavyHitCameraShake = UAshboundHeavyHitCameraShake::StaticClass();

		DA->DodgeMontage = Montages.FindRef(TEXT("AM_Dodge"));
		DA->HealDrinkMontage = Montages.FindRef(TEXT("AM_HealDrink"));
		DA->HitReactMontage = Montages.FindRef(TEXT("AM_HitReact"));
		DA->DeflectRecoilMontage = Montages.FindRef(TEXT("AM_DeflectRecoil"));
		DA->PostureBrokenMontage = Montages.FindRef(TEXT("AM_PostureBroken"));
		DA->DeathblowAttackerMontage = Montages.FindRef(TEXT("AM_Deathblow_Attacker"));
		DA->DeathblowVictimCollapseMontage = Montages.FindRef(TEXT("AM_Deathblow_Victim"));
		DA->JumpKickMontage = Montages.FindRef(TEXT("AM_Player_JumpKick"));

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
		OutIMC->MapKey(IA_Grapple, EKeys::F);

		FAssetRegistryModule::AssetCreated(OutIMC);
		SavePackageAsset(OutIMC);
	}

	UWidgetBlueprint* CreateHudWidgetBlueprint()
	{
		const FString PkgPath = TEXT("/Game/Ashbound/UI/WBP_AshboundHUD");
		UPackage* Pkg = PreparePackage(PkgPath);
		if (UWidgetBlueprint* Existing = FindObject<UWidgetBlueprint>(Pkg, TEXT("WBP_AshboundHUD")))
		{
			return Existing;
		}
		UWidgetBlueprintFactory* Factory = NewObject<UWidgetBlueprintFactory>();
		Factory->ParentClass = UAshboundHUDWidget::StaticClass();

		UWidgetBlueprint* WidgetBP = Cast<UWidgetBlueprint>(Factory->FactoryCreateNew(UWidgetBlueprint::StaticClass(), Pkg, TEXT("WBP_AshboundHUD"), RF_Public | RF_Standalone, nullptr, GWarn));
		if (!WidgetBP || !WidgetBP->WidgetTree)
		{
			return nullptr;
		}

		UCanvasPanel* RootCanvas = WidgetBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		WidgetBP->WidgetTree->RootWidget = RootCanvas;

		auto AddBar = [&](FName Name, FVector2D AnchMin, FVector2D AnchMax, FVector2D Pos, FVector2D Size, FVector2D Align, const FLinearColor& Color)
		{
			UProgressBar* Bar = WidgetBP->WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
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
			Text->SetText(FText::FromString(DefaultText));
			Text->SetColorAndOpacity(FSlateColor(Color));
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
		AddBar(TEXT("TargetHealthBar"), FVector2D(0.5f, 0), FVector2D(0.5f, 0), FVector2D(0, 48), FVector2D(520, 18), FVector2D(0.5f, 0), FLinearColor(0.80f, 0.10f, 0.12f, 1.0f));
		AddBar(TEXT("TargetPostureBar"), FVector2D(0.5f, 0), FVector2D(0.5f, 0), FVector2D(0, 74), FVector2D(420, 12), FVector2D(0.5f, 0), FLinearColor(0.95f, 0.62f, 0.12f, 1.0f));
		AddLabel(TEXT("TargetDeathblowPipsText"), TEXT("2"), FVector2D(0.5f, 0), FVector2D(-285, 44), FVector2D(1, 0), FLinearColor(0.95f, 0.15f, 0.15f, 1.0f), 22);

		// Center Perilous Kanji Banner & Deathblow Prompt
		AddLabel(TEXT("PerilousKanjiBanner"), TEXT("危  PERILOUS"), FVector2D(0.5f, 0.35f), FVector2D(0, 0), FVector2D(0.5f, 0.5f), FLinearColor(0.95f, 0.08f, 0.08f, 1.0f), 40);
		AddLabel(TEXT("DeathblowPrompt"), TEXT("忍  DEATHBLOW [LMB]"), FVector2D(0.5f, 0.52f), FVector2D(0, 0), FVector2D(0.5f, 0.5f), FLinearColor(1.0f, 0.22f, 0.15f, 1.0f), 28);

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
		UStaticMesh* CylinderMesh = LoadOrNull<UStaticMesh>(TEXT("/Game/LevelPrototyping/Meshes/SM_Cylinder.SM_Cylinder"));
		UMaterialInterface* DarkMat = LoadOrNull<UMaterialInterface>(TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_TopDark.MI_PrototypeGrid_TopDark"));
		UMaterialInterface* GrayMat = LoadOrNull<UMaterialInterface>(TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray.MI_PrototypeGrid_Gray"));

		// Sky, Atmosphere, Fog & Sun
		if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 800), FRotator(-38.0f, -35.0f, 0.0f)))
		{
			Sun->GetLightComponent()->SetIntensity(8.0f);
		}
		if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 900), FRotator::ZeroRotator))
		{
			Sky->GetLightComponent()->SetIntensity(1.5f);
		}
		World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 200), FRotator::ZeroRotator))
		{
			if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
			{
				FogComp->StartDistance = 1400.0f;
				FogComp->FogDensity = 0.01f;
			}
		}

		auto SpawnBlock = [&](const FVector& DesiredCenter, const FVector& Scale, UStaticMesh* MeshAsset, UMaterialInterface* Mat)
		{
			if (!MeshAsset)
			{
				return;
			}
			// Center geometry regardless of whether the mesh pivot is at its corner (SM_Cube) or center (BasicShapes).
			const FVector MeshCenter = MeshAsset->GetBoundingBox().GetCenter();
			const FVector SpawnLoc = DesiredCenter - (MeshCenter * Scale);
			if (AStaticMeshActor* Block = World->SpawnActor<AStaticMeshActor>(SpawnLoc, FRotator::ZeroRotator))
			{
				Block->SetMobility(EComponentMobility::Static);
				Block->GetStaticMeshComponent()->SetStaticMesh(MeshAsset);
				if (Mat)
				{
					Block->GetStaticMeshComponent()->SetMaterial(0, Mat);
				}
				Block->SetActorScale3D(Scale);
			}
		};

		// Courtyard Floor (X: [-2500..2500], Y: [-2000..2000], Z: [-100..0], top walkable surface at Z=0)
		SpawnBlock(FVector(0.0f, 0.0f, -50.0f), FVector(50.0f, 40.0f, 1.0f), CubeMesh, DarkMat);
		SpawnBlock(FVector(-2450.0f, 0.0f, 200.0f), FVector(1.0f, 40.0f, 5.0f), CubeMesh, GrayMat);
		SpawnBlock(FVector(2450.0f, 0.0f, 200.0f), FVector(1.0f, 40.0f, 5.0f), CubeMesh, GrayMat);
		SpawnBlock(FVector(0.0f, -1950.0f, 200.0f), FVector(50.0f, 1.0f, 5.0f), CubeMesh, GrayMat);
		SpawnBlock(FVector(0.0f, 1950.0f, 200.0f), FVector(50.0f, 1.0f, 5.0f), CubeMesh, GrayMat);

		// Gatehouse Divider Walls (X = 0) leaving 600cm central opening at Y in [-300, 300]
		SpawnBlock(FVector(0.0f, -1150.0f, 200.0f), FVector(1.0f, 16.0f, 5.0f), CubeMesh, GrayMat);
		SpawnBlock(FVector(0.0f, 1150.0f, 200.0f), FVector(1.0f, 16.0f, 5.0f), CubeMesh, GrayMat);
		SpawnBlock(FVector(0.0f, -340.0f, 280.0f), FVector(1.2f, 1.2f, 6.0f), CylinderMesh, DarkMat);
		SpawnBlock(FVector(0.0f, 340.0f, 280.0f), FVector(1.2f, 1.2f, 6.0f), CylinderMesh, DarkMat);

		// Elevated Grapple Towers in Courtyard & Boss Arena
		SpawnBlock(FVector(-450.0f, -850.0f, 240.0f), FVector(1.8f, 1.8f, 5.0f), CylinderMesh, GrayMat);
		SpawnBlock(FVector(650.0f, 850.0f, 240.0f), FVector(1.8f, 1.8f, 5.0f), CylinderMesh, GrayMat);
		World->SpawnActor<AGrapplePoint>(FVector(-450.0f, -850.0f, 510.0f), FRotator::ZeroRotator);
		World->SpawnActor<AGrapplePoint>(FVector(650.0f, 850.0f, 510.0f), FRotator::ZeroRotator);

		// Player Start + Sculptor's Idol (with shrine marker) + Feel Gauntlet Dummy
		World->SpawnActor<APlayerStart>(FVector(-1500.0f, 0.0f, 102.0f), FRotator::ZeroRotator);
		World->SpawnActor<ASculptorsIdol>(FVector(-1200.0f, -350.0f, 0.0f), FRotator::ZeroRotator);
		SpawnBlock(FVector(-1200.0f, -350.0f, 60.0f), FVector(0.8f, 0.8f, 1.2f), CylinderMesh, GrayMat);

		if (DummyBP && DummyBP->GeneratedClass)
		{
			World->SpawnActor<AAshboundEnemy>(DummyBP->GeneratedClass, FVector(-680.0f, 0.0f, 98.0f), FRotator(0.0f, 180.0f, 0.0f));
		}

		// Boss + Linked Fog-Gate
		AAshboundBossCharacter* SpawnedBoss = nullptr;
		if (BossBP && BossBP->GeneratedClass)
		{
			SpawnedBoss = World->SpawnActor<AAshboundBossCharacter>(BossBP->GeneratedClass, FVector(1050.0f, 0.0f, 98.0f), FRotator(0.0f, 180.0f, 0.0f));
		}
		if (ABossArenaGate* Gate = World->SpawnActor<ABossArenaGate>(FVector(0.0f, 0.0f, 180.0f), FRotator::ZeroRotator))
		{
			Gate->SetLinkedBoss(SpawnedBoss);
		}

		// NavMeshBoundsVolume covering full courtyard + arena
		if (ANavMeshBoundsVolume* NavVol = World->SpawnActor<ANavMeshBoundsVolume>(FVector(0.0f, 0.0f, 150.0f), FRotator::ZeroRotator))
		{
			NavVol->Brush = NewObject<UModel>(NavVol, NAME_None, RF_Transactional);
			NavVol->Brush->Initialize(NavVol, true);
			UCubeBuilder* CubeBuilder = NewObject<UCubeBuilder>();
			CubeBuilder->X = 4800.0f;
			CubeBuilder->Y = 3800.0f;
			CubeBuilder->Z = 800.0f;
			CubeBuilder->Build(World, NavVol);
			NavVol->GetBrushComponent()->Brush = NavVol->Brush;
			NavVol->GetBrushComponent()->BuildSimpleBrushCollision();
			NavVol->GetBrushComponent()->UpdateBounds();
			FNavigationSystem::Build(*World);
		}

		if (GameModeBP && GameModeBP->GeneratedClass && World->GetWorldSettings())
		{
			World->GetWorldSettings()->DefaultGameMode = GameModeBP->GeneratedClass;
		}

		FAssetRegistryModule::AssetCreated(World);
		SavePackageAsset(World);
		World->DestroyWorld(false);
	}

	void UpdateAttackDataCsv(const TMap<FString, UAnimMontage*>& Montages)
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
			{ TEXT("Player_ChargedThrust"), TEXT("AM_Player_ChargedThrust") },
			{ TEXT("Player_JumpKick"), TEXT("AM_Player_JumpKick") },
			{ TEXT("Enemy_Slash_1"), TEXT("AM_Enemy_Slash_1") },
			{ TEXT("Enemy_Slash_2"), TEXT("AM_Enemy_Slash_2") },
			{ TEXT("Boss_Combo_1"), TEXT("AM_Boss_Combo_1") },
			{ TEXT("Boss_Combo_2"), TEXT("AM_Boss_Combo_2") },
			{ TEXT("Boss_DelayedStrike"), TEXT("AM_Boss_DelayedStrike") },
			{ TEXT("Boss_PerilousThrust"), TEXT("AM_Boss_PerilousThrust") },
			{ TEXT("Boss_PerilousSweep"), TEXT("AM_Boss_PerilousSweep") }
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
				// Replace column 2 (Montage path placeholder "" with real object path)
				TArray<FString> Cols;
				Lines[i].ParseIntoArray(Cols, TEXT(","), false);
				if (Cols.Num() >= 4)
				{
					Cols[2] = AssetRef;
					Lines[i] = FString::Join(Cols, TEXT(","));
				}
			}
		}

		FFileHelper::SaveStringArrayToFile(Lines, *CsvPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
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

	TMap<FString, USoundWave*> Sounds;
	ImportAudioAssets(Sounds);

	UNiagaraSystem* DeflectVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst.DirectionalBurst"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_DeflectSpark"));
	UNiagaraSystem* BlockVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/RadialBurst.RadialBurst"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_BlockSpark"));
	UNiagaraSystem* FleshVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/RadialBurst.RadialBurst"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_FleshHit"));
	UNiagaraSystem* DeathblowVFX = DuplicateNiagaraSystem(TEXT("/Niagara/DefaultAssets/Templates/Systems/SimpleExplosion.SimpleExplosion"), TEXT("/Game/Ashbound/VFX"), TEXT("NS_Deathblow"));

	TMap<FString, UAnimSequence*> RetargetedAnims;
	ImportAndRetargetMixamoPack(RetargetedAnims);

	// Create 18 Montages with Ashbound Notifies (preferring retargeted Mixamo clips with Manny clips as safe fallback)
	const TArray<FMontageBuildSpec> MontageSpecs = {
		{ TEXT("AM_Player_Light_1"), TEXT("Combo1"), TEXT("Player_Light_1"), 1.15f, 0.16f, 0.14f, 0.15f, EPerilousType::None, true, true, false, false, TEXT("slash"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01") },
		{ TEXT("AM_Player_Light_2"), TEXT("Combo2"), TEXT("Player_Light_2"), 1.15f, 0.15f, 0.12f, 0.14f, EPerilousType::None, true, true, false, false, TEXT("slash__2_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02") },
		{ TEXT("AM_Player_Light_3"), TEXT("Combo3"), TEXT("Player_Light_3"), 1.10f, 0.18f, 0.14f, 0.16f, EPerilousType::None, true, true, false, false, TEXT("slash__3_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03") },
		{ TEXT("AM_Player_Light_4"), TEXT("Combo4"), TEXT("Player_Light_4"), 1.05f, 0.22f, 0.16f, 0.19f, EPerilousType::None, true, true, false, false, TEXT("slash__4_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Player_ChargedThrust"), TEXT("Thrust"), TEXT("Player_ChargedThrust"), 1.10f, 0.34f, 0.26f, 0.30f, EPerilousType::None, true, true, false, false, TEXT("attack"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Player_JumpKick"), TEXT("JumpKick"), TEXT("Player_JumpKick"), 1.10f, 0.14f, 0.10f, 0.12f, EPerilousType::None, true, false, false, false, TEXT("kick"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Jump.MM_Jump") },
		{ TEXT("AM_Enemy_Slash_1"), TEXT("Slash1"), TEXT("Enemy_Slash_1"), 1.05f, 0.28f, 0.22f, 0.25f, EPerilousType::None, true, false, false, false, TEXT("slash__5_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01") },
		{ TEXT("AM_Enemy_Slash_2"), TEXT("Slash2"), TEXT("Enemy_Slash_2"), 1.05f, 0.26f, 0.20f, 0.23f, EPerilousType::None, true, false, false, false, TEXT("attack__2_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02") },
		{ TEXT("AM_Boss_Combo_1"), TEXT("BossCombo1"), TEXT("Boss_Combo_1"), 1.10f, 0.26f, 0.20f, 0.23f, EPerilousType::None, true, false, false, false, TEXT("slash"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01") },
		{ TEXT("AM_Boss_Combo_2"), TEXT("BossCombo2"), TEXT("Boss_Combo_2"), 1.15f, 0.20f, 0.16f, 0.18f, EPerilousType::None, true, false, false, false, TEXT("slash__2_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03") },
		{ TEXT("AM_Boss_DelayedStrike"), TEXT("Delayed"), TEXT("Boss_DelayedStrike"), 0.95f, 0.52f, 0.42f, 0.48f, EPerilousType::None, true, false, false, false, TEXT("attack__3_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Boss_PerilousThrust"), TEXT("Thrust"), TEXT("Boss_PerilousThrust"), 1.05f, 0.45f, 0.35f, 0.40f, EPerilousType::Thrust, true, false, false, false, TEXT("attack__4_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Boss_PerilousSweep"), TEXT("Sweep"), TEXT("Boss_PerilousSweep"), 1.00f, 0.48f, 0.30f, 0.42f, EPerilousType::Sweep, true, false, false, false, TEXT("slash__4_"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02") },
		{ TEXT("AM_Dodge"), NAME_None, NAME_None, 1.25f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, true, false, TEXT(""), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash") },
		{ TEXT("AM_HealDrink"), NAME_None, NAME_None, 1.10f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("power_up"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/MM_Rifle_Reload.MM_Rifle_Reload") },
		{ TEXT("AM_HitReact"), NAME_None, NAME_None, 1.10f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("impact"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01") },
		{ TEXT("AM_DeflectRecoil"), NAME_None, NAME_None, 1.15f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("block"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Med_01.MM_HitReact_Front_Med_01") },
		{ TEXT("AM_PostureBroken"), NAME_None, NAME_None, 0.90f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("impact__2_"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Hvy_01.MM_HitReact_Front_Hvy_01") },
		{ TEXT("AM_Deathblow_Attacker"), NAME_None, TEXT("Player_ChargedThrust"), 1.00f, 0.20f, 0.15f, 0.18f, EPerilousType::None, false, false, false, true, TEXT("attack"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") },
		{ TEXT("AM_Deathblow_Victim"), NAME_None, NAME_None, 1.00f, 0.0f, 0.0f, 0.0f, EPerilousType::None, false, false, false, false, TEXT("death"), TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01") }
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

	UAnimBlueprint* AshboundABP = CreateAshboundAnimBlueprint(MannySkeleton);
	UCombatFeedbackDataAsset* FeedbackDA = CreateFeedbackDataAsset(Sounds, CreatedMontages, DeflectVFX, BlockVFX, FleshVFX, DeathblowVFX);

	TMap<FString, UInputAction*> CustomActions;
	UInputMappingContext* AshboundIMC = nullptr;
	CreateEnhancedInputAssets(CustomActions, AshboundIMC);

	UWidgetBlueprint* HudWidgetBP = CreateHudWidgetBlueprint();

	// Create Blueprints: Player, Dummy, Boss, Controller, GameMode
	UBlueprint* PlayerBP = CreateSubclassBlueprint(TEXT("/Game/Ashbound/Blueprints/BP_AshboundPlayer"), AAshboundCharacter::StaticClass());
	if (PlayerBP && PlayerBP->GeneratedClass)
	{
		if (AAshboundCharacter* PlayerCDO = Cast<AAshboundCharacter>(PlayerBP->GeneratedClass->GetDefaultObject()))
		{
			if (MannyMesh && PlayerCDO->GetMesh())
			{
				PlayerCDO->GetMesh()->SetSkeletalMesh(MannyMesh);
				PlayerCDO->GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -90.0f));
				PlayerCDO->GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
				if (AshboundABP && AshboundABP->GeneratedClass)
				{
					PlayerCDO->GetMesh()->SetAnimInstanceClass(AshboundABP->GeneratedClass);
				}
			}
			if (KatanaMesh && PlayerCDO->GetKatanaMeshComponent())
			{
				PlayerCDO->GetKatanaMeshComponent()->SetStaticMesh(KatanaMesh);
			}
			if (PlayerCDO->GetCombatStateComponent())
			{
				PlayerCDO->GetCombatStateComponent()->FeedbackData = FeedbackDA;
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
			SetObjectPropertyByName(PlayerCDO, TEXT("GrappleAction"), CustomActions.FindRef(TEXT("IA_Grapple")));
		}
		FKismetEditorUtilities::CompileBlueprint(PlayerBP);
		SavePackageAsset(PlayerBP);
	}

	auto ConfigureEnemyBP = [&](const FString& Path, UClass* BaseClass, USkeletalMesh* MeshToUse, bool bIsDummy) -> UBlueprint*
	{
		UBlueprint* BP = CreateSubclassBlueprint(Path, BaseClass);
		if (BP && BP->GeneratedClass)
		{
			if (AAshboundEnemy* CDO = Cast<AAshboundEnemy>(BP->GeneratedClass->GetDefaultObject()))
			{
				if (MeshToUse && CDO->GetMesh())
				{
					CDO->GetMesh()->SetSkeletalMesh(MeshToUse);
					CDO->GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -90.0f));
					CDO->GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
					if (AshboundABP && AshboundABP->GeneratedClass)
					{
						CDO->GetMesh()->SetAnimInstanceClass(AshboundABP->GeneratedClass);
					}
				}
				if (KatanaMesh && CDO->GetKatanaMeshComponent())
				{
					CDO->GetKatanaMeshComponent()->SetStaticMesh(KatanaMesh);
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

	UBlueprint* DummyBP = ConfigureEnemyBP(TEXT("/Game/Ashbound/Blueprints/BP_AshboundDummy"), AAshboundEnemy::StaticClass(), MannyMesh, true);
	UBlueprint* BossBP = ConfigureEnemyBP(TEXT("/Game/Ashbound/Blueprints/BP_AshboundBoss"), AAshboundBossCharacter::StaticClass(), QuinnMesh ? QuinnMesh : MannyMesh, false);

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
