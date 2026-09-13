#include "BattleAssetBuilder.h"
#include "BattleTypes.h"
#include "BattleCharacter.h"
#include "BattleCombatComponent.h"
#include "BattleGameMode.h"
#include "BattleHUDWidget.h"
#include "GenichiroBrainComponent.h"
#include "AssetToolsModule.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/BlendSpace.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "AnimPose.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphSchema.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Factories/AnimBlueprintFactory.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Builders/CubeBuilder.h"
#include "ActorFactories/ActorFactory.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Editor.h"
#include "LevelEditorViewport.h"
#include "EditorLevelUtils.h"
#include "FileHelpers.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "JsonObjectConverter.h"
#include "UObject/SavePackage.h"
#include "UObject/MetaData.h"
#include "Animation/AnimNotifies/AnimNotifyState_Trail.h"
#include "Particles/ParticleSystem.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "EngineUtils.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsAssetUtils.h"

namespace BattleBuild
{
    const FString Base=TEXT("/Game/Sekiro/Battle");
    TArray<FString> Errors;
    TArray<TSharedPtr<FJsonValue>> AnimationAudit;
    TSet<UPackage*> Dirty;
    TMap<FString,USkeleton*> GameplaySkeletons;
    FString String(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,const FString& Default=FString()) { FString V; return O->TryGetStringField(Key,V)?V:Default; }
    double Number(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,double Default=0.) { double V; return O->TryGetNumberField(Key,V)?V:Default; }
    bool Boolean(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,bool Default=false) { bool V; return O->TryGetBoolField(Key,V)?V:Default; }
    void Fail(const FString& Message) { Errors.Add(Message); UE_LOG(LogTemp,Error,TEXT("BATTLE_BUILD: %s"),*Message); }
    IAssetTools& Tools() { return FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get(); }
    void Track(UObject* Object) { if (Object) { Object->MarkPackageDirty(); Dirty.Add(Object->GetOutermost()); } }
    template<class T> T* Asset(const FString& PackagePath)
    {
        if (T* Existing=LoadObject<T>(nullptr,*PackagePath)) return Existing;
        UPackage* P=CreatePackage(*PackagePath);
        T* Created=NewObject<T>(P,*FPackageName::GetLongPackageAssetName(PackagePath),RF_Public|RF_Standalone|RF_Transactional);
        FAssetRegistryModule::AssetCreated(Created); Track(Created); return Created;
    }
    void SaveAll()
    {
        for (UPackage* P:Dirty)
        {
            const FString Filename=FPackageName::LongPackageNameToFilename(P->GetName(),FPackageName::GetAssetPackageExtension());
            FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone; Args.SaveFlags=SAVE_NoError;
            if (!UPackage::SavePackage(P,nullptr,*Filename,Args)) Fail(TEXT("Could not save ")+P->GetName());
        }
        Dirty.Reset();
    }
    UAnimSequence* PrepareSequence(const FString& Source,const FString& Role,const FString& Id,bool RootMotion,float RootScale=1.f)
    {
        UAnimSequence* Original=LoadObject<UAnimSequence>(nullptr,*Source);
        if (!Original || !Original->GetDataModel()) { Fail(TEXT("Missing animation ")+Source); return nullptr; }
        const FString Name=TEXT("A_")+Role+TEXT("_")+Id;
        const FString Folder=Base+TEXT("/Animations/")+Role;
        UAnimSequence* Copy=LoadObject<UAnimSequence>(nullptr,*(Folder+TEXT("/")+Name));
        if (!Copy) Copy=Cast<UAnimSequence>(Tools().DuplicateAsset(Name,Folder,Original));
        if (!Copy) { Fail(TEXT("Could not duplicate ")+Source); return nullptr; }
        if (USkeleton* const* Target=GameplaySkeletons.Find(Role)) Copy->SetSkeleton(*Target);
        const FName Root=Original->GetSkeleton()->GetReferenceSkeleton().GetBoneName(0);
        TArray<FTransform> Keys;
        Original->GetDataModel()->GetBoneTrackTransforms(Root,Keys);
        if (Keys.IsEmpty()) { Fail(TEXT("No root track: ")+Source); return nullptr; }
        const FTransform First=Keys[0];
        float MaxStep=0.f,MaxDistance=0.f,MaxScaleError=0.f;
        TArray<FVector3f> Positions,Scales; TArray<FQuat4f> Rotations;
        FVector Previous=FVector::ZeroVector;
        for (const FTransform& T:Keys)
        {
            MaxScaleError=FMath::Max(MaxScaleError,float((T.GetScale3D()-FVector::OneVector).GetAbsMax()));
            FTransform Delta=T.GetRelativeTransform(First);
            FVector P=RootMotion?Delta.GetTranslation()*RootScale:FVector::ZeroVector;
            FQuat Q=RootMotion?Delta.GetRotation():FQuat::Identity;
            MaxDistance=FMath::Max(MaxDistance,float(P.Size())); MaxStep=FMath::Max(MaxStep,float((P-Previous).Size())); Previous=P;
            Positions.Add(FVector3f(P)); Rotations.Add(FQuat4f(Q)); Scales.Add(FVector3f::OneVector);
        }
        if (MaxScaleError>.01f || MaxStep>250.f)
        { Fail(FString::Printf(TEXT("Invalid root data %s: scale error %.3f step %.1f cm"),*Source,MaxScaleError,MaxStep)); return nullptr; }
        IAnimationDataController& C=Copy->GetController();
        C.OpenBracket(FText::FromString(TEXT("Prepare gameplay root trajectory")),false);
        FMetaData& Meta=Copy->GetOutermost()->GetMetaData();
        if (Meta.GetValue(Copy,TEXT("BattleSource"))!=Source)
        {
            // A curated move may change source while retaining its asset path.
            // Refresh every body track, not only the root trajectory.
            C.RemoveAllBoneTracks(false);
            C.SetFrameRate(Original->GetDataModel()->GetFrameRate(),false);
            C.SetNumberOfFrames(Original->GetDataModel()->GetNumberOfFrames(),false);
            TArray<FName> Names; Original->GetDataModel()->GetBoneTrackNames(Names);
            for (FName Bone:Names)
            {
                TArray<FTransform> Body; Original->GetDataModel()->GetBoneTrackTransforms(Bone,Body);
                TArray<FVector3f> P,S; TArray<FQuat4f> Q;
                for (const FTransform& T:Body) { P.Add(FVector3f(T.GetTranslation())); Q.Add(FQuat4f(T.GetRotation())); S.Add(FVector3f(T.GetScale3D())); }
                C.AddBoneCurve(Bone,false); C.SetBoneTrackKeys(Bone,P,Q,S,false);
            }
            Meta.SetValue(Copy,TEXT("BattleSource"),*Source);
        }
        C.SetBoneTrackKeys(Root,Positions,Rotations,Scales,false);
        C.CloseBracket(false);
        Copy->bEnableRootMotion=RootMotion;
        Copy->bForceRootLock=true;
        Copy->RootMotionRootLock=ERootMotionRootLock::AnimFirstFrame;
        Copy->Notifies.Reset();
        Copy->PostEditChange(); Track(Copy);
        TSharedPtr<FJsonObject> Row=MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("asset"),Copy->GetPathName()); Row->SetStringField(TEXT("source"),Source); Row->SetStringField(TEXT("root"),Root.ToString());
        Row->SetBoolField(TEXT("root_motion"),RootMotion); Row->SetNumberField(TEXT("root_scale"),RootScale);
        Row->SetNumberField(TEXT("max_root_distance_cm"),MaxDistance); Row->SetNumberField(TEXT("max_root_step_cm"),MaxStep); Row->SetNumberField(TEXT("scale_error"),MaxScaleError);
        AnimationAudit.Add(MakeShared<FJsonValueObject>(Row));
        return Copy;
    }
    UAnimMontage* Montage(UAnimSequence* Sequence,const FString& Role,const FString& Id,float Start,float End,bool Hold)
    {
        if (!Sequence) return nullptr;
        UAnimMontage* M=Asset<UAnimMontage>(Base+TEXT("/Montages/")+Role+TEXT("/AM_")+Role+TEXT("_")+Id);
        M->SetSkeleton(Sequence->GetSkeleton());
        M->SlotAnimTracks.Reset();
        FSlotAnimationTrack Track; Track.SlotName=TEXT("DefaultSlot");
        FAnimSegment Segment;
        Segment.SetAnimReference(Sequence); Segment.StartPos=0.f;
        Segment.AnimStartTime=FMath::Clamp(Start,0.f,Sequence->GetPlayLength());
        Segment.AnimEndTime=FMath::Clamp(End,Segment.AnimStartTime+.001f,Sequence->GetPlayLength());
        Segment.AnimPlayRate=1.f; Segment.LoopingCount=1;
        Track.AnimTrack.AnimSegments.Add(Segment); M->SlotAnimTracks.Add(Track);
        M->CompositeSections.Reset(); M->AddAnimCompositeSection(TEXT("Default"),0.f);
        M->SetCompositeLength(M->CalculateSequenceLength());
        M->BlendIn.SetBlendTime(.08f); M->BlendOut.SetBlendTime(.12f);
        M->bEnableAutoBlendOut=!Hold;
        M->Notifies.Reset(); M->PostEditChange(); BattleBuild::Track(M); return M;
    }
    void BakeBlade(FBattleMove& Move,UAnimSequence* Sequence,UBattleCharacterData* Data,float SourceStart)
    {
        if (!Sequence || Move.Windows.IsEmpty()) return;
        FAnimPoseEvaluationOptions Options;
        Options.EvaluationType=EAnimDataEvalType::Raw;
        Options.bExtractRootMotion=true;
        Options.bIncorporateRootMotionIntoPose=false;
        Options.OptionalSkeletalMesh=Data->Mesh;
        Move.Blade.Reset();
        const int32 Frames=FMath::CeilToInt(Move.Duration*120.f);
        for (int32 I=0;I<=Frames;++I)
        {
            FBattleBladeSample Sample; Sample.Time=FMath::Min(float(I)/120.f,Move.Duration);
            FAnimPose Pose;
            UAnimPoseExtensions::GetAnimPoseAtTime(Sequence,SourceStart+Sample.Time,Options,Pose);
            Sample.Base=UAnimPoseExtensions::GetSocketPose(Pose,Data->BladeBase,EAnimPoseSpaces::World).GetTranslation();
            Sample.Tip=UAnimPoseExtensions::GetSocketPose(Pose,Data->BladeTip,EAnimPoseSpaces::World).GetTranslation();
            Move.Blade.Add(Sample);
        }
        for (const FBattleWindow& Window:Move.Windows)
        {
            const int32 Middle=FMath::Clamp(FMath::RoundToInt((Window.Start+Window.End)*60.f),0,Move.Blade.Num()-1);
            const FBattleBladeSample& Sample=Move.Blade[Middle];
            if ((Sample.Base-Sample.Tip).Size()<10.f) Fail(TEXT("Invalid active blade sockets on ")+Data->GetName()+TEXT("/")+Move.Id.ToString());
        }
    }
    void AddTrails(FBattleMove& Move,UBattleCharacterData* Data,const FString& TrailPath)
    {
        UParticleSystem* P=LoadObject<UParticleSystem>(nullptr,*TrailPath);
        if (!P || !Move.Montage) return;
        for (const FBattleWindow& W:Move.Windows)
        {
            UAnimNotifyState_Trail* Trail=NewObject<UAnimNotifyState_Trail>(Move.Montage,NAME_None,RF_Transactional);
            Trail->PSTemplate=P; Trail->FirstSocketName=Data->BladeBase; Trail->SecondSocketName=Data->BladeTip;
            FAnimNotifyEvent& E=Move.Montage->Notifies.AddDefaulted_GetRef();
            E.NotifyStateClass=Trail; E.NotifyName=TEXT("BattleBladeTrail"); E.Link(Move.Montage,W.Start); E.SetDuration(W.End-W.Start); E.EndLink.Link(Move.Montage,W.End);
        }
        Move.Montage->RefreshCacheData(); Track(Move.Montage);
    }
    template<class T> T* Node(UEdGraph* Graph,int32 X,int32 Y)
    {
        FGraphNodeCreator<T> Creator(*Graph); T* N=Creator.CreateNode(); N->NodePosX=X; N->NodePosY=Y; Creator.Finalize(); return N;
    }
    void Wire(UEdGraph* G,UEdGraphNode* A,const TCHAR* Output,UEdGraphNode* B,const TCHAR* Input)
    {
        UEdGraphPin* P=A->FindPin(Output); UEdGraphPin* Q=B->FindPin(Input);
        if (!P || !Q || !G->GetSchema()->TryCreateConnection(P,Q)) Fail(FString::Printf(TEXT("Anim graph link failed: %s.%s -> %s.%s"),*A->GetClass()->GetName(),Output,*B->GetClass()->GetName(),Input));
    }
    UK2Node_VariableGet* Variable(UEdGraph* G,FName Name,int32 X,int32 Y)
    {
        FGraphNodeCreator<UK2Node_VariableGet> Creator(*G); UK2Node_VariableGet* N=Creator.CreateNode();
        N->VariableReference.SetSelfMember(Name); N->NodePosX=X; N->NodePosY=Y; Creator.Finalize(); return N;
    }
    UAnimBlueprint* AnimBlueprint(UBattleCharacterData* Data,const FString& Role)
    {
        const FString Name=TEXT("ABP_")+Role,Folder=Base+TEXT("/AnimationBlueprints");
        UAnimBlueprint* BP=LoadObject<UAnimBlueprint>(nullptr,*(Folder+TEXT("/")+Name));
        if (!BP)
        {
            UAnimBlueprintFactory* Factory=NewObject<UAnimBlueprintFactory>(); Factory->TargetSkeleton=Data->Mesh->GetSkeleton(); Factory->ParentClass=UBattleAnimInstance::StaticClass();
            BP=Cast<UAnimBlueprint>(Tools().CreateAsset(Name,Folder,UAnimBlueprint::StaticClass(),Factory));
        }
        if (!BP) { Fail(TEXT("Could not create ")+Name); return nullptr; }
        BP->TargetSkeleton=Data->Mesh->GetSkeleton(); BP->SetPreviewMesh(Data->Mesh);
        UEdGraph* Graph=nullptr;
        for (UEdGraph* G:BP->FunctionGraphs) if (G->GetFName()==FName("AnimGraph")) Graph=G;
        if (!Graph) { Fail(TEXT("Missing AnimGraph ")+Name); return nullptr; }
        TArray<UEdGraphNode*> Old=Graph->Nodes;
        for (UEdGraphNode* N:Old) Graph->RemoveNode(N);
        UAnimGraphNode_Root* Root=Node<UAnimGraphNode_Root>(Graph,600,0);
        UAnimGraphNode_Slot* Slot=Node<UAnimGraphNode_Slot>(Graph,340,0); Slot->Node.SlotName=TEXT("DefaultSlot");
        UAnimGraphNode_BlendSpacePlayer* Locomotion=Node<UAnimGraphNode_BlendSpacePlayer>(Graph,-460,-80);
        Locomotion->SetAnimationAsset(Data->Locomotion); Locomotion->ReconstructNode();
        UAnimGraphNode_SequencePlayer* Guard=Node<UAnimGraphNode_SequencePlayer>(Graph,-460,170);
        Guard->SetAnimationAsset(Data->Guard); Guard->ReconstructNode();
        UAnimGraphNode_LayeredBoneBlend* Layer=Node<UAnimGraphNode_LayeredBoneBlend>(Graph,0,0);
        if (Layer->Node.BlendPoses.IsEmpty()) Layer->Node.AddPose();
        Layer->Node.LayerSetup.SetNum(1);
        FBranchFilter Filter; Filter.BoneName=TEXT("Spine"); Filter.BlendDepth=2;
        if (Data->Mesh->GetRefSkeleton().FindBoneIndex(Filter.BoneName)==INDEX_NONE) Filter.BoneName=TEXT("Spine1");
        Layer->Node.LayerSetup[0].BranchFilters={Filter};
        Layer->ReconstructNode();
        UK2Node_VariableGet* Right=Variable(Graph,TEXT("RightSpeed"),-800,-130);
        UK2Node_VariableGet* Forward=Variable(Graph,TEXT("ForwardSpeed"),-800,-40);
        UK2Node_VariableGet* GuardAlpha=Variable(Graph,TEXT("GuardAlpha"),-330,400);
        Wire(Graph,Right,TEXT("RightSpeed"),Locomotion,TEXT("X")); Wire(Graph,Forward,TEXT("ForwardSpeed"),Locomotion,TEXT("Y"));
        Wire(Graph,Locomotion,TEXT("Pose"),Layer,TEXT("BasePose")); Wire(Graph,Guard,TEXT("Pose"),Layer,TEXT("BlendPoses_0"));
        Wire(Graph,GuardAlpha,TEXT("GuardAlpha"),Layer,TEXT("BlendWeights_0"));
        Wire(Graph,Layer,TEXT("Pose"),Slot,TEXT("Source")); Wire(Graph,Slot,TEXT("Pose"),Root,TEXT("Result"));
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
        if (BP->Status==BS_Error) Fail(TEXT("Anim blueprint compile failed: ")+Name);
        Track(BP); return BP;
    }
    UBlueprint* Blueprint(UClass* Parent,const FString& Name)
    {
        const FString Path=Base+TEXT("/Blueprints/")+Name;
        UBlueprint* BP=LoadObject<UBlueprint>(nullptr,*Path);
        if (!BP) BP=FKismetEditorUtilities::CreateBlueprint(Parent,CreatePackage(*Path),FName(*Name),BPTYPE_Normal,UBlueprint::StaticClass(),UBlueprintGeneratedClass::StaticClass(),FName("BattleBuilder"));
        if (!BP) { Fail(TEXT("Blueprint failed ")+Name); return nullptr; }
        FKismetEditorUtilities::CompileBlueprint(BP); Track(BP); return BP;
    }

    UMaterial* Material(const FString& Id,const FLinearColor& Color,float Roughness=.8f)
    {
        UMaterial* M=LoadObject<UMaterial>(nullptr,*(Base+TEXT("/Materials/M_")+Id));
        if (M) return M;
        M=Asset<UMaterial>(Base+TEXT("/Materials/M_")+Id);
        UMaterialExpressionVectorParameter* Tint=NewObject<UMaterialExpressionVectorParameter>(M);
        Tint->ParameterName=TEXT("Tint"); Tint->DefaultValue=Color;
        M->GetExpressionCollection().AddExpression(Tint);
        M->GetEditorOnlyData()->BaseColor.Connect(0,Tint);
        UMaterialExpressionScalarParameter* R=NewObject<UMaterialExpressionScalarParameter>(M);
        R->ParameterName=TEXT("Roughness"); R->DefaultValue=Roughness;
        M->GetExpressionCollection().AddExpression(R);
        M->GetEditorOnlyData()->Roughness.Connect(0,R);
        M->PostEditChange(); Track(M); return M;
    }

    AStaticMeshActor* Box(UWorld* World,const FString& Label,FVector Position,FVector Size,UMaterialInterface* Material,bool Collision=true)
    {
        AStaticMeshActor* A=World->SpawnActor<AStaticMeshActor>();
        A->SetActorLabel(Label);
        UStaticMeshComponent* C=A->GetStaticMeshComponent();
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        C->SetMaterial(0,Material);
        C->SetCollisionProfileName(Collision?TEXT("BlockAll"):TEXT("NoCollision"));
        C->SetCanEverAffectNavigation(Collision);
        A->SetActorLocation(Position); A->SetActorScale3D(Size/100.f);
        return A;
    }

    void BuildArena(TSubclassOf<AGameModeBase> GameMode)
    {
        UWorld* W=UEditorLoadingAndSavingUtils::NewBlankMap(false);
        if (!W) { Fail(TEXT("Cannot create battle world")); return; }
        W->GetWorldSettings()->DefaultGameMode=GameMode;
        UMaterial* Wood=Material(TEXT("DojoWood"),FLinearColor(.19f,.105f,.047f,1.f));
        bool bMaterialRecompile=false; Wood->SetMaterialUsage(bMaterialRecompile,MATUSAGE_InstancedStaticMeshes); Track(Wood);
        UMaterial* Dark=Material(TEXT("CharcoalWood"),FLinearColor(.055f,.038f,.026f,1.f));
        UMaterial* Stone=Material(TEXT("CourtyardStone"),FLinearColor(.16f,.18f,.185f,1.f));
        UMaterial* Red=Material(TEXT("Vermilion"),FLinearColor(.31f,.035f,.018f,1.f));
        UMaterial* Gold=Material(TEXT("Brass"),FLinearColor(.42f,.28f,.095f,1.f),.4f);
        Box(W,TEXT("Dojo | continuous collision floor"),FVector(0,0,-23),FVector(2640,2640,40),Dark);
        AActor* Planks=W->SpawnActor<AActor>(); Planks->SetActorLabel(TEXT("Dojo | timber floorboards"));
        UInstancedStaticMeshComponent* Boards=NewObject<UInstancedStaticMeshComponent>(Planks,TEXT("Boards"));
        Planks->SetRootComponent(Boards); Planks->AddInstanceComponent(Boards);
        Boards->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        Boards->SetMaterial(0,Wood); Boards->SetCollisionEnabled(ECollisionEnabled::NoCollision); Boards->SetCanEverAffectNavigation(false); Boards->RegisterComponent();
        for (int32 Row=0;Row<52;++Row) for (int32 Col=0;Col<8;++Col)
        {
            const FVector P(-1137.5f+Col*325.f,-1275.f+Row*50.f,0.f);
            Boards->AddInstance(FTransform(FRotator::ZeroRotator,P,FVector(3.23f,.484f,.05f)));
        }
        Box(W,TEXT("Exterior | stone court"),FVector(0,0,-75),FVector(6500,6500,80),Stone,false);
        for (int32 Side=0;Side<4;++Side)
        {
            const bool XSide=Side<2; const float Sign=Side%2?1.f:-1.f;
            const FVector Center=XSide?FVector(Sign*1300.f,0,65):FVector(0,Sign*1300.f,65);
            Box(W,FString::Printf(TEXT("Dojo | railing %d"),Side),Center,XSide?FVector(17,2590,18):FVector(2590,17,18),Dark);
            Box(W,FString::Printf(TEXT("Dojo | lower rail %d"),Side),Center-FVector(0,0,38),XSide?FVector(12,2590,10):FVector(2590,12,10),Dark);
            AStaticMeshActor* Boundary=Box(W,FString::Printf(TEXT("Collision | boundary %d"),Side),Center+FVector(0,0,185),XSide?FVector(20,2680,500):FVector(2680,20,500),Dark);
            Boundary->SetActorHiddenInGame(true); Boundary->GetStaticMeshComponent()->SetVisibility(false);
            for (int32 I=0;I<=8;++I)
            {
                const FVector P=XSide?FVector(Sign*1300.f,-1300.f+I*325.f,50):FVector(-1300.f+I*325.f,Sign*1300.f,50);
                Box(W,FString::Printf(TEXT("Dojo | post %d %d"),Side,I),P,FVector(28,28,105),Dark);
                Box(W,FString::Printf(TEXT("Dojo | post cap %d %d"),Side,I),P+FVector(0,0,57),FVector(34,34,9),Gold,false);
            }
        }
        for (float Y:{-1450.f,1450.f})
        {
            Box(W,TEXT("Gate | left column"),FVector(-440,Y,240),FVector(50,50,480),Red,false);
            Box(W,TEXT("Gate | right column"),FVector(440,Y,240),FVector(50,50,480),Red,false);
            Box(W,TEXT("Gate | lintel"),FVector(0,Y,445),FVector(1020,68,46),Dark,false);
            Box(W,TEXT("Gate | upper beam"),FVector(0,Y,490),FVector(1120,105,32),Dark,false);
        }
        APlayerStart* Start=W->SpawnActor<APlayerStart>(FVector(-440,0,98),FRotator::ZeroRotator);
        Start->SetActorLabel(TEXT("Wolf | player start"));
        ADirectionalLight* Sun=W->SpawnActor<ADirectionalLight>(); Sun->SetActorLabel(TEXT("Lighting | warm key")); Sun->SetActorRotation(FRotator(-48,-35,0));
        UDirectionalLightComponent* SunC=CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent());
        SunC->SetMobility(EComponentMobility::Movable); SunC->SetIntensity(5.f); SunC->SetLightColor(FLinearColor(1.f,.88f,.70f)); SunC->bAtmosphereSunLight=true;
        ASkyAtmosphere* Sky=W->SpawnActor<ASkyAtmosphere>(); Sky->SetActorLabel(TEXT("Lighting | atmosphere"));
        ASkyLight* Ambient=W->SpawnActor<ASkyLight>(); Ambient->SetActorLabel(TEXT("Lighting | skylight"));
        Ambient->GetLightComponent()->SetMobility(EComponentMobility::Movable); Ambient->GetLightComponent()->SetIntensity(.9f); Ambient->GetLightComponent()->bRealTimeCapture=true;
        AExponentialHeightFog* Fog=W->SpawnActor<AExponentialHeightFog>(); Fog->SetActorLabel(TEXT("Atmosphere | distant haze")); Fog->GetComponent()->SetFogDensity(.012f); Fog->GetComponent()->SetFogInscatteringColor(FLinearColor(.26f,.32f,.37f));
        APostProcessVolume* PP=W->SpawnActor<APostProcessVolume>(); PP->SetActorLabel(TEXT("Camera | combat exposure")); PP->bUnbound=true;
        PP->Settings.bOverride_AutoExposureMethod=true; PP->Settings.AutoExposureMethod=EAutoExposureMethod::AEM_Manual;
        PP->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure=true; PP->Settings.AutoExposureApplyPhysicalCameraExposure=false;
        PP->Settings.bOverride_AutoExposureBias=true; PP->Settings.AutoExposureBias=-.6f;
        PP->Settings.bOverride_MotionBlurAmount=true; PP->Settings.MotionBlurAmount=0.f;
        PP->Settings.bOverride_VignetteIntensity=true; PP->Settings.VignetteIntensity=.28f;
        ANavMeshBoundsVolume* Nav=W->SpawnActor<ANavMeshBoundsVolume>(); Nav->SetActorLabel(TEXT("Navigation | dojo"));
        UCubeBuilder* Cube=NewObject<UCubeBuilder>(Nav); Cube->X=2550.f; Cube->Y=2550.f; Cube->Z=400.f;
        UActorFactory::CreateBrushForVolumeActor(Nav,Cube);
        Nav->SetActorLocation(FVector(0,0,120));
        if (UNavigationSystemV1* NS=FNavigationSystem::GetCurrent<UNavigationSystemV1>(W))
        {
            // NewBlankMap has completed synchronously in this builder.
            NS->RemoveNavigationBuildLock(ENavigationBuildLock::AsyncLoadLock);
            W->UpdateWorldComponents(false,false);
            NS->OnWorldInitDone(FNavigationSystemRunMode::EditorMode);
            NS->OnNavigationBoundsUpdated(Nav); NS->Tick(0.f); NS->Build();
            UE_LOG(LogTemp,Display,TEXT("BATTLE_NAV Bounds=%s"),*Nav->GetComponentsBoundingBox(true).ToString());
            FNavLocation Projected;
            if (!NS->ProjectPointToNavigation(FVector(0,0,20),Projected,FVector(80,80,120))) Fail(TEXT("Arena navigation has no walkable tile at center"));
        }
        SaveAll();
        const FString MapFile=FPackageName::LongPackageNameToFilename(Base+TEXT("/L_Genichiro_Battle"),FPackageName::GetMapPackageExtension());
        W->EditorViews.SetNum(FMath::Max(W->EditorViews.Num(),int32(LVT_Perspective)+1));
        W->EditorViews[int32(LVT_Perspective)]=FLevelViewportInfo(FVector(-1800,-1800,1300),FRotator(-25,45,0),2048.f);
        if (GEditor)
        {
            for (FLevelEditorViewportClient* V:GEditor->GetLevelViewportClients())
                if (V && V->IsPerspective()) { V->SetViewLocation(FVector(-1800,-1800,1300)); V->SetViewRotation(FRotator(-25,45,0)); }
        }
        if (!FEditorFileUtils::SaveLevel(W->PersistentLevel,*MapFile)) Fail(TEXT("Could not save battle map"));
    }
}

bool UBattleAssetBuilder::BuildBattleAssets(const FString& ManifestFilename)
{
    using namespace BattleBuild;
    Errors.Reset(); AnimationAudit.Reset(); Dirty.Reset(); GameplaySkeletons.Reset();
    FString Json;
    if (!FFileHelper::LoadFileToString(Json,*ManifestFilename)) { Fail(TEXT("Cannot read manifest ")+ManifestFilename); return false; }
    TSharedPtr<FJsonObject> Root;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Root) || !Root) { Fail(TEXT("Invalid manifest JSON")); return false; }
    TMap<FString,UBattleCharacterData*> Characters;
    for (const TSharedPtr<FJsonValue>& Value:Root->GetArrayField(TEXT("characters")))
    {
        const TSharedPtr<FJsonObject> Spec=Value->AsObject();
        const FString Role=String(Spec,TEXT("id"));
        UE_LOG(LogTemp,Display,TEXT("BATTLE_BUILD_CHARACTER %s"),*Role);
        UBattleCharacterData* Data=Asset<UBattleCharacterData>(Base+TEXT("/Data/DA_")+Role);
        Data->Mesh=LoadObject<USkeletalMesh>(nullptr,*String(Spec,TEXT("mesh")));
        if (!Data->Mesh) { Fail(TEXT("Missing mesh for ")+Role); continue; }
        const FVector MeshRootScale=Data->Mesh->GetRefSkeleton().GetRefBonePose()[0].GetScale3D();
        const FVector SkeletonRootScale=Data->Mesh->GetSkeleton()->GetReferenceSkeleton().GetRefBonePose()[0].GetScale3D();
        if (!MeshRootScale.Equals(SkeletonRootScale,.001f))
        {
            const FString Folder=Base+TEXT("/Characters"), MeshName=TEXT("SK_")+Role+TEXT("_Battle"), SkeletonName=TEXT("SKEL_")+Role+TEXT("_Battle");
            USkeletalMesh* SourceMesh=Data->Mesh;
            USkeleton* Skeleton=LoadObject<USkeleton>(nullptr,*(Folder+TEXT("/")+SkeletonName));
            if (!Skeleton) Skeleton=Cast<USkeleton>(Tools().DuplicateAsset(SkeletonName,Folder,SourceMesh->GetSkeleton()));
            USkeletalMesh* Mesh=LoadObject<USkeletalMesh>(nullptr,*(Folder+TEXT("/")+MeshName));
            if (!Mesh) Mesh=Cast<USkeletalMesh>(Tools().DuplicateAsset(MeshName,Folder,SourceMesh));
            if (!Skeleton || !Mesh) { Fail(TEXT("Cannot create normalized battle skeleton ")+Role); continue; }
            Skeleton->UpdateReferencePoseFromMesh(SourceMesh);
            Mesh->SetSkeleton(Skeleton); Skeleton->SetPreviewMesh(Mesh);
            Track(Skeleton); Track(Mesh); Data->Mesh=Mesh;
        }
        GameplaySkeletons.Add(Role,Data->Mesh->GetSkeleton());
        Data->DisplayName=FText::FromString(String(Spec,TEXT("display_name")));
        Data->MaxHealth=Number(Spec,TEXT("health"),100); Data->MaxPosture=Number(Spec,TEXT("posture"),100);
        Data->PostureRecovery=Number(Spec,TEXT("recovery"),13); Data->WalkSpeed=Number(Spec,TEXT("speed"),380); Data->SprintSpeed=Number(Spec,TEXT("sprint_speed"),680);
        Data->MeshZ=Number(Spec,TEXT("mesh_z"),-92); Data->MeshYaw=-90.f;
        Data->BladeBase=FName(*String(Spec,TEXT("blade_base"),TEXT("BladeBase"))); Data->BladeTip=FName(*String(Spec,TEXT("blade_tip"),TEXT("BladeTip")));
        const FString SwordPath=String(Spec,TEXT("sword"));
        Data->Sword=SwordPath.IsEmpty()?nullptr:LoadObject<UStaticMesh>(nullptr,*SwordPath);
        if (Role!=TEXT("Wolf"))
        {
            UPhysicsAsset* Physics=Asset<UPhysicsAsset>(Base+TEXT("/Physics/PHYS_")+Role);
            if (Physics->SkeletalBodySetups.IsEmpty())
            {
                FPhysAssetCreateParams Params; Params.MinBoneSize=25.f;
                FText Error;
                if (!FPhysicsAssetUtils::CreateFromSkeletalMesh(Physics,Data->Mesh,Params,Error,false,false)) Fail(Error.ToString());
                Track(Physics);
            }
            Data->DeathPhysics=Physics;
        }
        Data->DeflectSound=LoadObject<USoundBase>(nullptr,*String(Spec,TEXT("deflect_sound")));
        Data->HitSound=LoadObject<USoundBase>(nullptr,*String(Spec,TEXT("hit_sound")));
        Data->PerilousSound=LoadObject<USoundBase>(nullptr,*String(Spec,TEXT("perilous_sound")));
        Data->ClashEffect=LoadObject<UNiagaraSystem>(nullptr,*String(Spec,TEXT("clash_effect")));
        Data->LightningEffect=LoadObject<UNiagaraSystem>(nullptr,*String(Spec,TEXT("lightning_effect")));
        UBlendSpace* Blend=Asset<UBlendSpace>(Base+TEXT("/AnimationBlueprints/BS_")+Role);
        Blend->SetSkeleton(Data->Mesh->GetSkeleton()); Blend->SetPreviewMesh(Data->Mesh);
        FStructProperty* ParamProperty=FindFProperty<FStructProperty>(UBlendSpace::StaticClass(),TEXT("BlendParameters"));
        for (int32 Axis=0;Axis<2;++Axis)
        {
            FBlendParameter* P=ParamProperty->ContainerPtrToValuePtr<FBlendParameter>(Blend,Axis);
            P->DisplayName=Axis==0?TEXT("RightSpeed"):TEXT("ForwardSpeed"); P->Min=-680.f; P->Max=680.f; P->GridNum=8;
        }
        // Remove only generated blend samples; original sequences and skeletons are untouched.
        while (Blend->GetNumberOfBlendSamples()>0) Blend->DeleteSample(Blend->GetNumberOfBlendSamples()-1);
        int32 Index=0;
        for (const TSharedPtr<FJsonValue>& L:Spec->GetArrayField(TEXT("locomotion")))
        {
            const TSharedPtr<FJsonObject> P=L->AsObject();
            UAnimSequence* Seq=PrepareSequence(String(P,TEXT("source")),Role,FString::Printf(TEXT("Locomotion_%02d"),Index++),false);
            if (Seq)
            {
                Blend->AddSample(Seq,FVector(Number(P,TEXT("right")),Number(P,TEXT("forward")),0));
            }
        }
        Blend->ValidateSampleData(); Blend->ResampleData(); Blend->PostEditChange(); Track(Blend); Data->Locomotion=Blend;
        Data->Guard=PrepareSequence(String(Spec,TEXT("guard")),Role,TEXT("GuardPose"),false);
        Data->Moves.Reset();
        for (const TSharedPtr<FJsonValue>& MV:Spec->GetArrayField(TEXT("moves")))
        {
            const TSharedPtr<FJsonObject> MSpec=MV->AsObject();
            FBattleMove Move;
            Move.Id=FName(*String(MSpec,TEXT("id"))); Move.Source=String(MSpec,TEXT("source"));
            Move.State=static_cast<EBattleState>(StaticEnum<EBattleState>()->GetValueByNameString(String(MSpec,TEXT("state"),TEXT("Attacking"))));
            Move.Attack=static_cast<EBattleAttack>(StaticEnum<EBattleAttack>()->GetValueByNameString(String(MSpec,TEXT("attack"),TEXT("Slash"))));
            Move.Damage=Number(MSpec,TEXT("damage"),20); Move.Posture=Number(MSpec,TEXT("posture"),16); Move.PlayRate=Number(MSpec,TEXT("rate"),1);
            Move.bUsesRootMotion=Boolean(MSpec,TEXT("root_motion"),true);
            Move.bInterruptible=Boolean(MSpec,TEXT("interruptible"),true);
            Move.JumpAt=Number(MSpec,TEXT("jump_at"),-1); Move.bJumpAttack=Move.JumpAt>=0.f;
            Move.EffectAt=Number(MSpec,TEXT("effect_at"),-1);
            Move.InvulnerableStart=Number(MSpec,TEXT("invulnerable_start"),-1); Move.InvulnerableEnd=Number(MSpec,TEXT("invulnerable_end"),-1);
            UAnimSequence* Sequence=PrepareSequence(Move.Source,Role,Move.Id.ToString(),Move.bUsesRootMotion,Number(MSpec,TEXT("root_scale"),1));
            if (!Sequence) continue;
            const float Start=Number(MSpec,TEXT("source_start"),0), End=FMath::Min(float(Number(MSpec,TEXT("source_end"),Sequence->GetPlayLength())),Sequence->GetPlayLength());
            Move.Duration=End-Start; Move.CancelAt=Number(MSpec,TEXT("cancel_at"),Move.Duration); Move.BufferAt=Number(MSpec,TEXT("buffer_at"),FMath::Max(0.f,Move.CancelAt-.15f)); Move.TurnUntil=Number(MSpec,TEXT("turn_until"),.2f);
            Move.Montage=Montage(Sequence,Role,Move.Id.ToString(),Start,End,Boolean(MSpec,TEXT("hold_pose"),false));
            const TArray<TSharedPtr<FJsonValue>>* Windows;
            if (MSpec->TryGetArrayField(TEXT("windows"),Windows))
                for (const auto& WV:*Windows) { FBattleWindow W; W.Start=Number(WV->AsObject(),TEXT("start")); W.End=Number(WV->AsObject(),TEXT("end")); Move.Windows.Add(W); }
            const TArray<TSharedPtr<FJsonValue>>* Projectiles;
            if (MSpec->TryGetArrayField(TEXT("projectiles"),Projectiles)) for (const auto& T:*Projectiles) Move.Projectiles.Add(T->AsNumber());
            const TArray<TSharedPtr<FJsonValue>>* Cues;
            if (MSpec->TryGetArrayField(TEXT("cues"),Cues))
                for (const auto& CV:*Cues)
                {
                    const auto CS=CV->AsObject(); FBattleCue C; C.Time=Number(CS,TEXT("time")); C.Socket=FName(*String(CS,TEXT("socket")));
                    const FString S=String(CS,TEXT("sound")), E=String(CS,TEXT("effect"));
                    if (!S.IsEmpty()) C.Sound=LoadObject<USoundBase>(nullptr,*S);
                    if (!E.IsEmpty()) C.Effect=LoadObject<UNiagaraSystem>(nullptr,*E);
                    Move.Cues.Add(C);
                }
            BakeBlade(Move,Sequence,Data,Start);
            const FString TrailPath=String(Spec,TEXT("trail")); if (!TrailPath.IsEmpty()) AddTrails(Move,Data,TrailPath);
            Data->Moves.Add(Move.Id,Move);
        }
        Data->Patterns.Reset();
        const TArray<TSharedPtr<FJsonValue>>* Patterns;
        if (Spec->TryGetArrayField(TEXT("patterns"),Patterns))
            for (const auto& PV:*Patterns)
            {
                const auto PS=PV->AsObject(); FBattlePattern P;
                P.Id=FName(*String(PS,TEXT("id"))); P.MinDistance=Number(PS,TEXT("min_distance"),0); P.MaxDistance=Number(PS,TEXT("max_distance"),500);
                P.Weight=Number(PS,TEXT("weight"),10); P.Cooldown=Number(PS,TEXT("cooldown"),3); P.MinPhase=Number(PS,TEXT("min_phase"),0); P.MaxPhase=Number(PS,TEXT("max_phase"),2);
                for (const auto& Id:PS->GetArrayField(TEXT("moves"))) P.Moves.Add(FName(*Id->AsString()));
                Data->Patterns.Add(P);
            }
        if (UAnimBlueprint* ABP=AnimBlueprint(Data,Role)) Data->AnimationClass=ABP->GeneratedClass;
        Track(Data); Characters.Add(Role,Data);
        UE_LOG(LogTemp,Display,TEXT("BATTLE_CHARACTER_READY %s Moves=%d Patterns=%d"),*Role,Data->Moves.Num(),Data->Patterns.Num());
    }
    if (Characters.Num()!=3 || !Errors.IsEmpty()) { SaveAll(); return false; }

    UInputMappingContext* Mapping=Asset<UInputMappingContext>(Base+TEXT("/Input/IMC_Battle")); Mapping->UnmapAll();
    TMap<FName,UInputAction*> Actions;
    for (const FName Id:{FName("Move"),FName("Look"),FName("Attack"),FName("Guard"),FName("Dodge"),FName("Jump"),FName("Heal"),FName("Lock"),FName("Pause")})
    {
        UInputAction* Action=Asset<UInputAction>(Base+TEXT("/Input/IA_")+Id.ToString());
        Action->ValueType=(Id==FName("Move") || Id==FName("Look"))?EInputActionValueType::Axis2D:EInputActionValueType::Boolean;
        Action->bTriggerWhenPaused=Id==FName("Pause"); Actions.Add(Id,Action); Track(Action);
    }
    auto Map=[&](const TCHAR* Id,FKey Key,bool Negate=false,bool Swizzle=false)
    {
        FEnhancedActionKeyMapping& M=Mapping->MapKey(Actions[Id],Key);
        if (Negate) M.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
        if (Swizzle) { UInputModifierSwizzleAxis* S=NewObject<UInputModifierSwizzleAxis>(Mapping); S->Order=EInputAxisSwizzle::YXZ; M.Modifiers.Add(S); }
    };
    Map(TEXT("Move"),EKeys::W,false,true); Map(TEXT("Move"),EKeys::S,true,true); Map(TEXT("Move"),EKeys::D); Map(TEXT("Move"),EKeys::A,true);
    Map(TEXT("Look"),EKeys::MouseX); Map(TEXT("Look"),EKeys::MouseY,true,true);
    Map(TEXT("Attack"),EKeys::LeftMouseButton); Map(TEXT("Guard"),EKeys::RightMouseButton); Map(TEXT("Dodge"),EKeys::LeftShift);
    Map(TEXT("Jump"),EKeys::SpaceBar); Map(TEXT("Heal"),EKeys::R); Map(TEXT("Lock"),EKeys::MiddleMouseButton); Map(TEXT("Pause"),EKeys::Escape);
    Track(Mapping);
    UBlueprint* WolfBP=Blueprint(ABattleCharacter::StaticClass(),TEXT("BP_Wolf"));
    UBlueprint* BossBP=Blueprint(ABattleCharacter::StaticClass(),TEXT("BP_Genichiro"));
    for (UBlueprint* BP:{WolfBP,BossBP})
    {
        if (!BP) continue;
        ABattleCharacter* C=CastChecked<ABattleCharacter>(BP->GeneratedClass->GetDefaultObject());
        C->bBoss=BP==BossBP; C->CharacterData=Characters[C->bBoss?TEXT("Armored"):TEXT("Wolf")];
        C->Brain->bEnabled=C->bBoss;
        C->GetMesh()->SetSkeletalMesh(C->CharacterData->Mesh); C->GetMesh()->SetAnimInstanceClass(C->CharacterData->AnimationClass);
        if (!C->bBoss)
        {
            C->InputMapping=Mapping; C->MoveAction=Actions["Move"]; C->LookAction=Actions["Look"]; C->AttackAction=Actions["Attack"]; C->GuardAction=Actions["Guard"]; C->DodgeAction=Actions["Dodge"]; C->JumpAction=Actions["Jump"]; C->HealAction=Actions["Heal"]; C->LockAction=Actions["Lock"];
            C->AutoPossessAI=EAutoPossessAI::Disabled;
        }
        FBlueprintEditorUtils::MarkBlueprintAsModified(BP); Track(BP);
    }
    UBlueprint* PCBP=Blueprint(ABattlePlayerController::StaticClass(),TEXT("BP_BattleController"));
    ABattlePlayerController* PC=CastChecked<ABattlePlayerController>(PCBP->GeneratedClass->GetDefaultObject()); PC->PauseAction=Actions["Pause"];
    const FString HUDPath=Base+TEXT("/UI/WBP_BattleHUD");
    UWidgetBlueprint* HUD=LoadObject<UWidgetBlueprint>(nullptr,*HUDPath);
    if (!HUD)
    {
        UWidgetBlueprintFactory* Factory=NewObject<UWidgetBlueprintFactory>(); Factory->ParentClass=UBattleHUDWidget::StaticClass();
        HUD=Cast<UWidgetBlueprint>(Tools().CreateAsset(TEXT("WBP_BattleHUD"),Base+TEXT("/UI"),UWidgetBlueprint::StaticClass(),Factory));
    }
    if (HUD) { FKismetEditorUtilities::CompileBlueprint(HUD); PC->HUDClass=HUD->GeneratedClass; Track(HUD); }
    Track(PCBP);
    UBlueprint* GMBP=Blueprint(ABattleGameMode::StaticClass(),TEXT("BP_BattleGameMode"));
    ABattleGameMode* GM=CastChecked<ABattleGameMode>(GMBP->GeneratedClass->GetDefaultObject());
    GM->DefaultPawnClass=WolfBP->GeneratedClass; GM->BossClass=BossBP->GeneratedClass; GM->PlayerControllerClass=PCBP->GeneratedClass; GM->TomoeData=Characters["Tomoe"];
    Track(GMBP); SaveAll();
    if (Errors.IsEmpty()) BuildArena(TSubclassOf<AGameModeBase>(GMBP->GeneratedClass.Get()));
    TSharedPtr<FJsonObject> Audit=MakeShared<FJsonObject>(); Audit->SetArrayField(TEXT("animations"),AnimationAudit);
    TArray<TSharedPtr<FJsonValue>> ErrorValues; for (const FString& E:Errors) ErrorValues.Add(MakeShared<FJsonValueString>(E)); Audit->SetArrayField(TEXT("errors"),ErrorValues);
    FString Output; FJsonSerializer::Serialize(Audit.ToSharedRef(),TJsonWriterFactory<>::Create(&Output));
    FFileHelper::SaveStringToFile(Output,*(FPaths::ProjectSavedDir()/TEXT("Battle/asset_build.json")));
    UE_LOG(LogTemp,Display,TEXT("BATTLE_BUILD_COMPLETE Animations=%d Errors=%d"),AnimationAudit.Num(),Errors.Num());
    return Errors.IsEmpty();
}

FString UBattleAssetBuilder::ValidateBattleAssets()
{
    using namespace BattleBuild;
    TArray<FString> Problems;
    TArray<TSharedPtr<FJsonValue>> RootDiagnostics;
    int32 Moves=0,Windows=0,Samples=0;
    for (const TCHAR* Role:{TEXT("Wolf"),TEXT("Armored"),TEXT("Tomoe")})
    {
        UBattleCharacterData* Data=LoadObject<UBattleCharacterData>(nullptr,*(Base+TEXT("/Data/DA_")+Role));
        if (!Data) { Problems.Add(FString(TEXT("Missing data "))+Role); continue; }
        if (!Data->Mesh || !Data->AnimationClass || !Data->Locomotion) Problems.Add(FString(TEXT("Missing presentation "))+Role);
        for (const auto& Pair:Data->Moves)
        {
            const FBattleMove& M=Pair.Value; ++Moves; Windows+=M.Windows.Num(); Samples+=M.Blade.Num();
            if (M.Id==FName("Slash1") || M.Id==FName("DoubleCut"))
            {
                UAnimSequence* S=Cast<UAnimSequence>(M.Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference());
                if (S)
                {
                    TSharedPtr<FJsonObject> D=MakeShared<FJsonObject>();
                    D->SetStringField(TEXT("role"),Role);
                    D->SetStringField(TEXT("mesh_ref_root"),Data->Mesh->GetRefSkeleton().GetRefBonePose()[0].ToString());
                    D->SetStringField(TEXT("skeleton_ref_root"),S->GetSkeleton()->GetReferenceSkeleton().GetRefBonePose()[0].ToString());
                    D->SetStringField(TEXT("extracted_0_02"),S->ExtractRootMotionFromRange(0.,.2,FAnimExtractContext()).ToString());
                    RootDiagnostics.Add(MakeShared<FJsonValueObject>(D));
                }
            }
            if (!M.Montage || M.Duration<=0.f) Problems.Add(FString(Role)+TEXT(": invalid move ")+Pair.Key.ToString());
            for (const FBattleWindow& W:M.Windows) if (W.Start<0.f || W.End> M.Duration+.002f || W.End<=W.Start) Problems.Add(FString(Role)+TEXT(": window outside animation ")+Pair.Key.ToString());
            if (!M.Windows.IsEmpty() && M.Blade.Num()<2) Problems.Add(FString(Role)+TEXT(": missing blade samples ")+Pair.Key.ToString());
            if (M.Montage && M.Montage->GetSkeleton()!=Data->Mesh->GetSkeleton()) Problems.Add(FString(Role)+TEXT(": skeleton mismatch ")+Pair.Key.ToString());
        }
        for (const FBattlePattern& P:Data->Patterns) for (FName Id:P.Moves) if (!Data->Moves.Contains(Id)) Problems.Add(FString(Role)+TEXT(": missing pattern move ")+Id.ToString());
    }
    TSharedPtr<FJsonObject> Report=MakeShared<FJsonObject>(); Report->SetNumberField(TEXT("moves"),Moves); Report->SetNumberField(TEXT("windows"),Windows); Report->SetNumberField(TEXT("blade_samples"),Samples);
    Report->SetArrayField(TEXT("root_diagnostics"),RootDiagnostics);
    TArray<TSharedPtr<FJsonValue>> Values; for (const FString& E:Problems) Values.Add(MakeShared<FJsonValueString>(E)); Report->SetArrayField(TEXT("errors"),Values);
    FString Output; FJsonSerializer::Serialize(Report.ToSharedRef(),TJsonWriterFactory<>::Create(&Output)); return Output;
}
