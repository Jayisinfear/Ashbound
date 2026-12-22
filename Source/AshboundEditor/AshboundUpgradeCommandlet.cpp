#include "AshboundUpgradeCommandlet.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/AshboundCameraShake.h"
#include "Animation/AshboundAnimInstance.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_LocalToComponentSpace.h"
#include "AnimGraphNode_ComponentToLocalSpace.h"
#include "AnimGraphNode_TwoBoneIK.h"
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_Inertialization.h"
#include "AnimGraphNode_Slot.h"
#include "BlueprintVariableNodeSpawner.h"
#include "K2Node_VariableGet.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/SkeletalMesh.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundNodeModulator.h"
#include "Sound/SoundNodeRandom.h"
#include "Sound/SoundNodeWavePlayer.h"
#include "Factories/SoundFactory.h"
#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "IAssetTools.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionPanner.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "MaterialShared.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundBase.h"
#include "FileHelpers.h"
#include "NiagaraActor.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionDotProduct.h"
#include "Materials/MaterialExpressionDivide.h"
#include "Materials/MaterialExpressionClamp.h"
#include "Materials/MaterialExpressionOneMinus.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraMeshRendererProperties.h"
#include "RetargetEditor/IKRetargetBatchOperation.h"
#include "Retargeter/IKRetargeter.h"

namespace
{
	bool SavePkg(UObject* Asset)
	{
		if (!Asset) return false;
		UPackage* Pkg = Asset->GetOutermost();
		if (!Pkg) return false;
		Pkg->MarkPackageDirty();
		FString FileName = FPackageName::LongPackageNameToFilename(Pkg->GetName(), Pkg->ContainsMap() ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.Error = GError;
		Args.bWarnOfLongFilename = false;
		return UPackage::SavePackage(Pkg, Asset, *FileName, Args);
	}

	void EnsureStaticMeshSocket(UStaticMesh* SM, FName SocketName, const FVector& RelLoc, const FRotator& RelRot = FRotator::ZeroRotator)
	{
		if (!SM) return;
		if (UStaticMeshSocket* Existing = SM->FindSocket(SocketName))
		{
			Existing->RelativeLocation = RelLoc;
			Existing->RelativeRotation = RelRot;
		}
		else
		{
			UStaticMeshSocket* Sock = NewObject<UStaticMeshSocket>(SM);
			Sock->SocketName = SocketName;
			Sock->RelativeLocation = RelLoc;
			Sock->RelativeRotation = RelRot;
			SM->AddSocket(Sock);
		}
		SM->MarkPackageDirty();
		SM->PostEditChange();
		SavePkg(SM);
	}

	USoundWave* ImportWav(const FString& WavPath, const FString& DestFolder, const FString& AssetName, bool bForceReimport = false)
	{
		const FString FullObjPath = FString::Printf(TEXT("%s/%s.%s"), *DestFolder, *AssetName, *AssetName);
		if (!bForceReimport)
		{
			if (USoundWave* Existing = LoadObject<USoundWave>(nullptr, *FullObjPath))
			{
				return Existing;
			}
		}
		if (!FPaths::FileExists(WavPath))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Upgrade] Missing WAV: %s"), *WavPath);
			return nullptr;
		}
		UAssetImportTask* Task = NewObject<UAssetImportTask>();
		Task->Filename = WavPath;
		Task->DestinationPath = DestFolder;
		Task->DestinationName = AssetName;
		Task->bAutomated = true;
		Task->bReplaceExisting = true;
		Task->bSave = true;
		IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
		AssetTools.ImportAssetTasks({ Task });
		return LoadObject<USoundWave>(nullptr, *FullObjPath);
	}

	USoundAttenuation* CreateOrUpdateAttenuation(const FString& AssetName, float InnerRadius, float FalloffDist)
	{
		const FString PkgPath = FString::Printf(TEXT("/Game/Ashbound/Audio/Attenuation/%s"), *AssetName);
		const FString ObjPath = FString::Printf(TEXT("%s.%s"), *PkgPath, *AssetName);
		USoundAttenuation* SA = LoadObject<USoundAttenuation>(nullptr, *ObjPath);
		if (!SA)
		{
			UPackage* Pkg = CreatePackage(*PkgPath);
			SA = NewObject<USoundAttenuation>(Pkg, *AssetName, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(SA);
		}
		SA->Attenuation.bAttenuate = true;
		SA->Attenuation.bSpatialize = true;
		SA->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		SA->Attenuation.AttenuationShapeExtents = FVector(InnerRadius, 0.0f, 0.0f);
		SA->Attenuation.FalloffDistance = FalloffDist;
		SA->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		SA->MarkPackageDirty();
		SA->PostEditChange();
		SavePkg(SA);
		return SA;
	}

	USoundCue* CreateOrUpdateSoundCue(
		const FString& CueName,
		const TArray<USoundWave*>& Waves,
		float PitchMin = 0.96f,
		float PitchMax = 1.04f,
		float VolMin = 0.92f,
		float VolMax = 1.04f)
	{
		TArray<USoundWave*> ValidWaves;
		for (USoundWave* W : Waves)
		{
			if (W)
			{
				ValidWaves.Add(W);
			}
		}
		if (ValidWaves.IsEmpty())
		{
			return nullptr;
		}
		const FString PkgPath = FString::Printf(TEXT("/Game/Ashbound/Audio/Cues/%s"), *CueName);
		const FString ObjPath = FString::Printf(TEXT("%s.%s"), *PkgPath, *CueName);
		USoundCue* Cue = LoadObject<USoundCue>(nullptr, *ObjPath);
		if (!Cue)
		{
			UPackage* Pkg = CreatePackage(*PkgPath);
			Cue = NewObject<USoundCue>(Pkg, *CueName, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Cue);
		}
		Cue->AllNodes.Empty();
		Cue->FirstNode = nullptr;
		USoundNodeModulator* Mod = NewObject<USoundNodeModulator>(Cue);
		Mod->PitchMin = PitchMin;
		Mod->PitchMax = PitchMax;
		Mod->VolumeMin = VolMin;
		Mod->VolumeMax = VolMax;
		Cue->AllNodes.Add(Mod);

		if (ValidWaves.Num() == 1)
		{
			USoundNodeWavePlayer* WP = NewObject<USoundNodeWavePlayer>(Cue);
			WP->SetSoundWave(ValidWaves[0]);
			WP->bLooping = false;
			Cue->AllNodes.Add(WP);
			Mod->ChildNodes.Reset();
			Mod->ChildNodes.Add(WP);
		}
		else
		{
			USoundNodeRandom* Rand = NewObject<USoundNodeRandom>(Cue);
			Rand->bRandomizeWithoutReplacement = true;
			TArray<USoundNode*> Children;
			for (USoundWave* W : ValidWaves)
			{
				USoundNodeWavePlayer* WP = NewObject<USoundNodeWavePlayer>(Cue);
				WP->SetSoundWave(W);
				WP->bLooping = false;
				Cue->AllNodes.Add(WP);
				Children.Add(WP);
			}
			Rand->SetChildNodes(Children);
			Rand->Weights.Init(1.0f, Children.Num());
			Cue->AllNodes.Add(Rand);
			Mod->ChildNodes.Reset();
			Mod->ChildNodes.Add(Rand);
		}
		Cue->FirstNode = Mod;
		Cue->CacheAggregateValues();
		Cue->MarkPackageDirty();
		Cue->PostEditChange();
		SavePkg(Cue);
		UE_LOG(LogTemp, Display, TEXT("[Upgrade] Built SoundCue %s (%d takes)"), *CueName, ValidWaves.Num());
		return Cue;
	}

	TArray<USoundWave*> ImportWavSeries(const FString& Prefix, int32 MaxCount)
	{
		TArray<USoundWave*> Out;
		for (int32 i = 1; i <= MaxCount; ++i)
		{
			const FString Name = FString::Printf(TEXT("%s_%02d"), *Prefix, i);
			const FString FilePath = FString::Printf(TEXT("C:/Dev/Ashbound_Sources/audio/mastered_v4/%s.wav"), *Name);
			if (!FPaths::FileExists(FilePath))
			{
				continue;
			}
			if (USoundWave* W = ImportWav(FilePath, TEXT("/Game/Ashbound/Audio/V4"), Name, /*bForceReimport=*/true))
			{
				Out.Add(W);
			}
		}
		return Out;
	}

	void LogMaterialCompileStatus(UMaterial* Mat)
	{
		if (!Mat) return;
		if (FMaterialResource* Res = Mat->GetMaterialResource(SP_PCD3D_SM6))
		{
			const TArray<FString>& Errs = Res->GetCompileErrors();
			if (Errs.Num() > 0)
			{
				for (const FString& E : Errs)
				{
					UE_LOG(LogTemp, Error, TEXT("[Upgrade][MAT_ERR] %s: %s"), *Mat->GetName(), *E);
				}
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("[Upgrade][MAT_OK] %s (SM6 0 compile errors, blend=%d, sm=%d)"),
					*Mat->GetName(), static_cast<int32>(Mat->BlendMode), static_cast<int32>(Mat->GetShadingModels().GetFirstShadingModel()));
			}
		}
	}

	UMaterial* CreateRadialNiagaraMat(const FString& AssetName, const FLinearColor& EmissiveCol, float RadialExp)
	{
		const FString PkgPath = FString::Printf(TEXT("/Game/Ashbound/Materials/%s"), *AssetName);
		const FString ObjPath = FString::Printf(TEXT("%s.%s"), *PkgPath, *AssetName);
		UMaterial* Mat = LoadObject<UMaterial>(nullptr, *ObjPath);
		if (!Mat)
		{
			UPackage* Pkg = CreatePackage(*PkgPath);
			Mat = NewObject<UMaterial>(Pkg, *AssetName, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Mat);
		}
		Mat->PreEditChange(nullptr);
		// ALWAYS rebuild expression graph so fixed float2 UV math replaces the broken float2 - float3 nodes!
		if (UMaterialEditorOnlyData* EdData = Mat->GetEditorOnlyData())
		{
			EdData->ExpressionCollection.Expressions.Empty();
			EdData->EmissiveColor.Expression = nullptr;
			EdData->Opacity.Expression = nullptr;

			auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
			UV->CoordinateIndex = 0;
			Mat->GetExpressionCollection().AddExpression(UV);

			auto* Half = NewObject<UMaterialExpressionConstant2Vector>(Mat);
			Half->R = 0.5f;
			Half->G = 0.5f;
			Mat->GetExpressionCollection().AddExpression(Half);

			auto* Sub = NewObject<UMaterialExpressionSubtract>(Mat);
			Sub->A.Connect(0, UV);
			Sub->B.Connect(0, Half);
			Mat->GetExpressionCollection().AddExpression(Sub);

			auto* Dot = NewObject<UMaterialExpressionDotProduct>(Mat);
			Dot->A.Connect(0, Sub);
			Dot->B.Connect(0, Sub);
			Mat->GetExpressionCollection().AddExpression(Dot);

			auto* NormSq = NewObject<UMaterialExpressionMultiply>(Mat);
			NormSq->A.Connect(0, Dot);
			NormSq->ConstB = 4.0f;
			Mat->GetExpressionCollection().AddExpression(NormSq);

			auto* Clp = NewObject<UMaterialExpressionClamp>(Mat);
			Clp->Input.Connect(0, NormSq);
			Clp->MinDefault = 0.0f;
			Clp->MaxDefault = 1.0f;
			Mat->GetExpressionCollection().AddExpression(Clp);

			auto* OneMinus = NewObject<UMaterialExpressionOneMinus>(Mat);
			OneMinus->Input.Connect(0, Clp);
			Mat->GetExpressionCollection().AddExpression(OneMinus);

			auto* Pow = NewObject<UMaterialExpressionPower>(Mat);
			Pow->Base.Connect(0, OneMinus);
			Pow->ConstExponent = RadialExp;
			Mat->GetExpressionCollection().AddExpression(Pow);

			auto* Em = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			Em->Constant = EmissiveCol;
			Mat->GetExpressionCollection().AddExpression(Em);

			auto* Mul = NewObject<UMaterialExpressionMultiply>(Mat);
			Mul->A.Connect(0, Em);
			Mul->B.Connect(0, Pow);
			Mat->GetExpressionCollection().AddExpression(Mul);

			EdData->EmissiveColor.Connect(0, Mul);
			EdData->Opacity.Connect(0, Pow);
		}
		Mat->BlendMode = BLEND_Additive;
		Mat->SetShadingModel(MSM_Unlit);
		Mat->SetMaterialUsage(MATUSAGE_NiagaraSprites);
		Mat->SetMaterialUsage(MATUSAGE_NiagaraRibbons);
		Mat->SetMaterialUsage(MATUSAGE_NiagaraMeshParticles);
		Mat->MarkPackageDirty();
		Mat->PostEditChange();
		LogMaterialCompileStatus(Mat);
		SavePkg(Mat);
		return Mat;
	}

	void AuditNiagaraSystem(UNiagaraSystem* Sys)
	{
		if (!Sys) return;
		for (const FNiagaraEmitterHandle& Handle : Sys->GetEmitterHandles())
		{
			if (const FVersionedNiagaraEmitterData* ED = Handle.GetEmitterData())
			{
				for (const UNiagaraRendererProperties* R : ED->GetRenderers())
				{
					FString MatName = TEXT("(none)");
					if (const UNiagaraSpriteRendererProperties* S = Cast<UNiagaraSpriteRendererProperties>(R))
					{
						MatName = GetNameSafe(S->Material);
					}
					else if (const UNiagaraRibbonRendererProperties* Rb = Cast<UNiagaraRibbonRendererProperties>(R))
					{
						MatName = GetNameSafe(Rb->Material);
					}
					UE_LOG(LogTemp, Display, TEXT("[Upgrade][NS_AUDIT] %s | emitter=%s | enabled=%d | renderer=%s | mat=%s"),
						*Sys->GetName(), *Handle.GetName().ToString(), Handle.GetIsEnabled() ? 1 : 0, *GetNameSafe(R ? R->GetClass() : nullptr), *MatName);
				}
			}
		}
	}

	UNiagaraSystem* BuildCleanNiagara(const FString& DestName, const FString& SrcSysPath, const FString& MatName, const FLinearColor& Color, float Exp, bool bDisableNonSprites)
	{
		const FString DestObjPath = FString::Printf(TEXT("/Game/Ashbound/VFX/%s.%s"), *DestName, *DestName);
		UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, *DestObjPath);
		if (!Sys)
		{
			UNiagaraSystem* Src = LoadObject<UNiagaraSystem>(nullptr, *SrcSysPath);
			if (!Src)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Upgrade] Missing Niagara source %s"), *SrcSysPath);
				return nullptr;
			}
			IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
			Sys = Cast<UNiagaraSystem>(AssetTools.DuplicateAsset(DestName, TEXT("/Game/Ashbound/VFX"), Src));
		}
		if (!Sys) return nullptr;
		UMaterial* Mat = CreateRadialNiagaraMat(MatName, Color, Exp);
		if (Mat)
		{
			for (FNiagaraEmitterHandle& Handle : Sys->GetEmitterHandles())
			{
				bool bHasNonSprite = false;
				bool bHasSprite = false;
				if (FVersionedNiagaraEmitterData* ED = Handle.GetEmitterData())
				{
					for (UNiagaraRendererProperties* R : ED->GetRenderers())
					{
						if (UNiagaraSpriteRendererProperties* S = Cast<UNiagaraSpriteRendererProperties>(R))
						{
							S->Material = Mat;
							S->SetIsEnabled(true);
							bHasSprite = true;
						}
						else if (UNiagaraRibbonRendererProperties* Rb = Cast<UNiagaraRibbonRendererProperties>(R))
						{
							if (bDisableNonSprites)
							{
								Rb->SetIsEnabled(false);
							}
							else
							{
								Rb->Material = Mat;
							}
							bHasNonSprite = true;
						}
						else if (UNiagaraMeshRendererProperties* MeshR = Cast<UNiagaraMeshRendererProperties>(R))
						{
							if (bDisableNonSprites)
							{
								MeshR->SetIsEnabled(false);
							}
							bHasNonSprite = true;
						}
					}
				}
				const bool bIsRibbonName = Handle.GetName().ToString().Contains(TEXT("Ribbon"), ESearchCase::IgnoreCase);
				if (bDisableNonSprites && (bIsRibbonName || (bHasNonSprite && !bHasSprite)))
				{
					Handle.SetIsEnabled(false, *Sys, false);
					continue;
				}
				Handle.SetIsEnabled(bHasSprite || !bDisableNonSprites, *Sys, false);
			}
		}
		Sys->RequestCompile(false);
		Sys->PostEditChange();
		AuditNiagaraSystem(Sys);
		SavePkg(Sys);
		return Sys;
	}

	UEdGraphPin* FindPosePin(UEdGraphNode* Node, EEdGraphPinDirection Dir)
	{
		if (!Node) return nullptr;
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin && Pin->Direction == Dir &&
				(Pin->PinType.PinCategory == TEXT("struct")) &&
				Pin->PinType.PinSubCategoryObject.IsValid() &&
				Pin->PinType.PinSubCategoryObject->GetName().Contains(TEXT("PoseLink")))
			{
				return Pin;
			}
		}
		return nullptr;
	}

	bool UpgradeGreystoneAnimGraph()
	{
		UAnimBlueprint* ABP = LoadObject<UAnimBlueprint>(nullptr, TEXT("/Game/Ashbound/Animations/Greystone/ABP_Greystone.ABP_Greystone"));
		if (!ABP)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Upgrade] ABP_Greystone not found"));
			return false;
		}
		UEdGraph* AnimGraph = nullptr;
		for (UEdGraph* G : ABP->FunctionGraphs)
		{
			if (G && G->GetFName() == TEXT("AnimGraph"))
			{
				AnimGraph = G;
				break;
			}
		}
		if (!AnimGraph)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Upgrade] AnimGraph not found in ABP_Greystone"));
			return false;
		}
		auto ConfigureFootIKNode = [](UAnimGraphNode_TwoBoneIK* IKNode, FName BoneName)
		{
			if (!IKNode) return;
			const bool bIsLeft = (BoneName == TEXT("foot_l"));
			IKNode->Node.IKBone = FBoneReference(BoneName);
			IKNode->Node.EffectorLocationSpace = EBoneControlSpace::BCS_BoneSpace;
			IKNode->Node.EffectorTarget = FBoneSocketTarget(BoneName);
			IKNode->Node.JointTargetLocationSpace = EBoneControlSpace::BCS_ComponentSpace;
			IKNode->Node.JointTarget = FBoneSocketTarget();
			// Wide natural armored stance knee pole in component space (prevents valgus inward collapse).
			IKNode->Node.JointTargetLocation = bIsLeft ? FVector(48.0, 75.0, 48.0) : FVector(-48.0, 75.0, 48.0);
			IKNode->Node.bAllowTwist = false;
			IKNode->Node.TwistAxis = FAxis(FVector::ForwardVector);
			IKNode->Node.bAllowStretching = false;
			IKNode->Node.bMaintainEffectorRelRot = false;
			IKNode->Node.bTakeRotationFromEffectorSpace = false;
			IKNode->Node.AlphaInputType = EAnimAlphaInputType::Bool;
			IKNode->Node.bAlphaBoolEnabled = false;
			IKNode->Node.AlphaBoolBlend.BlendInTime = 0.08f;
			IKNode->Node.AlphaBoolBlend.BlendOutTime = 0.08f;
		};
		auto SyncFootIKPinDefaults = [](UAnimGraphNode_TwoBoneIK* IKNode)
		{
			if (!IKNode) return;
			const FName JointTargetPinName = GET_MEMBER_NAME_CHECKED(FAnimNode_TwoBoneIK, JointTargetLocation);
			if (IKNode->FindPin(JointTargetPinName))
			{
				IKNode->SetDefaultValue(JointTargetPinName, IKNode->Node.JointTargetLocation);
			}
		};

		auto FindBoolAlphaPin = [](UEdGraphNode* Node) -> UEdGraphPin*
		{
			if (!Node) return nullptr;
			if (UEdGraphPin* P = Node->FindPin(TEXT("bAlphaBoolEnabled"))) return P;
			if (UEdGraphPin* P = Node->FindPin(TEXT("AlphaBoolEnabled"))) return P;
			return Node->FindPin(TEXT("Alpha"));
		};

		// Upgrade only when explicit marker confirms graph was previously wired.
		bool bAlreadyWired = false;
		for (UEdGraphNode* N : AnimGraph->Nodes)
		{
			if (N && N->NodeComment.Contains(TEXT("ASHBOUND_FOOTIK_V1")))
			{
				bAlreadyWired = true;
				break;
			}
		}
		if (bAlreadyWired)
		{
			auto HasReciprocalLink = [](const UEdGraphPin* Pin) -> bool
			{
				if (!Pin || Pin->LinkedTo.IsEmpty()) return false;
				for (const UEdGraphPin* Other : Pin->LinkedTo)
				{
					if (!Other || !Other->LinkedTo.Contains(Pin)) return false;
				}
				return true;
			};
			auto IsLinkedToGetter = [&](const UEdGraphPin* Pin, FName ExpectedMember) -> bool
			{
				if (!HasReciprocalLink(Pin)) return false;
				for (const UEdGraphPin* Other : Pin->LinkedTo)
				{
					if (const UK2Node_VariableGet* Getter = Other ? Cast<UK2Node_VariableGet>(Other->GetOwningNode()) : nullptr)
					{
						if (Getter->VariableReference.GetMemberName() == ExpectedMember) return true;
					}
				}
				return false;
			};
			int32 UpdatedCount = 0;
			bool bLinksValid = true;
			for (UEdGraphNode* N : AnimGraph->Nodes)
			{
				if (UAnimGraphNode_TwoBoneIK* IK = Cast<UAnimGraphNode_TwoBoneIK>(N))
				{
					const FName BoneName = IK->Node.IKBone.BoneName;
					if (BoneName != TEXT("foot_l") && BoneName != TEXT("foot_r"))
					{
						continue;
					}
					const FName ExpectedEffVar = (BoneName == TEXT("foot_l")) ? FName(TEXT("LeftFootEffectorLoc")) : FName(TEXT("RightFootEffectorLoc"));
					ConfigureFootIKNode(IK, BoneName);
					SyncFootIKPinDefaults(IK);
					UEdGraphPin* PoseIn = FindPosePin(IK, EGPD_Input);
					UEdGraphPin* PoseOut = FindPosePin(IK, EGPD_Output);
					UEdGraphPin* EffPin = IK->FindPin(TEXT("EffectorLocation"));
					UEdGraphPin* AlphaPin = FindBoolAlphaPin(IK);
					const bool bNodeLinked = HasReciprocalLink(PoseIn)
						&& HasReciprocalLink(PoseOut)
						&& IsLinkedToGetter(EffPin, ExpectedEffVar)
						&& IsLinkedToGetter(AlphaPin, TEXT("bEnableFootIK"));
					if (!bNodeLinked)
					{
						UE_LOG(LogTemp, Error, TEXT("[Upgrade][FOOTIK] Existing %s node failed link validation (PoseIn=%d PoseOut=%d Eff=%d Alpha=%d)."),
							*BoneName.ToString(),
							HasReciprocalLink(PoseIn) ? 1 : 0,
							HasReciprocalLink(PoseOut) ? 1 : 0,
							IsLinkedToGetter(EffPin, ExpectedEffVar) ? 1 : 0,
							IsLinkedToGetter(AlphaPin, TEXT("bEnableFootIK")) ? 1 : 0);
						bLinksValid = false;
					}
					++UpdatedCount;
					UE_LOG(LogTemp, Display, TEXT("[Upgrade][FOOTIK] Updated %s: EffectorSpace=BCS_BoneSpace JointTarget=(%.1f, %.1f, %.1f) bAllowTwist=0 bAllowStretching=0"),
						*BoneName.ToString(),
						IK->Node.JointTargetLocation.X,
						IK->Node.JointTargetLocation.Y,
						IK->Node.JointTargetLocation.Z);
				}
			}
			if (UpdatedCount != 2 || !bLinksValid)
			{
				UE_LOG(LogTemp, Error, TEXT("[Upgrade][FOOTIK] Expected 2 fully linked TwoBoneIK foot nodes (foot_l/foot_r), updated=%d linksValid=%d!"),
					UpdatedCount, bLinksValid ? 1 : 0);
				return false;
			}
			ABP->MarkPackageDirty();
			FBlueprintEditorUtils::MarkBlueprintAsModified(ABP);
			FKismetEditorUtilities::CompileBlueprint(ABP);
			const bool bCompiledOk = (ABP->Status != BS_Error);
			const bool bSavedOk = bCompiledOk && SavePkg(ABP);
			UE_LOG(LogTemp, Display, TEXT("[Upgrade][FOOTIK] Re-wired existing ABP_Greystone TwoBoneIK nodes (compiled=%d saved=%d)."),
				bCompiledOk ? 1 : 0, bSavedOk ? 1 : 0);
			return bSavedOk;
		}
		UAnimGraphNode_Root* RootNode = FBlueprintEditorUtils::GetAnimGraphRoot(AnimGraph);
		if (!RootNode) return false;
		UEdGraphPin* RootIn = FindPosePin(RootNode, EGPD_Input);
		if (!RootIn || RootIn->LinkedTo.Num() == 0) return false;

		// Splice right before Inertialization if present, else right before Root.
		UEdGraphPin* TargetInPin = RootIn;
		UEdGraphNode* AnchorNode = RootNode;
		if (UAnimGraphNode_Inertialization* Inert = Cast<UAnimGraphNode_Inertialization>(RootIn->LinkedTo[0]->GetOwningNode()))
		{
			if (UEdGraphPin* InertIn = FindPosePin(Inert, EGPD_Input); InertIn && InertIn->LinkedTo.Num() > 0)
			{
				TargetInPin = InertIn;
				AnchorNode = Inert;
			}
		}
		UEdGraphPin* UpstreamOut = TargetInPin->LinkedTo[0];
		const UEdGraphSchema* Schema = AnimGraph->GetSchema();
		if (!UpstreamOut || !Schema)
		{
			return false;
		}
		TargetInPin->BreakAllPinLinks();

		TArray<UEdGraphNode*> CreatedNodes;
		bool bLinkFailure = false;
		auto SpawnVar = [&](FName VarName, int32 X, int32 Y) -> UEdGraphPin*
		{
			FProperty* Prop = UAshboundAnimInstance::StaticClass()->FindPropertyByName(VarName);
			if (!Prop) return nullptr;
			UBlueprintVariableNodeSpawner* Spawner = UBlueprintVariableNodeSpawner::CreateFromMemberOrParam(
				UK2Node_VariableGet::StaticClass(), Prop, nullptr, UAshboundAnimInstance::StaticClass());
			if (!Spawner) return nullptr;
			UEdGraphNode* N = Spawner->Invoke(AnimGraph, IBlueprintNodeBinder::FBindingSet(), FVector2D(X, Y));
			if (N) { CreatedNodes.Add(N); }
			if (UK2Node_VariableGet* G = Cast<UK2Node_VariableGet>(N)) return G->GetValuePin();
			return nullptr;
		};
		auto LinkLog = [&](UEdGraphPin* A, UEdGraphPin* B, const TCHAR* Label) -> bool
		{
			const bool bOk = (A && B && Schema->TryCreateConnection(A, B));
			UE_LOG(LogTemp, Display, TEXT("[Upgrade] Link %s: %s (A=%d B=%d)"), Label, bOk ? TEXT("OK") : TEXT("FAIL"), !!A, !!B);
			bLinkFailure |= !bOk;
			return bOk;
		};

		const int32 BaseX = AnchorNode->NodePosX + 40;
		const int32 BaseY = AnchorNode->NodePosY + 220;

		// Local -> Component
		FGraphNodeCreator<UAnimGraphNode_LocalToComponentSpace> L2CCreator(*AnimGraph);
		UAnimGraphNode_LocalToComponentSpace* L2C = L2CCreator.CreateNode();
		L2C->NodePosX = BaseX; L2C->NodePosY = BaseY;
		L2C->NodeComment = TEXT("ASHBOUND_FOOTIK_V1");
		L2CCreator.Finalize();
		CreatedNodes.Add(L2C);

		// Left Foot TwoBoneIK
		FGraphNodeCreator<UAnimGraphNode_TwoBoneIK> IKLCreator(*AnimGraph);
		UAnimGraphNode_TwoBoneIK* IKL = IKLCreator.CreateNode();
		IKL->NodePosX = BaseX + 200; IKL->NodePosY = BaseY;
		ConfigureFootIKNode(IKL, TEXT("foot_l"));
		IKLCreator.Finalize();
		SyncFootIKPinDefaults(IKL);
		CreatedNodes.Add(IKL);

		// Right Foot TwoBoneIK
		FGraphNodeCreator<UAnimGraphNode_TwoBoneIK> IKRCreator(*AnimGraph);
		UAnimGraphNode_TwoBoneIK* IKR = IKRCreator.CreateNode();
		IKR->NodePosX = BaseX + 460; IKR->NodePosY = BaseY;
		ConfigureFootIKNode(IKR, TEXT("foot_r"));
		IKRCreator.Finalize();
		SyncFootIKPinDefaults(IKR);
		CreatedNodes.Add(IKR);

		// Subtle Upper-Body Breathing / Guard Posture Layer on spine_02
		FGraphNodeCreator<UAnimGraphNode_ModifyBone> BreathCreator(*AnimGraph);
		UAnimGraphNode_ModifyBone* Breath = BreathCreator.CreateNode();
		Breath->NodePosX = BaseX + 720; Breath->NodePosY = BaseY;
		Breath->Node.BoneToModify = FBoneReference(TEXT("spine_02"));
		Breath->Node.TranslationMode = EBoneModificationMode::BMM_Ignore;
		Breath->Node.ScaleMode = EBoneModificationMode::BMM_Ignore;
		Breath->Node.RotationMode = EBoneModificationMode::BMM_Additive;
		Breath->Node.RotationSpace = EBoneControlSpace::BCS_ComponentSpace;
		Breath->Node.Alpha = 0.65f;
		BreathCreator.Finalize();
		CreatedNodes.Add(Breath);

		// Component -> Local
		FGraphNodeCreator<UAnimGraphNode_ComponentToLocalSpace> C2LCreator(*AnimGraph);
		UAnimGraphNode_ComponentToLocalSpace* C2L = C2LCreator.CreateNode();
		C2L->NodePosX = BaseX + 980; C2L->NodePosY = BaseY;
		C2LCreator.Finalize();
		CreatedNodes.Add(C2L);

		LinkLog(UpstreamOut, FindPosePin(L2C, EGPD_Input), TEXT("Upstream->L2C"));
		LinkLog(FindPosePin(L2C, EGPD_Output), FindPosePin(IKL, EGPD_Input), TEXT("L2C->IKL"));
		LinkLog(FindPosePin(IKL, EGPD_Output), FindPosePin(IKR, EGPD_Input), TEXT("IKL->IKR"));
		LinkLog(FindPosePin(IKR, EGPD_Output), FindPosePin(Breath, EGPD_Input), TEXT("IKR->Breath"));
		LinkLog(FindPosePin(Breath, EGPD_Output), FindPosePin(C2L, EGPD_Input), TEXT("Breath->C2L"));
		LinkLog(FindPosePin(C2L, EGPD_Output), TargetInPin, TEXT("C2L->Target"));

		LinkLog(SpawnVar(TEXT("LeftFootEffectorLoc"), BaseX + 80, BaseY + 180), IKL->FindPin(TEXT("EffectorLocation")), TEXT("LeftLoc->IKL"));
		LinkLog(SpawnVar(TEXT("bEnableFootIK"), BaseX + 80, BaseY + 230), FindBoolAlphaPin(IKL), TEXT("bEnableFootIK->IKL"));
		LinkLog(SpawnVar(TEXT("RightFootEffectorLoc"), BaseX + 340, BaseY + 180), IKR->FindPin(TEXT("EffectorLocation")), TEXT("RightLoc->IKR"));
		LinkLog(SpawnVar(TEXT("bEnableFootIK"), BaseX + 340, BaseY + 230), FindBoolAlphaPin(IKR), TEXT("bEnableFootIK->IKR"));
		LinkLog(SpawnVar(TEXT("UpperBodyBreathRot"), BaseX + 600, BaseY + 180), Breath->FindPin(TEXT("Rotation")), TEXT("BreathRot->ModifyBone"));

		if (bLinkFailure)
		{
			UE_LOG(LogTemp, Error, TEXT("[Upgrade][FOOTIK] Failed to wire one or more FootIK links — rolling back created nodes!"));
			TargetInPin->BreakAllPinLinks();
			for (UEdGraphNode* N : CreatedNodes)
			{
				if (N) { AnimGraph->RemoveNode(N); }
			}
			const bool bRestored = UpstreamOut && TargetInPin && Schema->TryCreateConnection(UpstreamOut, TargetInPin);
			if (!bRestored)
			{
				UE_LOG(LogTemp, Error, TEXT("[Upgrade][FOOTIK] Rollback failed to restore the original pose link!"));
			}
			return false;
		}

		ABP->MarkPackageDirty();
		FBlueprintEditorUtils::MarkBlueprintAsModified(ABP);
		FKismetEditorUtilities::CompileBlueprint(ABP);
		const bool bCompiledOk = (ABP->Status != BS_Error);
		const bool bSavedOk = bCompiledOk && SavePkg(ABP);
		UE_LOG(LogTemp, Display, TEXT("[Upgrade][FOOTIK] Wired TwoBoneIK + spine_02 breathing into ABP_Greystone (compiled=%d saved=%d)."),
			bCompiledOk ? 1 : 0, bSavedOk ? 1 : 0);
		return bSavedOk;
	}

	bool UpgradeFacialAnimGraph(const TCHAR* ABPPath, const TCHAR* Label)
	{
		UAnimBlueprint* ABP = LoadObject<UAnimBlueprint>(nullptr, ABPPath);
		if (!ABP)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Upgrade][FACE] %s not found at %s"), Label, ABPPath);
			return false;
		}
		if (!ABP->ParentClass || !ABP->ParentClass->IsChildOf(UAshboundAnimInstance::StaticClass()))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Upgrade][FACE] %s parent class is %s (expected UAshboundAnimInstance) — skipping!"),
				Label, *GetNameSafe(ABP->ParentClass));
			return false;
		}
		UEdGraph* AnimGraph = nullptr;
		for (UEdGraph* G : ABP->FunctionGraphs)
		{
			if (G && G->GetFName() == TEXT("AnimGraph"))
			{
				AnimGraph = G;
				break;
			}
		}
		if (!AnimGraph)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Upgrade][FACE] AnimGraph not found in %s"), Label);
			return false;
		}
		// Idempotent guard: if ASHBOUND_FACE_V1 already wired, ensure 'head' uses BMM_Replace for zero-oscillation camera gaze!
		const TArray<UEdGraphNode*> InitialAnimGraphNodes = AnimGraph->Nodes;
		for (UEdGraphNode* N : InitialAnimGraphNodes)
		{
			if (N && N->NodeComment.Contains(TEXT("ASHBOUND_FACE_V1")))
			{
				bool bFoundHeadNode = false;
				bool bFoundLeftEyeNode = false;
				bool bFoundRightEyeNode = false;
				bool bUpdatedGraph = false;
				const UEdGraphSchema* Schema = AnimGraph->GetSchema();
				auto IsRotationLinkedTo = [](UAnimGraphNode_ModifyBone* MB, FName PropertyName) -> bool
				{
					UEdGraphPin* RotationPin = MB ? MB->FindPin(TEXT("Rotation")) : nullptr;
					if (!RotationPin) return false;
					for (UEdGraphPin* LinkedPin : RotationPin->LinkedTo)
					{
						if (UK2Node_VariableGet* Getter = LinkedPin ? Cast<UK2Node_VariableGet>(LinkedPin->GetOwningNode()) : nullptr)
						{
							if (Getter->VariableReference.GetMemberName() == PropertyName) return true;
						}
					}
					return false;
				};
				auto IsTranslationLinkedTo = [](UAnimGraphNode_ModifyBone* MB, FName PropertyName) -> bool
				{
					UEdGraphPin* TranslationPin = MB ? MB->FindPin(TEXT("Translation")) : nullptr;
					if (!TranslationPin) return false;
					for (UEdGraphPin* LinkedPin : TranslationPin->LinkedTo)
					{
						if (UK2Node_VariableGet* Getter = LinkedPin ? Cast<UK2Node_VariableGet>(LinkedPin->GetOwningNode()) : nullptr)
						{
							if (Getter->VariableReference.GetMemberName() == PropertyName) return true;
						}
					}
					return false;
				};
				// Keep iteration stable: repairing a stale brow binding creates a getter node in this graph.
				const TArray<UEdGraphNode*> ExistingAnimGraphNodes = AnimGraph->Nodes;
				for (UEdGraphNode* MBN : ExistingAnimGraphNodes)
				{
					if (UAnimGraphNode_ModifyBone* MB = Cast<UAnimGraphNode_ModifyBone>(MBN))
					{
						bFoundLeftEyeNode |= MB->Node.BoneToModify.BoneName == TEXT("L_eye") && IsRotationLinkedTo(MB, TEXT("FaceEyeLRot"));
						bFoundRightEyeNode |= MB->Node.BoneToModify.BoneName == TEXT("R_eye") && IsRotationLinkedTo(MB, TEXT("FaceEyeRRot"));
						if (MB->Node.BoneToModify.BoneName == TEXT("head"))
						{
							bFoundHeadNode = true;
							if (MB->Node.RotationMode != EBoneModificationMode::BMM_Replace ||
								MB->Node.RotationSpace != EBoneControlSpace::BCS_ComponentSpace)
							{
								MB->Node.RotationMode = EBoneModificationMode::BMM_Replace;
								MB->Node.RotationSpace = EBoneControlSpace::BCS_ComponentSpace;
								bUpdatedGraph = true;
							}
						}
						const FName BoneName = MB->Node.BoneToModify.BoneName;
						FName BrowProperty;
						if (BoneName == TEXT("L_brow_mid")) BrowProperty = TEXT("FaceBrowLLoc");
						if (BoneName == TEXT("R_brow_mid")) BrowProperty = TEXT("FaceBrowRLoc");
						if (!BrowProperty.IsNone())
						{
							if (MB->Node.RotationMode != EBoneModificationMode::BMM_Ignore ||
								MB->Node.TranslationMode != EBoneModificationMode::BMM_Additive ||
								MB->Node.TranslationSpace != EBoneControlSpace::BCS_BoneSpace ||
								!IsTranslationLinkedTo(MB, BrowProperty))
							{
								MB->Node.RotationMode = EBoneModificationMode::BMM_Ignore;
								MB->Node.TranslationMode = EBoneModificationMode::BMM_Additive;
								MB->Node.TranslationSpace = EBoneControlSpace::BCS_BoneSpace;
								UEdGraphPin* RotationPin = MB->FindPin(TEXT("Rotation"));
								if (RotationPin) RotationPin->BreakAllPinLinks();
								UEdGraphPin* TranslationPin = MB->FindPin(TEXT("Translation"));
								if (TranslationPin) TranslationPin->BreakAllPinLinks();
								FProperty* Prop = UAshboundAnimInstance::StaticClass()->FindPropertyByName(BrowProperty);
								UBlueprintVariableNodeSpawner* Spawner = Prop ? UBlueprintVariableNodeSpawner::CreateFromMemberOrParam(
									UK2Node_VariableGet::StaticClass(), Prop, nullptr, UAshboundAnimInstance::StaticClass()) : nullptr;
								UK2Node_VariableGet* Getter = Spawner ? Cast<UK2Node_VariableGet>(Spawner->Invoke(AnimGraph, IBlueprintNodeBinder::FBindingSet(), FVector2D(MB->NodePosX, MB->NodePosY + 180))) : nullptr;
								if (!Getter || !TranslationPin || !Schema || !Schema->TryCreateConnection(Getter->GetValuePin(), TranslationPin))
								{
									UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] Failed to repair brow binding %s in %s."), *BrowProperty.ToString(), Label);
									return false;
								}
								bUpdatedGraph = true;
							}
						}
					}
				}
				if (!bFoundHeadNode)
				{
					UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] %s has ASHBOUND_FACE_V1 marker but is missing 'head' ModifyBone node!"), Label);
					return false;
				}
				if (bFoundLeftEyeNode && bFoundRightEyeNode)
				{
					if (bUpdatedGraph)
					{
						FBlueprintEditorUtils::MarkBlueprintAsModified(ABP);
						FKismetEditorUtilities::CompileBlueprint(ABP);
						const bool bCompiledOk = (ABP->Status != BS_Error);
						const bool bSavedOk = bCompiledOk && SavePkg(ABP);
						UE_LOG(LogTemp, Display, TEXT("[Upgrade][FACE] Repaired head/brow bindings in %s (compiled=%d saved=%d)."),
							Label, bCompiledOk ? 1 : 0, bSavedOk ? 1 : 0);
						return bSavedOk;
					}
					UE_LOG(LogTemp, Display, TEXT("[Upgrade][FACE] %s already wires head and both eye properties correctly."), Label);
					return true;
				}

				// Existing face chains predate eye control. Insert missing eye nodes immediately
				// before ComponentToLocalSpace so their rotations inherit the animated head pose.
				UAnimGraphNode_ComponentToLocalSpace* C2L = nullptr;
				for (UEdGraphNode* Candidate : AnimGraph->Nodes)
				{
					if (UAnimGraphNode_ComponentToLocalSpace* Found = Cast<UAnimGraphNode_ComponentToLocalSpace>(Candidate))
					{
						if (UEdGraphPin* In = FindPosePin(Found, EGPD_Input); In && In->LinkedTo.Num() > 0)
						{
							C2L = Found;
							break;
						}
					}
				}
				UEdGraphPin* C2LIn = C2L ? FindPosePin(C2L, EGPD_Input) : nullptr;
				UEdGraphPin* ChainOut = (C2LIn && C2LIn->LinkedTo.Num() > 0) ? C2LIn->LinkedTo[0] : nullptr;
				if (!C2LIn || !ChainOut || !Schema)
				{
					UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] %s has a face marker but no component-space splice point."), Label);
					return false;
				}
				C2LIn->BreakAllPinLinks();
				bool bEyeRepairOk = true;
				const TPair<const TCHAR*, const TCHAR*> EyeCfgs[] = {
					{ TEXT("L_eye"), TEXT("FaceEyeLRot") }, { TEXT("R_eye"), TEXT("FaceEyeRRot") }
				};
				int32 EyeNodeIndex = 0;
				for (const auto& EyeCfg : EyeCfgs)
				{
					const FName BoneName(EyeCfg.Key);
					const bool bAlreadyWired = (BoneName == TEXT("L_eye")) ? bFoundLeftEyeNode : bFoundRightEyeNode;
					if (bAlreadyWired) continue;
					if (!ABP->TargetSkeleton || ABP->TargetSkeleton->GetReferenceSkeleton().FindBoneIndex(BoneName) == INDEX_NONE)
					{
						UE_LOG(LogTemp, Warning, TEXT("[Upgrade][FACE] %s skeleton has no '%s' eye bone; leaving that eye unmodified."), Label, EyeCfg.Key);
						continue;
					}
					FGraphNodeCreator<UAnimGraphNode_ModifyBone> Creator(*AnimGraph);
					UAnimGraphNode_ModifyBone* EyeNode = Creator.CreateNode();
					EyeNode->NodePosX = C2L->NodePosX - 240 + EyeNodeIndex * 220;
					EyeNode->NodePosY = C2L->NodePosY + 360;
					EyeNode->Node.BoneToModify = FBoneReference(BoneName);
					EyeNode->Node.TranslationMode = EBoneModificationMode::BMM_Ignore;
					EyeNode->Node.RotationMode = EBoneModificationMode::BMM_Additive;
					EyeNode->Node.RotationSpace = EBoneControlSpace::BCS_BoneSpace;
					EyeNode->Node.ScaleMode = EBoneModificationMode::BMM_Ignore;
					EyeNode->Node.AlphaInputType = EAnimAlphaInputType::Bool;
					EyeNode->Node.bAlphaBoolEnabled = false;
					EyeNode->Node.AlphaBoolBlend.BlendInTime = 0.12f;
					EyeNode->Node.AlphaBoolBlend.BlendOutTime = 0.18f;
					Creator.Finalize();
					const bool bPoseLinked = Schema->TryCreateConnection(ChainOut, FindPosePin(EyeNode, EGPD_Input));
					ChainOut = FindPosePin(EyeNode, EGPD_Output);
					FProperty* Prop = UAshboundAnimInstance::StaticClass()->FindPropertyByName(FName(EyeCfg.Value));
					UBlueprintVariableNodeSpawner* Spawner = Prop ? UBlueprintVariableNodeSpawner::CreateFromMemberOrParam(
						UK2Node_VariableGet::StaticClass(), Prop, nullptr, UAshboundAnimInstance::StaticClass()) : nullptr;
					UK2Node_VariableGet* Getter = Spawner ? Cast<UK2Node_VariableGet>(Spawner->Invoke(AnimGraph, IBlueprintNodeBinder::FBindingSet(), FVector2D(EyeNode->NodePosX, EyeNode->NodePosY + 180))) : nullptr;
					UEdGraphPin* AlphaPin = EyeNode->FindPin(TEXT("bAlphaBoolEnabled"));
					FProperty* EnableProp = UAshboundAnimInstance::StaticClass()->FindPropertyByName(TEXT("bEnableFaceAnim"));
					UBlueprintVariableNodeSpawner* EnableSpawner = EnableProp ? UBlueprintVariableNodeSpawner::CreateFromMemberOrParam(
						UK2Node_VariableGet::StaticClass(), EnableProp, nullptr, UAshboundAnimInstance::StaticClass()) : nullptr;
					UK2Node_VariableGet* EnableGetter = EnableSpawner ? Cast<UK2Node_VariableGet>(EnableSpawner->Invoke(AnimGraph, IBlueprintNodeBinder::FBindingSet(), FVector2D(EyeNode->NodePosX, EyeNode->NodePosY + 250))) : nullptr;
					const bool bValueLinked = Getter && Schema->TryCreateConnection(Getter->GetValuePin(), EyeNode->FindPin(TEXT("Rotation")));
					const bool bAlphaLinked = EnableGetter && AlphaPin && Schema->TryCreateConnection(EnableGetter->GetValuePin(), AlphaPin);
					bEyeRepairOk &= bPoseLinked && bValueLinked && bAlphaLinked;
					++EyeNodeIndex;
				}
				bEyeRepairOk &= ChainOut && Schema->TryCreateConnection(ChainOut, C2LIn);
				if (!bEyeRepairOk)
				{
					UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] Failed to repair eye nodes on %s."), Label);
					return false;
				}
				FBlueprintEditorUtils::MarkBlueprintAsModified(ABP);
				FKismetEditorUtilities::CompileBlueprint(ABP);
				const bool bSaved = ABP->Status != BS_Error && SavePkg(ABP);
				UE_LOG(LogTemp, Display, TEXT("[Upgrade][FACE] Repaired eye control in %s (compiled/saved=%d)."), Label, bSaved ? 1 : 0);
				return bSaved;
			}
		}

		// Transactional splice point: prefer right before an existing ComponentToLocalSpace (ABP_Greystone),
		// otherwise wrap right before Inertialization or Root with fresh L2C/C2L nodes (ABP_Kwang).
		bool bNeedsSpaceWrap = true;
		UEdGraphPin* TargetInPin = nullptr;
		UEdGraphNode* AnchorNode = nullptr;
		for (UEdGraphNode* N : AnimGraph->Nodes)
		{
			if (UAnimGraphNode_ComponentToLocalSpace* ExistingC2L = Cast<UAnimGraphNode_ComponentToLocalSpace>(N))
			{
				if (UEdGraphPin* C2LIn = FindPosePin(ExistingC2L, EGPD_Input); C2LIn && C2LIn->LinkedTo.Num() > 0)
				{
					TargetInPin = C2LIn;
					AnchorNode = ExistingC2L;
					bNeedsSpaceWrap = false;
					break;
				}
			}
		}
		if (!TargetInPin)
		{
			UAnimGraphNode_Root* RootNode = FBlueprintEditorUtils::GetAnimGraphRoot(AnimGraph);
			if (!RootNode) return false;
			UEdGraphPin* RootIn = FindPosePin(RootNode, EGPD_Input);
			if (!RootIn || RootIn->LinkedTo.Num() == 0) return false;
			TargetInPin = RootIn;
			AnchorNode = RootNode;
			if (UAnimGraphNode_Inertialization* Inert = Cast<UAnimGraphNode_Inertialization>(RootIn->LinkedTo[0]->GetOwningNode()))
			{
				if (UEdGraphPin* InertIn = FindPosePin(Inert, EGPD_Input); InertIn && InertIn->LinkedTo.Num() > 0)
				{
					TargetInPin = InertIn;
					AnchorNode = Inert;
				}
			}
		}
		UEdGraphPin* UpstreamOut = TargetInPin->LinkedTo[0];
		const UEdGraphSchema* Schema = AnimGraph->GetSchema();
		if (!UpstreamOut || !Schema)
		{
			return false;
		}
		// Pre-validate all required UAshboundAnimInstance properties (names + types) and target skeleton bones before breaking ANY link!
		for (FName PN : { FName(TEXT("bEnableFaceAnim")), FName(TEXT("FaceJawRot")), FName(TEXT("FaceLipLowerLoc")),
			FName(TEXT("FaceLipCornerLLoc")), FName(TEXT("FaceLipCornerRLoc")),
			FName(TEXT("FaceBrowLLoc")), FName(TEXT("FaceBrowRLoc")),
			FName(TEXT("FaceBlinkRot")), FName(TEXT("FaceHeadRot")), FName(TEXT("FaceEyeLRot")), FName(TEXT("FaceEyeRRot")) })
		{
			if (!UAshboundAnimInstance::StaticClass()->FindPropertyByName(PN))
			{
				UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] Missing property %s on UAshboundAnimInstance! Aborting splice."), *PN.ToString());
				return false;
			}
		}
		if (USkeleton* Skel = ABP->TargetSkeleton)
		{
			const FReferenceSkeleton& RefSkel = Skel->GetReferenceSkeleton();
			for (const TCHAR* ReqBone : { TEXT("C_jaw"), TEXT("C_lip_lower_mid"), TEXT("L_lip_corner"), TEXT("R_lip_corner"),
				TEXT("L_brow_mid"), TEXT("R_brow_mid"), TEXT("L_eye_lid_upper_mid"), TEXT("R_eye_lid_upper_mid"), TEXT("L_eye"), TEXT("R_eye"), TEXT("head") })
			{
				if (RefSkel.FindBoneIndex(ReqBone) == INDEX_NONE)
				{
					UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] %s missing bone '%s'! Aborting splice."), Label, ReqBone);
					return false;
				}
			}
		}

		TArray<UEdGraphNode*> CreatedNodes;
		bool bSpliceOk = true;
		auto SpawnVar = [&](FName VarName, int32 X, int32 Y) -> UEdGraphPin*
		{
			FProperty* Prop = UAshboundAnimInstance::StaticClass()->FindPropertyByName(VarName);
			if (!Prop) return nullptr;
			UBlueprintVariableNodeSpawner* Spawner = UBlueprintVariableNodeSpawner::CreateFromMemberOrParam(
				UK2Node_VariableGet::StaticClass(), Prop, nullptr, UAshboundAnimInstance::StaticClass());
			if (!Spawner) return nullptr;
			UEdGraphNode* N = Spawner->Invoke(AnimGraph, IBlueprintNodeBinder::FBindingSet(), FVector2D(X, Y));
			if (N) { CreatedNodes.Add(N); }
			if (UK2Node_VariableGet* G = Cast<UK2Node_VariableGet>(N)) return G->GetValuePin();
			return nullptr;
		};
		auto FindBoolAlphaPin = [](UEdGraphNode* Node) -> UEdGraphPin*
		{
			if (!Node) return nullptr;
			if (UEdGraphPin* P = Node->FindPin(TEXT("bAlphaBoolEnabled"))) return P;
			if (UEdGraphPin* P = Node->FindPin(TEXT("AlphaBoolEnabled"))) return P;
			return Node->FindPin(TEXT("Alpha"));
		};

		const int32 BaseX = AnchorNode->NodePosX + 20;
		const int32 BaseY = AnchorNode->NodePosY + 340;
		int32 CurX = BaseX;

		TargetInPin->BreakAllPinLinks();
		UEdGraphPin* ChainOut = UpstreamOut;

		auto AppendPose = [&](UEdGraphNode* Node, const TCHAR* LinkName) -> bool
		{
			if (Node) { CreatedNodes.Add(Node); }
			UEdGraphPin* InPin = FindPosePin(Node, EGPD_Input);
			UEdGraphPin* OutPin = FindPosePin(Node, EGPD_Output);
			const bool bOk = (ChainOut && InPin && OutPin && Schema->TryCreateConnection(ChainOut, InPin));
			if (!bOk)
			{
				UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] %s failed link %s!"), Label, LinkName);
				bSpliceOk = false;
				return false;
			}
			ChainOut = OutPin;
			return true;
		};

		if (bNeedsSpaceWrap)
		{
			FGraphNodeCreator<UAnimGraphNode_LocalToComponentSpace> L2CCreator(*AnimGraph);
			UAnimGraphNode_LocalToComponentSpace* L2C = L2CCreator.CreateNode();
			L2C->NodePosX = CurX; L2C->NodePosY = BaseY;
			L2CCreator.Finalize();
			AppendPose(L2C, TEXT("L2C"));
			CurX += 180;
		}

		struct FFaceBoneCfg
		{
			const TCHAR* Bone;
			FName PropName;
			bool bIsTranslation;
			EBoneControlSpace Space;
		};
		const FFaceBoneCfg Bones[] = {
			{ TEXT("head"),                TEXT("FaceHeadRot"),       false, EBoneControlSpace::BCS_ComponentSpace },
			{ TEXT("L_eye"),               TEXT("FaceEyeLRot"),       false, EBoneControlSpace::BCS_BoneSpace },
			{ TEXT("R_eye"),               TEXT("FaceEyeRRot"),       false, EBoneControlSpace::BCS_BoneSpace },
			{ TEXT("C_jaw"),               TEXT("FaceJawRot"),        false, EBoneControlSpace::BCS_BoneSpace },
			{ TEXT("C_lip_lower_mid"),     TEXT("FaceLipLowerLoc"),   true,  EBoneControlSpace::BCS_BoneSpace },
			{ TEXT("L_lip_corner"),        TEXT("FaceLipCornerLLoc"), true,  EBoneControlSpace::BCS_BoneSpace },
			{ TEXT("R_lip_corner"),        TEXT("FaceLipCornerRLoc"), true,  EBoneControlSpace::BCS_BoneSpace },
			{ TEXT("L_brow_mid"),          TEXT("FaceBrowLLoc"),       true, EBoneControlSpace::BCS_BoneSpace },
			{ TEXT("R_brow_mid"),          TEXT("FaceBrowRLoc"),       true, EBoneControlSpace::BCS_BoneSpace },
			{ TEXT("L_eye_lid_upper_mid"), TEXT("FaceBlinkRot"),      false, EBoneControlSpace::BCS_BoneSpace },
			{ TEXT("R_eye_lid_upper_mid"), TEXT("FaceBlinkRot"),      false, EBoneControlSpace::BCS_BoneSpace },
		};

		UEdGraphPin* SharedEnablePin = SpawnVar(TEXT("bEnableFaceAnim"), BaseX - 60, BaseY + 250);
		if (!SharedEnablePin)
		{
			bSpliceOk = false;
		}
		for (int32 i = 0; i < UE_ARRAY_COUNT(Bones); ++i)
		{
			const FFaceBoneCfg& C = Bones[i];
			FGraphNodeCreator<UAnimGraphNode_ModifyBone> Creator(*AnimGraph);
			UAnimGraphNode_ModifyBone* MB = Creator.CreateNode();
			MB->NodePosX = CurX; MB->NodePosY = BaseY;
			if (i == 0)
			{
				MB->NodeComment = TEXT("ASHBOUND_FACE_V1");
			}
			MB->Node.BoneToModify = FBoneReference(C.Bone);
			MB->Node.ScaleMode = EBoneModificationMode::BMM_Ignore;
			if (C.bIsTranslation)
			{
				MB->Node.TranslationMode = EBoneModificationMode::BMM_Additive;
				MB->Node.TranslationSpace = C.Space;
				MB->Node.RotationMode = EBoneModificationMode::BMM_Ignore;
			}
			else
			{
				MB->Node.TranslationMode = EBoneModificationMode::BMM_Ignore;
				// Closed-form ReplaceExisting on 'head' cancels idle wandering and prevents 1-frame look-at oscillation!
				MB->Node.RotationMode = (FCString::Strcmp(C.Bone, TEXT("head")) == 0)
					? EBoneModificationMode::BMM_Replace
					: EBoneModificationMode::BMM_Additive;
				MB->Node.RotationSpace = C.Space;
			}
			MB->Node.AlphaInputType = EAnimAlphaInputType::Bool;
			MB->Node.bAlphaBoolEnabled = false;
			MB->Node.AlphaBoolBlend.BlendInTime = 0.08f;
			MB->Node.AlphaBoolBlend.BlendOutTime = 0.14f;
			Creator.Finalize();

			AppendPose(MB, C.Bone);
			UEdGraphPin* ValPin = SpawnVar(C.PropName, CurX, BaseY + 170);
			UEdGraphPin* DstPin = MB->FindPin(C.bIsTranslation ? TEXT("Translation") : TEXT("Rotation"));
			if (!ValPin || !DstPin || !Schema->TryCreateConnection(ValPin, DstPin))
			{
				UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] %s failed var link %s -> %s"), Label, *C.PropName.ToString(), C.Bone);
				bSpliceOk = false;
			}
			if (UEdGraphPin* AlphaPin = FindBoolAlphaPin(MB); !SharedEnablePin || !AlphaPin || !Schema->TryCreateConnection(SharedEnablePin, AlphaPin))
			{
				UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] %s failed enable link on %s"), Label, C.Bone);
				bSpliceOk = false;
			}
			CurX += 240;
		}

		if (bNeedsSpaceWrap)
		{
			FGraphNodeCreator<UAnimGraphNode_ComponentToLocalSpace> C2LCreator(*AnimGraph);
			UAnimGraphNode_ComponentToLocalSpace* C2L = C2LCreator.CreateNode();
			C2L->NodePosX = CurX; C2L->NodePosY = BaseY;
			C2LCreator.Finalize();
			AppendPose(C2L, TEXT("C2L"));
		}

		const bool bFinalOk = bSpliceOk && ChainOut && Schema->TryCreateConnection(ChainOut, TargetInPin);
		if (!bFinalOk)
		{
			UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] %s failed splice — rolling back all inserted nodes!"), Label);
			TargetInPin->BreakAllPinLinks();
			for (UEdGraphNode* N : CreatedNodes)
			{
				if (N) { AnimGraph->RemoveNode(N); }
			}
			Schema->TryCreateConnection(UpstreamOut, TargetInPin);
			return false;
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(ABP);
		FKismetEditorUtilities::CompileBlueprint(ABP);
		const bool bCompiledOk = (ABP->Status != BS_Error);
		const bool bSavedOk = bCompiledOk && SavePkg(ABP);
		if (!bCompiledOk || !bSavedOk)
		{
			UE_LOG(LogTemp, Error, TEXT("[Upgrade][FACE] %s compile/save failed (compiled=%d saved=%d)"), Label, bCompiledOk ? 1 : 0, bSavedOk ? 1 : 0);
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[Upgrade][FACE] Wired 9 facial lip-sync/blink/brow/head ModifyBone nodes into %s!"), Label);
		return true;
	}

	void UpgradeDirectionalDodges()
	{
		UIKRetargeter* Rtg = LoadObject<UIKRetargeter>(nullptr, TEXT("/Game/Ashbound/Mixamo/RTG_UEFN_ToGreystone.RTG_UEFN_ToGreystone"));
		USkeletalMesh* SrcMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin.SKM_UEFN_Mannequin"));
		USkeletalMesh* DstMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone.Greystone"));
		if (!Rtg || !SrcMesh || !DstMesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Upgrade] Skipping dodge retarget (missing RTG=%d Src=%d Dst=%d)"), !!Rtg, !!SrcMesh, !!DstMesh);
			return;
		}
		TArray<FAssetData> AnimsToRetarget;
		const TCHAR* ClipPaths[] = {
			TEXT("/Game/Characters/UEFN_Mannequin/Animations/Avoidance/M_Neutral_avoid_idle_move_1_0m_B_Lfoot.M_Neutral_avoid_idle_move_1_0m_B_Lfoot"),
			TEXT("/Game/Characters/UEFN_Mannequin/Animations/Avoidance/M_Neutral_avoid_idle_move_1_0m_LL_Lfoot.M_Neutral_avoid_idle_move_1_0m_LL_Lfoot"),
			TEXT("/Game/Characters/UEFN_Mannequin/Animations/Avoidance/M_Neutral_avoid_idle_move_1_0m_RR_Rfoot.M_Neutral_avoid_idle_move_1_0m_RR_Rfoot")
		};
		for (const TCHAR* P : ClipPaths)
		{
			if (UObject* Obj = LoadObject<UObject>(nullptr, P))
			{
				AnimsToRetarget.Add(FAssetData(Obj));
			}
		}
		if (AnimsToRetarget.Num() == 0) return;

		FIKRetargetBatchOperationInputs Inputs;
		Inputs.SourceMesh = SrcMesh;
		Inputs.TargetMesh = DstMesh;
		Inputs.IKRetargetAsset = Rtg;
		Inputs.AssetsToRetarget = AnimsToRetarget;
		Inputs.TargetPath = TEXT("/Game/Ashbound/Animations/Greystone");
		Inputs.Prefix = TEXT("GS_");
		Inputs.bOverwriteExistingFiles = true;
		Inputs.bIncludeReferencedAssets = false;
		const TArray<FIKRetargetBatchAssetResult> Results = UIKRetargetBatchOperation::RunBatchRetargetWithResults(Inputs);
		UE_LOG(LogTemp, Display, TEXT("[Upgrade] Retargeted %d UEFN directional dodge clips"), Results.Num());
		auto FindRetargetedDodge = [&](const TCHAR* Substr) -> UAnimSequence*
		{
			for (const FIKRetargetBatchAssetResult& R : Results)
			{
				if (R.Status == EIKRetargetBatchAssetStatus::Retargeted)
				{
					if (UAnimSequence* Seq = Cast<UAnimSequence>(R.RetargetedAsset.GetAsset()))
					{
						if (Seq->GetName().Contains(Substr))
						{
							return Seq;
						}
					}
				}
			}
			return nullptr;
		};

		auto WireDodgeMontage = [](const TCHAR* MontagePath, UAnimSequence* Seq, float Rate)
		{
			UAnimMontage* M = LoadObject<UAnimMontage>(nullptr, MontagePath);
			if (!M || !Seq)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Upgrade] Missing dodge montage/seq (%s / %s)"), MontagePath, *GetNameSafe(Seq));
				return;
			}
			Seq->bEnableRootMotion = false;
			Seq->bForceRootLock = true;
			SavePkg(Seq);
			if (M->SlotAnimTracks.Num() > 0 && M->SlotAnimTracks[0].AnimTrack.AnimSegments.Num() > 0)
			{
				FAnimSegment& Seg = M->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
				Seg.SetAnimReference(Seq);
				Seg.AnimPlayRate = Rate;
				Seg.AnimStartTime = 0.0f;
				Seg.AnimEndTime = Seq->GetPlayLength();
				M->MarkPackageDirty();
				M->PostEditChange();
				SavePkg(M);
				UE_LOG(LogTemp, Display, TEXT("[Upgrade] Wired %s -> %s (rate=%.2f)"), MontagePath, *Seq->GetPathName(), Rate);
			}
		};
		WireDodgeMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_Dodge_Back.AM_GS_Dodge_Back"), FindRetargetedDodge(TEXT("_B_Lfoot")), 1.25f);
		WireDodgeMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_Dodge_Left.AM_GS_Dodge_Left"), FindRetargetedDodge(TEXT("_LL_Lfoot")), 1.25f);
		WireDodgeMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_Dodge_Right.AM_GS_Dodge_Right"), FindRetargetedDodge(TEXT("_RR_Rfoot")), 1.25f);
	}
}

UAshboundUpgradeCommandlet::UAshboundUpgradeCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UAshboundUpgradeCommandlet::Main(const FString& Params)
{
	UE_LOG(LogTemp, Display, TEXT("=== ASHBOUND UPGRADE COMMANDLET START ==="));
	if (Params.Contains(TEXT("MapAudit"), ESearchCase::IgnoreCase))
	{
		const FString MapAsset = TEXT("/Game/Ashbound/Maps/L_AshboundArena");
		UPackage* MapPackage = LoadPackage(nullptr, *MapAsset, LOAD_None);
		UWorld* MapWorld = MapPackage ? UWorld::FindWorldInPackage(MapPackage) : nullptr;
		if (!MapWorld)
		{
			UE_LOG(LogTemp, Error, TEXT("[MapAudit] Could not load %s"), *MapAsset);
			return 1;
		}
		int32 ActorCount = 0;
		for (TActorIterator<AActor> It(MapWorld); It; ++It)
		{
			const AActor* Actor = *It;
			if (!Actor) { continue; }
			const FVector P = Actor->GetActorLocation();
			UE_LOG(LogTemp, Display, TEXT("[MapAudit] %s | %s | X=%.1f Y=%.1f Z=%.1f | RotYaw=%.1f"),
				*Actor->GetName(), *Actor->GetClass()->GetPathName(), P.X, P.Y, P.Z, Actor->GetActorRotation().Yaw);
			++ActorCount;
		}
		UE_LOG(LogTemp, Display, TEXT("[MapAudit] Total actors: %d"), ActorCount);
		return 0;
	}
	if (Params.Contains(TEXT("FootIKOnly"), ESearchCase::IgnoreCase))
	{
		return UpgradeGreystoneAnimGraph() ? 0 : 1;
	}
	if (Params.Contains(TEXT("FaceOnly"), ESearchCase::IgnoreCase))
	{
		const bool bGreystone = UpgradeFacialAnimGraph(TEXT("/Game/Ashbound/Animations/Greystone/ABP_Greystone.ABP_Greystone"), TEXT("ABP_Greystone"));
		const bool bKwang = UpgradeFacialAnimGraph(TEXT("/Game/Ashbound/Animations/Kwang/ABP_Kwang.ABP_Kwang"), TEXT("ABP_Kwang"));
		return (bGreystone && bKwang) ? 0 : 1;
	}

	// 1. Dedicated weapon_base & weapon_tip sockets directly on War Hammer & Battle Axe meshes!
	EnsureStaticMeshSocket(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundWarHammer.SM_AshboundWarHammer")), TEXT("weapon_base"), FVector(0.0f, 0.0f, 10.0f));
	EnsureStaticMeshSocket(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundWarHammer.SM_AshboundWarHammer")), TEXT("weapon_tip"), FVector(0.0f, 0.0f, 104.0f));
	EnsureStaticMeshSocket(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundBattleAxe.SM_AshboundBattleAxe")), TEXT("weapon_base"), FVector(0.0f, -2.0f, 10.0f));
	EnsureStaticMeshSocket(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundBattleAxe.SM_AshboundBattleAxe")), TEXT("weapon_tip"), FVector(0.0f, -8.0f, 100.0f));
	UE_LOG(LogTemp, Display, TEXT("[Upgrade] Added weapon_base / weapon_tip sockets on Hammer & Axe."));

	// 2. Wire real TwoBoneIK + spine_02 breathing directly into ABP_Greystone AnimGraph!
	UpgradeGreystoneAnimGraph();

	// 2b. Wire 9 facial lip-sync / blink / brow / head-nod ModifyBone nodes into BOTH Greystone & Kwang!
	UpgradeFacialAnimGraph(TEXT("/Game/Ashbound/Animations/Greystone/ABP_Greystone.ABP_Greystone"), TEXT("ABP_Greystone"));
	UpgradeFacialAnimGraph(TEXT("/Game/Ashbound/Animations/Kwang/ABP_Kwang.ABP_Kwang"), TEXT("ABP_Kwang"));

	// 2c. Import all 12 mastered real human-acted Paragon dialogue WAVs!
	const TCHAR* DialogueIds[] = {
		TEXT("DLG_Act1_01_Warden_Honor"),
		TEXT("DLG_Act1_02_Kael_BoldWords"),
		TEXT("DLG_Act1_03_Warden_Mercy"),
		TEXT("DLG_Act1_04_Kael_NoBack"),
		TEXT("DLG_Act2_01_Kael_Committed"),
		TEXT("DLG_Act2_02_Sev_ThenCome"),
		TEXT("DLG_Act3_01_Sev_AllTake"),
		TEXT("DLG_Act3_02_Kael_NoBoast"),
		TEXT("DLG_Act3_03_Sev_Oblivion"),
		TEXT("DLG_Act3_04_Kael_Stand"),
		TEXT("DLG_P2_Sev_DoNotDie"),
		TEXT("DLG_Death_Sev_ForNow")
	};
	int32 ImportedDlg = 0;
	for (const TCHAR* DId : DialogueIds)
	{
		const FString DPath = FString::Printf(TEXT("C:/Dev/Ashbound_Sources/audio/dialogue_mastered/%s.wav"), DId);
		if (USoundWave* W = ImportWav(DPath, TEXT("/Game/Ashbound/Audio/Dialogue"), DId, /*bForceReimport=*/true))
		{
			W->bLooping = false;
			W->Volume = 1.0f;
			W->MarkPackageDirty();
			SavePkg(W);
			++ImportedDlg;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[Upgrade][DLG] Imported %d/%d mastered human-acted dialogue WAVs."), ImportedDlg, static_cast<int32>(UE_ARRAY_COUNT(DialogueIds)));

	// 3. Retarget authentic UEFN directional dodges -> AM_GS_Dodge_Back/Left/Right!
	UpgradeDirectionalDodges();

	// 4. Spatial 3D Audio Attenuations + 75 real multi-take mastered v4 WAVs + 22 randomized USoundCues!
	USoundAttenuation* CombatAttn = CreateOrUpdateAttenuation(TEXT("SA_AshboundCombat"), 260.0f, 3200.0f);
	USoundAttenuation* StepAttn = CreateOrUpdateAttenuation(TEXT("SA_AshboundFootstep"), 150.0f, 1400.0f);

	USoundCue* SC_SwordWhoosh = CreateOrUpdateSoundCue(TEXT("SC_SwordWhoosh"), ImportWavSeries(TEXT("SFX_SwordWhoosh"), 5), 0.95f, 1.05f, 0.92f, 1.05f);
	USoundCue* SC_AxeWhoosh = CreateOrUpdateSoundCue(TEXT("SC_AxeWhoosh"), ImportWavSeries(TEXT("SFX_AxeWhoosh"), 4), 0.95f, 1.04f, 0.92f, 1.05f);
	USoundCue* SC_HammerWhoosh = CreateOrUpdateSoundCue(TEXT("SC_HammerWhoosh"), ImportWavSeries(TEXT("SFX_HammerWhoosh"), 4), 0.95f, 1.03f, 0.94f, 1.06f);
	USoundCue* SC_DeflectClang = CreateOrUpdateSoundCue(TEXT("SC_DeflectClang"), ImportWavSeries(TEXT("SFX_DeflectClang"), 5), 0.96f, 1.04f, 0.94f, 1.05f);
	USoundCue* SC_BlockThud = CreateOrUpdateSoundCue(TEXT("SC_BlockThud"), ImportWavSeries(TEXT("SFX_BlockThud"), 4), 0.95f, 1.05f, 0.92f, 1.05f);
	USoundCue* SC_FleshSlash = CreateOrUpdateSoundCue(TEXT("SC_FleshSlash"), ImportWavSeries(TEXT("SFX_FleshSlash"), 4), 0.95f, 1.05f, 0.93f, 1.05f);
	USoundCue* SC_HammerImpact = CreateOrUpdateSoundCue(TEXT("SC_HammerImpact"), ImportWavSeries(TEXT("SFX_HammerImpact"), 4), 0.95f, 1.03f, 0.94f, 1.06f);
	USoundCue* SC_WallClank = CreateOrUpdateSoundCue(TEXT("SC_WallClank"), ImportWavSeries(TEXT("SFX_WallClank"), 4), 0.95f, 1.05f, 0.92f, 1.04f);
	USoundCue* SC_Deathblow = CreateOrUpdateSoundCue(TEXT("SC_Deathblow"), ImportWavSeries(TEXT("SFX_Deathblow"), 2), 0.98f, 1.02f, 0.98f, 1.04f);
	USoundCue* SC_MikiriStomp = CreateOrUpdateSoundCue(TEXT("SC_MikiriStomp"), ImportWavSeries(TEXT("SFX_MikiriStomp"), 3), 0.96f, 1.04f, 0.94f, 1.04f);
	USoundCue* SC_PerilousAlert = CreateOrUpdateSoundCue(TEXT("SC_PerilousAlert"), ImportWavSeries(TEXT("SFX_PerilousAlert"), 2), 0.98f, 1.02f, 0.96f, 1.04f);
	USoundCue* SC_BossFeintGlint = CreateOrUpdateSoundCue(TEXT("SC_BossFeintGlint"), ImportWavSeries(TEXT("SFX_BossFeintGlint"), 2), 0.97f, 1.04f, 0.92f, 1.04f);
	USoundCue* SC_PoiseBreak = CreateOrUpdateSoundCue(TEXT("SC_PoiseBreak"), ImportWavSeries(TEXT("SFX_PoiseBreak"), 2), 0.97f, 1.03f, 0.96f, 1.04f);
	USoundCue* SC_RollCloth = CreateOrUpdateSoundCue(TEXT("SC_RollCloth"), ImportWavSeries(TEXT("SFX_RollCloth"), 4), 0.95f, 1.05f, 0.90f, 1.04f);
	USoundCue* SC_StepStone = CreateOrUpdateSoundCue(TEXT("SC_Step_Stone"), ImportWavSeries(TEXT("SFX_Step_Stone"), 6), 0.94f, 1.06f, 0.88f, 1.06f);
	USoundCue* SC_StepDirt = CreateOrUpdateSoundCue(TEXT("SC_Step_Dirt"), ImportWavSeries(TEXT("SFX_Step_Dirt"), 6), 0.94f, 1.06f, 0.88f, 1.06f);
	USoundCue* SC_StepWood = CreateOrUpdateSoundCue(TEXT("SC_Step_Wood"), ImportWavSeries(TEXT("SFX_Step_Wood"), 3), 0.95f, 1.05f, 0.90f, 1.05f);
	USoundCue* SC_StepFol = CreateOrUpdateSoundCue(TEXT("SC_Step_Foliage"), ImportWavSeries(TEXT("SFX_Step_Foliage"), 2), 0.94f, 1.06f, 0.88f, 1.05f);
	USoundCue* SC_UIOpen = CreateOrUpdateSoundCue(TEXT("SC_UIOpen"), ImportWavSeries(TEXT("SFX_UIOpen"), 2), 0.98f, 1.02f, 0.95f, 1.03f);
	USoundCue* SC_UIEquip = CreateOrUpdateSoundCue(TEXT("SC_UIEquip"), ImportWavSeries(TEXT("SFX_UIEquip"), 3), 0.97f, 1.03f, 0.94f, 1.04f);
	USoundCue* SC_UIEquipHammer = CreateOrUpdateSoundCue(TEXT("SC_UIEquipHammer"), ImportWavSeries(TEXT("SFX_UIEquipHammer"), 2), 0.97f, 1.03f, 0.94f, 1.04f);
	USoundCue* SC_LevelUp = CreateOrUpdateSoundCue(TEXT("SC_LevelUp"), ImportWavSeries(TEXT("SFX_LevelUp"), 1), 0.99f, 1.01f, 1.0f, 1.0f);
	USoundCue* SC_BossDeath = CreateOrUpdateSoundCue(TEXT("SC_BossDeath"), ImportWavSeries(TEXT("SFX_BossDeath"), 1), 0.99f, 1.01f, 1.0f, 1.0f);

	// Real Epic Games Paragon studio vocal SoundCues (multi-take variation already authored by Epic!).
	USoundBase* GS_Swing = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonGreystone/Audio/Cues/Greystone_Effort_Swing.Greystone_Effort_Swing"));
	USoundBase* GS_Pain = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonGreystone/Audio/Cues/Greystone_Effort_Pain.Greystone_Effort_Pain"));
	USoundBase* GS_Death = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonGreystone/Audio/Cues/Greystone_Effort_Death.Greystone_Effort_Death"));
	USoundBase* KW_Swing = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundCues/Kwang_Effort_Swing.Kwang_Effort_Swing"));
	USoundBase* KW_Pain = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundCues/Kwang_Effort_Pain.Kwang_Effort_Pain"));
	USoundBase* KW_Death = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundCues/Kwang_Effort_Death.Kwang_Effort_Death"));
	USoundBase* SV_Swing = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundCues/Sevarog_Effort_Swing.Sevarog_Effort_Swing"));
	USoundBase* SV_Pain = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundCues/Sevarog_Effort_Pain.Sevarog_Effort_Pain"));
	USoundBase* SV_PainHeavy = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundCues/Sevarog_Effort_PainHeavy.Sevarog_Effort_PainHeavy"));
	USoundBase* SV_Roar = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundCues/Sevarog_Effort_Ability_Ultimate.Sevarog_Effort_Ability_Ultimate"));
	USoundBase* SV_Death = LoadObject<USoundBase>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundCues/Sevarog_Effort_Death.Sevarog_Effort_Death"));
	UE_LOG(LogTemp, Display, TEXT("[Upgrade] Paragon cues loaded: GS=%d/%d/%d KW=%d/%d/%d SV=%d/%d/%d/%d/%d"),
		!!GS_Swing, !!GS_Pain, !!GS_Death, !!KW_Swing, !!KW_Pain, !!KW_Death, !!SV_Swing, !!SV_Pain, !!SV_PainHeavy, !!SV_Roar, !!SV_Death);

	// 5. Rebuild pure native Niagara VFX with FIXED float2 UV radial additive unlit materials (ZERO black particles / ZERO white snow-droplet blowout!).
	UNiagaraSystem* NSSwordTrail = BuildCleanNiagara(TEXT("NS_SwordTrail"), TEXT("/Game/Ashbound/VFX/NS_BlockSpark.NS_BlockSpark"), TEXT("M_VFX_SwordTrail"), FLinearColor(1.05f, 1.15f, 1.38f), 3.0f, true);
	UNiagaraSystem* NSHammerTrail = BuildCleanNiagara(TEXT("NS_HammerTrail"), TEXT("/Game/Ashbound/VFX/NS_BlockSpark.NS_BlockSpark"), TEXT("M_VFX_HammerTrail"), FLinearColor(1.55f, 0.62f, 0.08f), 2.8f, true);
	UNiagaraSystem* NSHammerSlam = BuildCleanNiagara(TEXT("NS_HammerSlam"), TEXT("/Game/Ashbound/VFX/NS_Firecracker.NS_Firecracker"), TEXT("M_VFX_HammerSlam"), FLinearColor(1.85f, 0.58f, 0.06f), 2.6f, true);
	UNiagaraSystem* NSBossAura = BuildCleanNiagara(TEXT("NS_BossPhase2Aura"), TEXT("/Game/Ashbound/VFX/NS_FlameVent.NS_FlameVent"), TEXT("M_VFX_BossPhase2Aura"), FLinearColor(0.18f, 1.15f, 0.58f), 2.4f, true);
	UNiagaraSystem* NSAshEmbers = BuildCleanNiagara(TEXT("NS_AshEmbers"), TEXT("/Game/Ashbound/VFX/NS_FlameVent.NS_FlameVent"), TEXT("M_VFX_AshEmbers"), FLinearColor(1.90f, 0.52f, 0.06f), 2.8f, true);
	UNiagaraSystem* NSDodgeDust = BuildCleanNiagara(TEXT("NS_DodgeDust"), TEXT("/Game/Ashbound/VFX/NS_BlockSpark.NS_BlockSpark"), TEXT("M_VFX_DodgeDust"), FLinearColor(0.46f, 0.42f, 0.36f), 2.2f, true);
	UNiagaraSystem* NSWallClank = BuildCleanNiagara(TEXT("NS_WallClank"), TEXT("/Game/Ashbound/VFX/NS_DeflectSpark.NS_DeflectSpark"), TEXT("M_VFX_WallClank"), FLinearColor(1.85f, 0.72f, 0.12f), 3.2f, true);
	UNiagaraSystem* NSAmbientAsh = BuildCleanNiagara(TEXT("NS_AmbientAsh"), TEXT("/Game/Ashbound/VFX/NS_BlockSpark.NS_BlockSpark"), TEXT("M_VFX_AmbientAsh"), FLinearColor(0.32f, 0.18f, 0.08f), 3.0f, true);
	// Warm saturated spark colors on base systems so ACES tonemapper keeps hot steel gold/amber instead of clipping to white snow dots!
	CreateRadialNiagaraMat(TEXT("M_VFX_GoldSpark"), FLinearColor(1.95f, 0.68f, 0.08f), 3.0f);
	CreateRadialNiagaraMat(TEXT("M_VFX_SilverBlock"), FLinearColor(1.25f, 0.88f, 0.42f), 3.0f);
	CreateRadialNiagaraMat(TEXT("M_VFX_BloodCrimson"), FLinearColor(1.45f, 0.10f, 0.04f), 2.8f);
	CreateRadialNiagaraMat(TEXT("M_VFX_FlameFire"), FLinearColor(2.00f, 0.55f, 0.06f), 2.6f);
	CreateRadialNiagaraMat(TEXT("M_VFX_Firecracker"), FLinearColor(1.85f, 0.74f, 0.12f), 2.8f);
	CreateRadialNiagaraMat(TEXT("M_VFX_PerilousRed"), FLinearColor(2.10f, 0.08f, 0.04f), 2.8f);
	UNiagaraSystem* NSDeathblow = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Ashbound/VFX/NS_FleshHit.NS_FleshHit"));

	// Audit base VFX systems too so we verify ZERO broken materials exist anywhere!
	for (const TCHAR* BaseMatName : { TEXT("M_VFX_GoldSpark"), TEXT("M_VFX_SilverBlock"), TEXT("M_VFX_BloodCrimson"), TEXT("M_VFX_FlameFire"), TEXT("M_VFX_Firecracker"), TEXT("M_VFX_PerilousRed") })
	{
		const FString MP = FString::Printf(TEXT("/Game/Ashbound/Materials/%s.%s"), BaseMatName, BaseMatName);
		LogMaterialCompileStatus(LoadObject<UMaterial>(nullptr, *MP));
	}
	for (const TCHAR* BaseNS : { TEXT("NS_BlockSpark"), TEXT("NS_DeflectSpark"), TEXT("NS_FleshHit"), TEXT("NS_FlameVent"), TEXT("NS_Firecracker"), TEXT("NS_ParryGlint"), TEXT("NS_PerilousGlint") })
	{
		const FString NP = FString::Printf(TEXT("/Game/Ashbound/VFX/%s.%s"), BaseNS, BaseNS);
		AuditNiagaraSystem(LoadObject<UNiagaraSystem>(nullptr, *NP));
	}

	// 6. Wire all Feedback DataAssets!
	const TCHAR* DAPaths[] = {
		TEXT("/Game/Ashbound/Data/DA_CombatFeedback.DA_CombatFeedback"),
		TEXT("/Game/Ashbound/Data/DA_GreystoneFeedback.DA_GreystoneFeedback"),
		TEXT("/Game/Ashbound/Data/DA_KwangFeedback.DA_KwangFeedback"),
		TEXT("/Game/Ashbound/Data/DA_SevarogFeedback.DA_SevarogFeedback")
	};
	for (const TCHAR* P : DAPaths)
	{
		UCombatFeedbackDataAsset* DA = LoadObject<UCombatFeedbackDataAsset>(nullptr, P);
		if (!DA) continue;
		const FString PathStr(P);
		const bool bIsGreystone = PathStr.Contains(TEXT("Greystone"));
		const bool bIsKwang = PathStr.Contains(TEXT("Kwang"));
		const bool bIsSevarog = PathStr.Contains(TEXT("Sevarog"));

		// Kill phantom global 2D fire audio permanently!
		DA->AmbFireLoopSFX = nullptr;

		// Spatial 3D attenuation
		if (CombatAttn) DA->CombatAttenuation = CombatAttn;
		if (StepAttn) DA->FootstepAttenuation = StepAttn;

		// Multi-take real recorded CC0 SoundCues
		if (SC_SwordWhoosh) DA->KatanaWhooshSFX = bIsSevarog && SC_HammerWhoosh ? SC_HammerWhoosh : SC_SwordWhoosh;
		if (SC_AxeWhoosh) DA->AxeWhooshSFX = SC_AxeWhoosh;
		if (SC_HammerWhoosh) DA->HammerWhooshSFX = SC_HammerWhoosh;
		if (SC_DeflectClang) DA->DeflectClangSFX = SC_DeflectClang;
		if (SC_BlockThud) DA->BlockThudSFX = SC_BlockThud;
		if (SC_FleshSlash) DA->FleshSlashSFX = bIsSevarog && SC_HammerImpact ? SC_HammerImpact : SC_FleshSlash;
		if (SC_HammerImpact) DA->HammerImpactSFX = SC_HammerImpact;
		if (SC_WallClank) DA->WallClankSFX = SC_WallClank;
		if (SC_Deathblow) DA->DeathblowSFX = SC_Deathblow;
		if (SC_MikiriStomp) DA->MikiriStompSFX = SC_MikiriStomp;
		if (SC_PerilousAlert) DA->PerilousAlertSFX = SC_PerilousAlert;
		if (SC_BossFeintGlint) DA->BossFeintGlintSFX = SC_BossFeintGlint;
		if (SC_PoiseBreak) DA->PoiseBreakSFX = SC_PoiseBreak;
		if (SC_RollCloth) { DA->RollClothSFX = SC_RollCloth; DA->DashStepSFX = SC_RollCloth; }
		if (SC_StepDirt) DA->FootstepSFX = SC_StepDirt;
		if (SC_StepStone) DA->FootstepStoneSFX = SC_StepStone;
		if (SC_StepDirt) DA->FootstepDirtSFX = SC_StepDirt;
		if (SC_StepWood) DA->FootstepWoodSFX = SC_StepWood;
		if (SC_StepFol) DA->FootstepFoliageSFX = SC_StepFol;
		if (SC_UIOpen) DA->UIOpenSFX = SC_UIOpen;
		if (SC_UIEquip) DA->UIEquipSFX = SC_UIEquip;
		if (SC_UIEquipHammer) DA->UIEquipHammerSFX = SC_UIEquipHammer;
		if (SC_LevelUp) DA->LevelUpSFX = SC_LevelUp;
		if (SC_BossDeath) DA->BossDeathSFX = SC_BossDeath;

		// Authentic per-character studio Paragon vocals (null-guarded so missing refs never wipe valid cues)!
		if (bIsGreystone)
		{
			if (GS_Swing) DA->SwingEffortSFX = GS_Swing;
			if (GS_Pain) DA->HurtEffortSFX = GS_Pain;
			if (GS_Death) DA->DeathEffortSFX = GS_Death;
			DA->EnemyGruntSFX = nullptr;
			if (SV_Roar) DA->BossRoarSFX = SV_Roar;
		}
		else if (bIsKwang)
		{
			if (KW_Swing) DA->SwingEffortSFX = KW_Swing;
			if (KW_Pain) { DA->HurtEffortSFX = KW_Pain; DA->EnemyGruntSFX = KW_Pain; }
			if (KW_Death) DA->DeathEffortSFX = KW_Death;
			if (SV_Roar) DA->BossRoarSFX = SV_Roar;
		}
		else if (bIsSevarog)
		{
			if (SV_Swing) DA->SwingEffortSFX = SV_Swing;
			if (SV_Pain || SV_PainHeavy) DA->HurtEffortSFX = SV_Pain ? SV_Pain : SV_PainHeavy;
			if (SV_Pain) DA->EnemyGruntSFX = SV_Pain;
			if (SV_Roar) DA->BossRoarSFX = SV_Roar;
			if (SV_Death) DA->DeathEffortSFX = SV_Death;
		}
		else
		{
			if (GS_Swing) DA->SwingEffortSFX = GS_Swing;
			if (GS_Pain) DA->HurtEffortSFX = GS_Pain;
			if (GS_Death) DA->DeathEffortSFX = GS_Death;
			if (KW_Pain) DA->EnemyGruntSFX = KW_Pain;
			if (SV_Roar) DA->BossRoarSFX = SV_Roar;
		}

		// Rebuilt pure additive Niagara VFX
		if (NSSwordTrail) DA->SwordTrailVFX = NSSwordTrail;
		if (NSHammerTrail) DA->HammerTrailVFX = NSHammerTrail;
		if (NSHammerSlam) DA->HammerSlamImpactVFX = NSHammerSlam;
		if (NSBossAura) DA->BossPhase2AuraVFX = NSBossAura;
		if (NSAshEmbers) DA->AshEmbersVFX = NSAshEmbers;
		if (NSDodgeDust) DA->DodgeDustVFX = NSDodgeDust;
		if (NSWallClank) DA->WallClankSparkVFX = NSWallClank;
		if (NSAmbientAsh) DA->AmbientAshVFX = NSAmbientAsh;
		if (!DA->DeathblowVFX && NSDeathblow) DA->DeathblowVFX = NSDeathblow;
		DA->AxeHitCameraShake = UAshboundAxeHitCameraShake::StaticClass();
		DA->HammerSlamCameraShake = UAshboundHammerSlamCameraShake::StaticClass();
		DA->WallClankCameraShake = UAshboundWallClankCameraShake::StaticClass();
		if (SavePkg(DA))
		{
			UE_LOG(LogTemp, Display, TEXT("[Upgrade] Wired DataAsset: %s"), P);
		}
	}

	// 7. Strip broken AudioModulation/Submix/Attenuation refs & fix zero-volume/looping bugs on /Game/Audio/AshboundAmb/* -> ZERO LoadErrors!
	struct FAmbWaveCfg { const TCHAR* Path; float Volume; bool bLoop; };
	const FAmbWaveCfg AmbWaves[] = {
		{ TEXT("/Game/Audio/AshboundAmb/sfx_Ambient_SpookyTrees_01.sfx_Ambient_SpookyTrees_01"), 1.0f, true },
		{ TEXT("/Game/Audio/AshboundAmb/sfx_Ambient_DistCrows.sfx_Ambient_DistCrows"), 0.85f, false },
		{ TEXT("/Game/Audio/AshboundAmb/mx_Village_Basses_Layer2_DIS_4-4_80bpm_59bar+2tails_l.mx_Village_Basses_Layer2_DIS_4-4_80bpm_59bar+2tails_l"), 0.80f, true },
		{ TEXT("/Game/Audio/AshboundAmb/mx_Village_Perc_Layer3_DIS_4-4_80bpm_59bar+2tails_l.mx_Village_Perc_Layer3_DIS_4-4_80bpm_59bar+2tails_l"), 0.78f, true },
		{ TEXT("/Game/Audio/AshboundAmb/mx_Village_Enter_Sign_Stinger.mx_Village_Enter_Sign_Stinger"), 0.88f, false },
	};
	for (const FAmbWaveCfg& Cfg : AmbWaves)
	{
		if (USoundWave* SW = LoadObject<USoundWave>(nullptr, Cfg.Path))
		{
			SW->Volume = Cfg.Volume;
			SW->bLooping = Cfg.bLoop;
			SW->AttenuationSettings = nullptr;
			SW->SoundSubmixObject = nullptr;
			SW->SoundSubmixSends.Empty();
			SW->ModulationSettings.VolumeModulationDestination.Modulators.Empty();
			SW->ModulationSettings.PitchModulationDestination.Modulators.Empty();
			SW->ModulationSettings.HighpassModulationDestination.Modulators.Empty();
			SW->ModulationSettings.LowpassModulationDestination.Modulators.Empty();
			SW->MarkPackageDirty();
			SW->PostEditChange();
			if (!SavePkg(SW))
			{
				UE_LOG(LogTemp, Error, TEXT("[Upgrade] Failed to save cleaned SoundWave %s"), *SW->GetPathName());
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("[Upgrade] Cleaned %s (vol=%.2f loop=%d)"), *SW->GetName(), SW->Volume, SW->bLooping ? 1 : 0);
			}
		}
	}

	// 8. Re-import crisp engraved weapon icons + photographic cratered moon texture!
	auto ImportPng = [](const FString& SrcFile, const FString& DestFolder, const FString& AssetName, bool bUI) -> UTexture2D*
	{
		if (!FPaths::FileExists(SrcFile)) { return nullptr; }
		UAssetImportTask* Task = NewObject<UAssetImportTask>();
		Task->Filename = SrcFile;
		Task->DestinationPath = DestFolder;
		Task->DestinationName = AssetName;
		Task->bAutomated = true;
		Task->bReplaceExisting = true;
		Task->bSave = true;
		IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
		AssetTools.ImportAssetTasks({ Task });
		if (Task->GetObjects().IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Upgrade] Failed to import texture %s"), *SrcFile);
			return nullptr;
		}
		if (UTexture2D* Tex = Cast<UTexture2D>(Task->GetObjects()[0]))
		{
			if (bUI)
			{
				Tex->LODGroup = TEXTUREGROUP_UI;
				Tex->SRGB = true;
				Tex->NeverStream = true;
				Tex->CompressionSettings = TC_EditorIcon;
				Tex->UpdateResource();
				Tex->MarkPackageDirty();
				SavePkg(Tex);
			}
			UE_LOG(LogTemp, Display, TEXT("[Upgrade] Imported texture %s (%dx%d)"), *AssetName, Tex->GetSizeX(), Tex->GetSizeY());
			return Tex;
		}
		return nullptr;
	};
	ImportPng(TEXT("C:/Dev/Ashbound_Sources/aaa_art/T_Icon_Sword.png"), TEXT("/Game/Ashbound/UI/Icons"), TEXT("T_Icon_Sword"), true);
	ImportPng(TEXT("C:/Dev/Ashbound_Sources/aaa_art/T_Icon_WarHammer.png"), TEXT("/Game/Ashbound/UI/Icons"), TEXT("T_Icon_WarHammer"), true);
	ImportPng(TEXT("C:/Dev/Ashbound_Sources/aaa_art/T_Icon_Axe.png"), TEXT("/Game/Ashbound/UI/Icons"), TEXT("T_Icon_Axe"), true);
	UTexture2D* MoonTex = ImportPng(TEXT("C:/Dev/Ashbound_Sources/aaa_art/T_AAA_Moon.png"), TEXT("/Game/Ashbound/Materials"), TEXT("T_AAA_Moon"), false);
	UTexture2D* FogMistTex = ImportPng(TEXT("C:/Dev/Ashbound_Sources/aaa_art/T_AAA_FogMist.png"), TEXT("/Game/Ashbound/Materials"), TEXT("T_AAA_FogMist"), false);

	// 9. Fix Map Check usage flags on M_StoneFloor & M_BossSanctumFloor!
	for (const TCHAR* FloorMatPath : {
		TEXT("/Game/Ashbound/Materials/M_StoneFloor.M_StoneFloor"),
		TEXT("/Game/Ashbound/Materials/M_BossSanctumFloor.M_BossSanctumFloor") })
	{
		if (UMaterial* FM = LoadObject<UMaterial>(nullptr, FloorMatPath))
		{
			FM->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
			FM->SetMaterialUsage(MATUSAGE_StaticLighting);
			FM->SetMaterialUsage(MATUSAGE_Nanite);
			FM->MarkPackageDirty();
			FM->PostEditChange();
			LogMaterialCompileStatus(FM);
			SavePkg(FM);
		}
	}

	// 10. Create photographic Moon material (M_AAA_Moon) & soft flickering amber Lantern Core (M_AAA_LanternFlame)!
	UMaterial* MoonMat = nullptr;
	if (MoonTex)
	{
		const FString MoonPkgPath = TEXT("/Game/Ashbound/Materials/M_AAA_Moon");
		MoonMat = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/Materials/M_AAA_Moon.M_AAA_Moon"));
		if (!MoonMat)
		{
			UPackage* MPkg = CreatePackage(*MoonPkgPath);
			MoonMat = NewObject<UMaterial>(MPkg, TEXT("M_AAA_Moon"), RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(MoonMat);
		}
		MoonMat->PreEditChange(nullptr);
		if (UMaterialEditorOnlyData* Ed = MoonMat->GetEditorOnlyData())
		{
			Ed->ExpressionCollection.Expressions.Empty();
			Ed->EmissiveColor.Expression = nullptr;
			auto* TS = NewObject<UMaterialExpressionTextureSample>(MoonMat);
			TS->Texture = MoonTex;
			MoonMat->GetExpressionCollection().AddExpression(TS);
			auto* Boost = NewObject<UMaterialExpressionConstant3Vector>(MoonMat);
			// Keep peak highlights strictly below bloom blowout so real lunar craters & maria read sharply!
			Boost->Constant = FLinearColor(0.86f, 0.94f, 1.08f);
			MoonMat->GetExpressionCollection().AddExpression(Boost);
			auto* Mul = NewObject<UMaterialExpressionMultiply>(MoonMat);
			Mul->A.Connect(0, TS);
			Mul->B.Connect(0, Boost);
			MoonMat->GetExpressionCollection().AddExpression(Mul);
			Ed->EmissiveColor.Connect(0, Mul);
		}
		MoonMat->BlendMode = BLEND_Additive;
		MoonMat->TwoSided = true;
		MoonMat->SetShadingModel(MSM_Unlit);
		MoonMat->MarkPackageDirty();
		MoonMat->PostEditChange();
		LogMaterialCompileStatus(MoonMat);
		if (!SavePkg(MoonMat))
		{
			UE_LOG(LogTemp, Error, TEXT("[Upgrade] Failed to save M_AAA_Moon"));
		}
	}

	UMaterial* LanternMat = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/Materials/M_AAA_LanternFlame.M_AAA_LanternFlame"));
	if (!LanternMat)
	{
		UPackage* LPkg = CreatePackage(TEXT("/Game/Ashbound/Materials/M_AAA_LanternFlame"));
		LanternMat = NewObject<UMaterial>(LPkg, TEXT("M_AAA_LanternFlame"), RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(LanternMat);
	}
	LanternMat->PreEditChange(nullptr);
	if (UMaterialEditorOnlyData* Ed = LanternMat->GetEditorOnlyData())
	{
		Ed->ExpressionCollection.Expressions.Empty();
		Ed->EmissiveColor.Expression = nullptr;
		auto* Fr = NewObject<UMaterialExpressionFresnel>(LanternMat);
		Fr->Exponent = 1.6f;
		Fr->BaseReflectFraction = 0.0f;
		LanternMat->GetExpressionCollection().AddExpression(Fr);
		auto* Inv = NewObject<UMaterialExpressionOneMinus>(LanternMat);
		Inv->Input.Connect(0, Fr);
		LanternMat->GetExpressionCollection().AddExpression(Inv);
		auto* CoreCol = NewObject<UMaterialExpressionConstant3Vector>(LanternMat);
		CoreCol->Constant = FLinearColor(2.2f, 0.72f, 0.14f);
		LanternMat->GetExpressionCollection().AddExpression(CoreCol);
		auto* Mul = NewObject<UMaterialExpressionMultiply>(LanternMat);
		Mul->A.Connect(0, CoreCol);
		Mul->B.Connect(0, Inv);
		LanternMat->GetExpressionCollection().AddExpression(Mul);
		Ed->EmissiveColor.Connect(0, Mul);
	}
	LanternMat->BlendMode = BLEND_Additive;
	LanternMat->SetShadingModel(MSM_Unlit);
	LanternMat->MarkPackageDirty();
	LanternMat->PostEditChange();
	LogMaterialCompileStatus(LanternMat);
	if (!SavePkg(LanternMat))
	{
		UE_LOG(LogTemp, Error, TEXT("[Upgrade] Failed to save M_AAA_LanternFlame"));
	}

	// 10b. Rebuild M_BossFogWall with dual-scrolling wispy fBM mist + feathered edges (ZERO blinding flat white rectangle!)
	if (FogMistTex)
	{
		UMaterial* FogMat = LoadObject<UMaterial>(nullptr, TEXT("/Game/Ashbound/Materials/M_BossFogWall.M_BossFogWall"));
		if (!FogMat)
		{
			UPackage* FPkg = CreatePackage(TEXT("/Game/Ashbound/Materials/M_BossFogWall"));
			FogMat = NewObject<UMaterial>(FPkg, TEXT("M_BossFogWall"), RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(FogMat);
		}
		FogMat->PreEditChange(nullptr);
		if (UMaterialEditorOnlyData* Ed = FogMat->GetEditorOnlyData())
		{
			Ed->ExpressionCollection.Expressions.Empty();
			Ed->BaseColor.Expression = nullptr;
			Ed->EmissiveColor.Expression = nullptr;
			Ed->Opacity.Expression = nullptr;

			auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(FogMat);
			UV->CoordinateIndex = 0;
			FogMat->GetExpressionCollection().AddExpression(UV);

			// Two crossing drifting mist layers for Souls-style swirling fog wall
			auto* Pan1 = NewObject<UMaterialExpressionPanner>(FogMat);
			Pan1->Coordinate.Connect(0, UV);
			Pan1->SpeedX = 0.032f;
			Pan1->SpeedY = -0.095f;
			FogMat->GetExpressionCollection().AddExpression(Pan1);

			auto* Pan2 = NewObject<UMaterialExpressionPanner>(FogMat);
			Pan2->Coordinate.Connect(0, UV);
			Pan2->SpeedX = -0.024f;
			Pan2->SpeedY = -0.060f;
			FogMat->GetExpressionCollection().AddExpression(Pan2);

			auto* Mist1 = NewObject<UMaterialExpressionTextureSample>(FogMat);
			Mist1->Texture = FogMistTex;
			Mist1->Coordinates.Connect(0, Pan1);
			FogMat->GetExpressionCollection().AddExpression(Mist1);

			auto* Mist2 = NewObject<UMaterialExpressionTextureSample>(FogMat);
			Mist2->Texture = FogMistTex;
			Mist2->Coordinates.Connect(0, Pan2);
			FogMat->GetExpressionCollection().AddExpression(Mist2);

			auto* Sum = NewObject<UMaterialExpressionMultiply>(FogMat);
			Sum->A.Connect(0, Mist1);
			Sum->B.Connect(0, Mist2);
			FogMat->GetExpressionCollection().AddExpression(Sum);

			auto* Boost = NewObject<UMaterialExpressionMultiply>(FogMat);
			Boost->A.Connect(0, Sum);
			Boost->ConstB = 3.2f;
			FogMat->GetExpressionCollection().AddExpression(Boost);

			auto* MistClp = NewObject<UMaterialExpressionClamp>(FogMat);
			MistClp->Input.Connect(0, Boost);
			MistClp->MinDefault = 0.0f;
			MistClp->MaxDefault = 1.0f;
			FogMat->GetExpressionCollection().AddExpression(MistClp);

			auto* DarkCol = NewObject<UMaterialExpressionConstant3Vector>(FogMat);
			DarkCol->Constant = FLinearColor(0.06f, 0.08f, 0.13f);
			FogMat->GetExpressionCollection().AddExpression(DarkCol);

			auto* WispCol = NewObject<UMaterialExpressionConstant3Vector>(FogMat);
			WispCol->Constant = FLinearColor(0.36f, 0.45f, 0.62f);
			FogMat->GetExpressionCollection().AddExpression(WispCol);

			auto* LerpCol = NewObject<UMaterialExpressionLinearInterpolate>(FogMat);
			LerpCol->A.Connect(0, DarkCol);
			LerpCol->B.Connect(0, WispCol);
			LerpCol->Alpha.Connect(0, MistClp);
			FogMat->GetExpressionCollection().AddExpression(LerpCol);

			// Soft radial UV vignette so the fog blends smoothly into the Torii pillars (no sharp bright box edge!)
			auto* Half = NewObject<UMaterialExpressionConstant2Vector>(FogMat);
			Half->R = 0.5f;
			Half->G = 0.5f;
			FogMat->GetExpressionCollection().AddExpression(Half);

			auto* Centered = NewObject<UMaterialExpressionSubtract>(FogMat);
			Centered->A.Connect(0, UV);
			Centered->B.Connect(0, Half);
			FogMat->GetExpressionCollection().AddExpression(Centered);

			auto* DistSq = NewObject<UMaterialExpressionDotProduct>(FogMat);
			DistSq->A.Connect(0, Centered);
			DistSq->B.Connect(0, Centered);
			FogMat->GetExpressionCollection().AddExpression(DistSq);

			auto* VigScale = NewObject<UMaterialExpressionMultiply>(FogMat);
			VigScale->A.Connect(0, DistSq);
			VigScale->ConstB = 2.6f;
			FogMat->GetExpressionCollection().AddExpression(VigScale);

			auto* VigClp = NewObject<UMaterialExpressionClamp>(FogMat);
			VigClp->Input.Connect(0, VigScale);
			VigClp->MinDefault = 0.0f;
			VigClp->MaxDefault = 1.0f;
			FogMat->GetExpressionCollection().AddExpression(VigClp);

			auto* VigMask = NewObject<UMaterialExpressionOneMinus>(FogMat);
			VigMask->Input.Connect(0, VigClp);
			FogMat->GetExpressionCollection().AddExpression(VigMask);

			auto* OpRaw = NewObject<UMaterialExpressionMultiply>(FogMat);
			OpRaw->A.Connect(0, MistClp);
			OpRaw->B.Connect(0, VigMask);
			FogMat->GetExpressionCollection().AddExpression(OpRaw);

			auto* OpScaled = NewObject<UMaterialExpressionMultiply>(FogMat);
			OpScaled->A.Connect(0, OpRaw);
			OpScaled->ConstB = 0.78f;
			FogMat->GetExpressionCollection().AddExpression(OpScaled);

			auto* EmMul = NewObject<UMaterialExpressionMultiply>(FogMat);
			EmMul->A.Connect(0, LerpCol);
			EmMul->B.Connect(0, VigMask);
			FogMat->GetExpressionCollection().AddExpression(EmMul);

			Ed->BaseColor.Connect(0, DarkCol);
			Ed->EmissiveColor.Connect(0, EmMul);
			Ed->Opacity.Connect(0, OpScaled);
		}
		FogMat->BlendMode = BLEND_Translucent;
		FogMat->TwoSided = true;
		FogMat->SetShadingModel(MSM_Unlit);
		FogMat->MarkPackageDirty();
		FogMat->PostEditChange();
		LogMaterialCompileStatus(FogMat);
		if (!SavePkg(FogMat))
		{
			UE_LOG(LogTemp, Error, TEXT("[Upgrade] Failed to save M_BossFogWall"));
		}
	}

	// 11. Log Greystone_Dragonlord bones containing shield/sword/weapon/back so bone-hiding is exact!
	if (USkeletalMesh* DL = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/Dragonlord/Meshes/Greystone_Dragonlord.Greystone_Dragonlord")))
	{
		const FReferenceSkeleton& Ref = DL->GetRefSkeleton();
		for (int32 i = 0; i < Ref.GetNum(); ++i)
		{
			const FString BN = Ref.GetBoneName(i).ToString();
			if (BN.Contains(TEXT("shield"), ESearchCase::IgnoreCase) || BN.Contains(TEXT("sword"), ESearchCase::IgnoreCase) || BN.Contains(TEXT("weapon"), ESearchCase::IgnoreCase))
			{
				UE_LOG(LogTemp, Display, TEXT("[Upgrade][BONE] Greystone_Dragonlord bone[%d] = %s"), i, *BN);
			}
		}
	}

	UE_LOG(LogTemp, Display, TEXT("=== ASHBOUND UPGRADE COMMANDLET DONE ==="));
	return 0;
}
