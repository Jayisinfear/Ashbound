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
#include "Factories/SoundFactory.h"
#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "IAssetTools.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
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

	USoundWave* ImportWav(const FString& WavPath, const FString& DestFolder, const FString& AssetName)
	{
		const FString FullObjPath = FString::Printf(TEXT("%s/%s.%s"), *DestFolder, *AssetName, *AssetName);
		if (USoundWave* Existing = LoadObject<USoundWave>(nullptr, *FullObjPath))
		{
			return Existing;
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

	UMaterial* CreateRadialNiagaraMat(const FString& AssetName, const FLinearColor& EmissiveCol, float RadialExp)
	{
		const FString PkgPath = FString::Printf(TEXT("/Game/Ashbound/Materials/%s"), *AssetName);
		const FString ObjPath = FString::Printf(TEXT("%s.%s"), *PkgPath, *AssetName);
		if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *ObjPath))
		{
			return Existing;
		}
		UPackage* Pkg = CreatePackage(*PkgPath);
		UMaterial* Mat = NewObject<UMaterial>(Pkg, *AssetName, RF_Public | RF_Standalone);
		if (UMaterialEditorOnlyData* EdData = Mat->GetEditorOnlyData())
		{
			auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
			Mat->GetExpressionCollection().AddExpression(UV);
			auto* Half = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			Half->Constant = FLinearColor(0.5f, 0.5f, 0.0f);
			Mat->GetExpressionCollection().AddExpression(Half);
			auto* Sub = NewObject<UMaterialExpressionSubtract>(Mat);
			Sub->A.Connect(0, UV);
			Sub->B.Connect(0, Half);
			Mat->GetExpressionCollection().AddExpression(Sub);
			auto* Dot = NewObject<UMaterialExpressionDotProduct>(Mat);
			Dot->A.Connect(0, Sub);
			Dot->B.Connect(0, Sub);
			Mat->GetExpressionCollection().AddExpression(Dot);
			auto* Div = NewObject<UMaterialExpressionDivide>(Mat);
			Div->A.Connect(0, Dot);
			Div->ConstB = 0.25f;
			Mat->GetExpressionCollection().AddExpression(Div);
			auto* Clp = NewObject<UMaterialExpressionClamp>(Mat);
			Clp->Input.Connect(0, Div);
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
		bool bNeedsRecompile = false;
		Mat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_NiagaraSprites);
		Mat->SetMaterialUsage(bNeedsRecompile, MATUSAGE_NiagaraRibbons);
		Mat->PostEditChange();
		FAssetRegistryModule::AssetCreated(Mat);
		SavePkg(Mat);
		return Mat;
	}

	UNiagaraSystem* BuildCleanNiagara(const FString& DestName, const FString& SrcSysPath, const FString& MatName, const FLinearColor& Color, float Exp, bool bDisableRibbons)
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
				const bool bIsRibbon = Handle.GetName().ToString().Contains(TEXT("Ribbon"), ESearchCase::IgnoreCase);
				if (bDisableRibbons && bIsRibbon)
				{
					Handle.SetIsEnabled(false, *Sys, false);
					continue;
				}
				Handle.SetIsEnabled(true, *Sys, false);
				if (FVersionedNiagaraEmitterData* ED = Handle.GetEmitterData())
				{
					for (UNiagaraRendererProperties* R : ED->GetRenderers())
					{
						if (UNiagaraSpriteRendererProperties* S = Cast<UNiagaraSpriteRendererProperties>(R))
						{
							S->Material = Mat;
						}
						else if (UNiagaraRibbonRendererProperties* Rb = Cast<UNiagaraRibbonRendererProperties>(R))
						{
							Rb->Material = Mat;
						}
					}
				}
			}
		}
		Sys->RequestCompile(false);
		Sys->PostEditChange();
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
		// Upgrade any existing TwoBoneIK nodes in-place from BCS_ComponentSpace -> BCS_BoneSpace (zero XY snap!)
		bool bAlreadyWired = false;
		for (UEdGraphNode* N : AnimGraph->Nodes)
		{
			if (UAnimGraphNode_TwoBoneIK* IK = Cast<UAnimGraphNode_TwoBoneIK>(N))
			{
				bAlreadyWired = true;
				const bool bIsLeft = (IK->Node.IKBone.BoneName == TEXT("foot_l"));
				IK->Node.EffectorLocationSpace = EBoneControlSpace::BCS_BoneSpace;
				IK->Node.EffectorTarget = FBoneSocketTarget(bIsLeft ? TEXT("foot_l") : TEXT("foot_r"));
				IK->Node.JointTargetLocationSpace = EBoneControlSpace::BCS_ComponentSpace;
				IK->Node.JointTargetLocation = bIsLeft ? FVector(18.0f, 68.0f, 46.0f) : FVector(-18.0f, 68.0f, 46.0f);
			}
			else if (N && N->NodeComment.Contains(TEXT("ASHBOUND_FOOTIK_V1")))
			{
				bAlreadyWired = true;
			}
		}
		if (bAlreadyWired)
		{
			FBlueprintEditorUtils::MarkBlueprintAsModified(ABP);
			FKismetEditorUtilities::CompileBlueprint(ABP);
			SavePkg(ABP);
			UE_LOG(LogTemp, Display, TEXT("[Upgrade] Upgraded existing ABP_Greystone TwoBoneIK nodes to BCS_BoneSpace + forward knee targets."));
			return true;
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
		TargetInPin->BreakAllPinLinks();

		auto SpawnVar = [&](FName VarName, int32 X, int32 Y) -> UEdGraphPin*
		{
			FProperty* Prop = UAshboundAnimInstance::StaticClass()->FindPropertyByName(VarName);
			if (!Prop) return nullptr;
			UBlueprintVariableNodeSpawner* Spawner = UBlueprintVariableNodeSpawner::CreateFromMemberOrParam(
				UK2Node_VariableGet::StaticClass(), Prop, nullptr, UAshboundAnimInstance::StaticClass());
			if (!Spawner) return nullptr;
			UEdGraphNode* N = Spawner->Invoke(AnimGraph, IBlueprintNodeBinder::FBindingSet(), FVector2D(X, Y));
			if (UK2Node_VariableGet* G = Cast<UK2Node_VariableGet>(N)) return G->GetValuePin();
			return nullptr;
		};
		const UEdGraphSchema* Schema = AnimGraph->GetSchema();
		auto LinkLog = [&](UEdGraphPin* A, UEdGraphPin* B, const TCHAR* Label)
		{
			const bool bOk = (A && B && Schema && Schema->TryCreateConnection(A, B));
			UE_LOG(LogTemp, Display, TEXT("[Upgrade] Link %s: %s (A=%d B=%d)"), Label, bOk ? TEXT("OK") : TEXT("FAIL"), !!A, !!B);
		};
		auto FindBoolAlphaPin = [](UEdGraphNode* Node) -> UEdGraphPin*
		{
			if (!Node) return nullptr;
			if (UEdGraphPin* P = Node->FindPin(TEXT("bAlphaBoolEnabled"))) return P;
			if (UEdGraphPin* P = Node->FindPin(TEXT("AlphaBoolEnabled"))) return P;
			return Node->FindPin(TEXT("Alpha"));
		};

		const int32 BaseX = AnchorNode->NodePosX + 40;
		const int32 BaseY = AnchorNode->NodePosY + 220;

		// Local -> Component
		FGraphNodeCreator<UAnimGraphNode_LocalToComponentSpace> L2CCreator(*AnimGraph);
		UAnimGraphNode_LocalToComponentSpace* L2C = L2CCreator.CreateNode();
		L2C->NodePosX = BaseX; L2C->NodePosY = BaseY;
		L2C->NodeComment = TEXT("ASHBOUND_FOOTIK_V1");
		L2CCreator.Finalize();

		// Left Foot TwoBoneIK
		FGraphNodeCreator<UAnimGraphNode_TwoBoneIK> IKLCreator(*AnimGraph);
		UAnimGraphNode_TwoBoneIK* IKL = IKLCreator.CreateNode();
		IKL->NodePosX = BaseX + 200; IKL->NodePosY = BaseY;
		IKL->Node.IKBone = FBoneReference(TEXT("foot_l"));
		IKL->Node.EffectorLocationSpace = EBoneControlSpace::BCS_ComponentSpace;
		IKL->Node.bTakeRotationFromEffectorSpace = false;
		IKL->Node.AlphaInputType = EAnimAlphaInputType::Bool;
		IKL->Node.bAlphaBoolEnabled = false;
		IKL->Node.AlphaBoolBlend.BlendInTime = 0.08f;
		IKL->Node.AlphaBoolBlend.BlendOutTime = 0.08f;
		IKLCreator.Finalize();

		// Right Foot TwoBoneIK
		FGraphNodeCreator<UAnimGraphNode_TwoBoneIK> IKRCreator(*AnimGraph);
		UAnimGraphNode_TwoBoneIK* IKR = IKRCreator.CreateNode();
		IKR->NodePosX = BaseX + 460; IKR->NodePosY = BaseY;
		IKR->Node.IKBone = FBoneReference(TEXT("foot_r"));
		IKR->Node.EffectorLocationSpace = EBoneControlSpace::BCS_ComponentSpace;
		IKR->Node.bTakeRotationFromEffectorSpace = false;
		IKR->Node.AlphaInputType = EAnimAlphaInputType::Bool;
		IKR->Node.bAlphaBoolEnabled = false;
		IKR->Node.AlphaBoolBlend.BlendInTime = 0.08f;
		IKR->Node.AlphaBoolBlend.BlendOutTime = 0.08f;
		IKRCreator.Finalize();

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

		// Component -> Local
		FGraphNodeCreator<UAnimGraphNode_ComponentToLocalSpace> C2LCreator(*AnimGraph);
		UAnimGraphNode_ComponentToLocalSpace* C2L = C2LCreator.CreateNode();
		C2L->NodePosX = BaseX + 980; C2L->NodePosY = BaseY;
		C2LCreator.Finalize();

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

		FBlueprintEditorUtils::MarkBlueprintAsModified(ABP);
		FKismetEditorUtilities::CompileBlueprint(ABP);
		SavePkg(ABP);
		UE_LOG(LogTemp, Display, TEXT("[Upgrade] Wired TwoBoneIK + spine_02 breathing into ABP_Greystone!"));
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

	// 1. Dedicated weapon_base & weapon_tip sockets directly on War Hammer & Battle Axe meshes!
	EnsureStaticMeshSocket(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundWarHammer.SM_AshboundWarHammer")), TEXT("weapon_base"), FVector(0.0f, 0.0f, 10.0f));
	EnsureStaticMeshSocket(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundWarHammer.SM_AshboundWarHammer")), TEXT("weapon_tip"), FVector(0.0f, 0.0f, 104.0f));
	EnsureStaticMeshSocket(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundBattleAxe.SM_AshboundBattleAxe")), TEXT("weapon_base"), FVector(0.0f, -2.0f, 10.0f));
	EnsureStaticMeshSocket(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundBattleAxe.SM_AshboundBattleAxe")), TEXT("weapon_tip"), FVector(0.0f, -8.0f, 100.0f));
	UE_LOG(LogTemp, Display, TEXT("[Upgrade] Added weapon_base / weapon_tip sockets on Hammer & Axe."));

	// 2. Wire real TwoBoneIK + spine_02 breathing directly into ABP_Greystone AnimGraph!
	UpgradeGreystoneAnimGraph();

	// 3. Retarget authentic UEFN directional dodges -> AM_GS_Dodge_Back/Left/Right!
	UpgradeDirectionalDodges();

	// 4. Import 6 new v3 WAV foley/combat SFX!
	USoundWave* SfxStone = ImportWav(TEXT("C:/Dev/Ashbound_Sources/audio/v3/SFX_Step_Stone.wav"), TEXT("/Game/Ashbound/Audio"), TEXT("SFX_Step_Stone"));
	USoundWave* SfxDirt = ImportWav(TEXT("C:/Dev/Ashbound_Sources/audio/v3/SFX_Step_Dirt.wav"), TEXT("/Game/Ashbound/Audio"), TEXT("SFX_Step_Dirt"));
	USoundWave* SfxWood = ImportWav(TEXT("C:/Dev/Ashbound_Sources/audio/v3/SFX_Step_Wood.wav"), TEXT("/Game/Ashbound/Audio"), TEXT("SFX_Step_Wood"));
	USoundWave* SfxFol = ImportWav(TEXT("C:/Dev/Ashbound_Sources/audio/v3/SFX_Step_Foliage.wav"), TEXT("/Game/Ashbound/Audio"), TEXT("SFX_Step_Foliage"));
	USoundWave* SfxClank = ImportWav(TEXT("C:/Dev/Ashbound_Sources/audio/v3/SFX_WallClank.wav"), TEXT("/Game/Ashbound/Audio"), TEXT("SFX_WallClank"));
	USoundWave* SfxFeint = ImportWav(TEXT("C:/Dev/Ashbound_Sources/audio/v3/SFX_BossFeintGlint.wav"), TEXT("/Game/Ashbound/Audio"), TEXT("SFX_BossFeintGlint"));

	// 5. Build pure native Niagara VFX replacing ALL Cascade slots!
	UNiagaraSystem* NSSwordTrail = BuildCleanNiagara(TEXT("NS_SwordTrail"), TEXT("/Game/Ashbound/VFX/NS_BlockSpark.NS_BlockSpark"), TEXT("M_VFX_SwordTrail"), FLinearColor(0.85f, 0.90f, 1.0f), 2.8f, false);
	UNiagaraSystem* NSHammerTrail = BuildCleanNiagara(TEXT("NS_HammerTrail"), TEXT("/Game/Ashbound/VFX/NS_DeflectSpark.NS_DeflectSpark"), TEXT("M_VFX_HammerTrail"), FLinearColor(1.0f, 0.62f, 0.22f), 2.4f, false);
	UNiagaraSystem* NSHammerSlam = BuildCleanNiagara(TEXT("NS_HammerSlam"), TEXT("/Game/Ashbound/VFX/NS_Firecracker.NS_Firecracker"), TEXT("M_VFX_HammerSlam"), FLinearColor(1.0f, 0.56f, 0.16f), 2.2f, true);
	UNiagaraSystem* NSBossAura = BuildCleanNiagara(TEXT("NS_BossPhase2Aura"), TEXT("/Game/Ashbound/VFX/NS_FlameVent.NS_FlameVent"), TEXT("M_VFX_BossPhase2Aura"), FLinearColor(0.18f, 0.95f, 0.52f), 2.0f, true);
	UNiagaraSystem* NSAshEmbers = BuildCleanNiagara(TEXT("NS_AshEmbers"), TEXT("/Game/Ashbound/VFX/NS_FlameVent.NS_FlameVent"), TEXT("M_VFX_AshEmbers"), FLinearColor(1.0f, 0.45f, 0.14f), 2.6f, true);
	UNiagaraSystem* NSDodgeDust = BuildCleanNiagara(TEXT("NS_DodgeDust"), TEXT("/Game/Ashbound/VFX/NS_BlockSpark.NS_BlockSpark"), TEXT("M_VFX_DodgeDust"), FLinearColor(0.55f, 0.53f, 0.50f), 1.6f, true);
	UNiagaraSystem* NSWallClank = BuildCleanNiagara(TEXT("NS_WallClank"), TEXT("/Game/Ashbound/VFX/NS_DeflectSpark.NS_DeflectSpark"), TEXT("M_VFX_WallClank"), FLinearColor(1.0f, 0.88f, 0.58f), 3.0f, true);
	UNiagaraSystem* NSAmbientAsh = BuildCleanNiagara(TEXT("NS_AmbientAsh"), TEXT("/Game/Ashbound/VFX/NS_BlockSpark.NS_BlockSpark"), TEXT("M_VFX_AmbientAsh"), FLinearColor(0.72f, 0.78f, 0.92f), 2.2f, true);
	UNiagaraSystem* NSDeathblow = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Ashbound/VFX/NS_FleshHit.NS_FleshHit"));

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
		if (SfxStone) DA->FootstepStoneSFX = SfxStone;
		if (SfxDirt) DA->FootstepDirtSFX = SfxDirt;
		if (SfxWood) DA->FootstepWoodSFX = SfxWood;
		if (SfxFol) DA->FootstepFoliageSFX = SfxFol;
		if (SfxClank) DA->WallClankSFX = SfxClank;
		if (SfxFeint) DA->BossFeintGlintSFX = SfxFeint;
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
		DA->MarkPackageDirty();
		SavePkg(DA);
		UE_LOG(LogTemp, Display, TEXT("[Upgrade] Wired DataAsset: %s"), P);
	}

	UE_LOG(LogTemp, Display, TEXT("=== ASHBOUND UPGRADE COMMANDLET DONE ==="));
	return 0;
}
