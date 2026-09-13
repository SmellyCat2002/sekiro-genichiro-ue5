#include "BattleHUDWidget.h"
#include "BattleGameMode.h"
#include "BattleCharacter.h"
#include "BattleCombatComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "Styling/CoreStyle.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
    const FLinearColor Ivory(.89f,.84f,.72f,1.f);
    const FLinearColor Muted(.60f,.59f,.52f,1.f);
    UTextBlock* Text(UWidgetTree* Tree,const FString& Label,int32 Size,FLinearColor Color)
    {
        UTextBlock* T=Tree->ConstructWidget<UTextBlock>();
        T->SetText(FText::FromString(Label));
        T->SetFont(FCoreStyle::GetDefaultFontStyle("Regular",Size));
        T->SetColorAndOpacity(FSlateColor(Color));
        T->SetShadowOffset(FVector2D(1,2)); T->SetShadowColorAndOpacity(FLinearColor(0,0,0,.85f));
        T->SetVisibility(ESlateVisibility::HitTestInvisible);
        return T;
    }
    UCanvasPanelSlot* Place(UCanvasPanel* Canvas,UWidget* Widget,FVector2D Anchor,FVector2D Alignment,FVector2D Position,FVector2D Size)
    {
        UCanvasPanelSlot* S=Canvas->AddChildToCanvas(Widget);
        S->SetAnchors(FAnchors(Anchor.X,Anchor.Y)); S->SetAlignment(Alignment); S->SetPosition(Position); S->SetSize(Size);
        return S;
    }
    UProgressBar* Bar(UWidgetTree* Tree,FLinearColor Color)
    {
        UProgressBar* B=Tree->ConstructWidget<UProgressBar>();
        FProgressBarStyle Style;
        Style.BackgroundImage.DrawAs=ESlateBrushDrawType::Box;
        Style.BackgroundImage.TintColor=FSlateColor(FLinearColor(.015f,.012f,.01f,.88f));
        Style.FillImage.DrawAs=ESlateBrushDrawType::Box;
        Style.FillImage.TintColor=FSlateColor(FLinearColor::White);
        B->SetWidgetStyle(Style); B->SetFillColorAndOpacity(Color); B->SetPercent(1.f);
        B->SetVisibility(ESlateVisibility::HitTestInvisible);
        return B;
    }
    UButton* Button(UWidgetTree* Tree,UVerticalBox* Parent,const FString& Label)
    {
        UButton* B=Tree->ConstructWidget<UButton>();
        FButtonStyle Style;
        Style.Normal.DrawAs=Style.Hovered.DrawAs=Style.Pressed.DrawAs=ESlateBrushDrawType::Box;
        Style.Normal.TintColor=FSlateColor(FLinearColor(.12f,.105f,.085f,1));
        Style.Hovered.TintColor=FSlateColor(FLinearColor(.27f,.21f,.13f,1));
        Style.Pressed.TintColor=FSlateColor(FLinearColor(.38f,.25f,.12f,1));
        Style.NormalPadding=FMargin(20,11); Style.PressedPadding=FMargin(20,12);
        B->SetStyle(Style);
        UTextBlock* T=Text(Tree,Label,21,Ivory); T->SetJustification(ETextJustify::Center); B->AddChild(T);
        UVerticalBoxSlot* S=Parent->AddChildToVerticalBox(B); S->SetPadding(FMargin(0,5));
        return B;
    }
}

void UBattleHUDWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    UCanvasPanel* Root=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("BattleCanvas"));
    WidgetTree->RootWidget=Root;
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    BossName=Text(WidgetTree,TEXT("苇名弦一郎"),26,Ivory); BossName->SetJustification(ETextJustify::Center);
    Place(Root,BossName,FVector2D(.5,0),FVector2D(.5,0),FVector2D(0,36),FVector2D(800,38));
    BossHealth=Bar(WidgetTree,HealthColor);
    Place(Root,BossHealth,FVector2D(.5,0),FVector2D(.5,0),FVector2D(0,79),FVector2D(720,10));
    BossPosture=Bar(WidgetTree,PostureColor); BossPosture->SetBarFillType(EProgressBarFillType::FillFromCenter);
    Place(Root,BossPosture,FVector2D(.5,0),FVector2D(.5,0),FVector2D(0,101),FVector2D(530,8));
    Lives=Text(WidgetTree,TEXT("●   ●"),17,FLinearColor(.77,.17,.1,1));
    Place(Root,Lives,FVector2D(.5,0),FVector2D(.5,0),FVector2D(-322,50),FVector2D(90,26));

    UTextBlock* WolfLabel=Text(WidgetTree,TEXT("狼"),24,Ivory);
    Place(Root,WolfLabel,FVector2D(0,1),FVector2D(0,1),FVector2D(48,-113),FVector2D(80,36));
    WolfHealth=Bar(WidgetTree,HealthColor);
    Place(Root,WolfHealth,FVector2D(0,1),FVector2D(0,1),FVector2D(48,-94),FVector2D(310,13));
    Supplies=Text(WidgetTree,TEXT("葫芦  5    ·    复活  1"),17,Ivory);
    Place(Root,Supplies,FVector2D(0,1),FVector2D(0,1),FVector2D(48,-56),FVector2D(390,28));
    WolfPosture=Bar(WidgetTree,PostureColor); WolfPosture->SetBarFillType(EProgressBarFillType::FillFromCenter);
    Place(Root,WolfPosture,FVector2D(.5,1),FVector2D(.5,1),FVector2D(0,-60),FVector2D(420,10));
    UTextBlock* PostureLabel=Text(WidgetTree,TEXT("躯 干"),12,Muted); PostureLabel->SetJustification(ETextJustify::Center);
    Place(Root,PostureLabel,FVector2D(.5,1),FVector2D(.5,1),FVector2D(0,-35),FVector2D(150,20));
    UTextBlock* Hints=Text(WidgetTree,TEXT("左键 攻击   /   右键 弹反\nShift 垫步   /   Space 跳跃\nR 葫芦   /   中键 锁定   /   Esc 暂停"),13,Muted);
    Hints->SetJustification(ETextJustify::Right);
    Place(Root,Hints,FVector2D(1,1),FVector2D(1,1),FVector2D(-40,-36),FVector2D(350,78));

    AnnouncementLabel=Text(WidgetTree,TEXT(""),34,Ivory); AnnouncementLabel->SetJustification(ETextJustify::Center);
    Place(Root,AnnouncementLabel,FVector2D(.5,.31),FVector2D(.5,.5),FVector2D::ZeroVector,FVector2D(900,65));
    Perilous=Text(WidgetTree,TEXT("危"),72,FLinearColor(.91,.08,.025,1)); Perilous->SetJustification(ETextJustify::Center);
    Place(Root,Perilous,FVector2D(.5,.36),FVector2D(.5,.5),FVector2D::ZeroVector,FVector2D(150,100));
    Perilous->SetVisibility(ESlateVisibility::Hidden);
    LockReticle=Text(WidgetTree,TEXT("·"),40,FLinearColor(1,.97,.8,1)); LockReticle->SetJustification(ETextJustify::Center);
    Place(Root,LockReticle,FVector2D::ZeroVector,FVector2D(.5,.5),FVector2D::ZeroVector,FVector2D(28,36));
    ExecutionHint=Text(WidgetTree,TEXT("●\n左键 · 忍杀"),23,FLinearColor(.95,.09,.045,1)); ExecutionHint->SetJustification(ETextJustify::Center);
    Place(Root,ExecutionHint,FVector2D::ZeroVector,FVector2D(.5,1),FVector2D::ZeroVector,FVector2D(180,70));

    Menu=WidgetTree->ConstructWidget<UBorder>();
    Menu->SetBrushColor(FLinearColor(.018f,.017f,.016f,.97f)); Menu->SetPadding(FMargin(48,35));
    Place(Root,Menu,FVector2D(.5,.5),FVector2D(.5,.5),FVector2D::ZeroVector,FVector2D(610,560));
    UVerticalBox* List=WidgetTree->ConstructWidget<UVerticalBox>(); Menu->AddChild(List);
    MenuTitle=Text(WidgetTree,TEXT("暂停"),38,Ivory); MenuTitle->SetJustification(ETextJustify::Center);
    List->AddChildToVerticalBox(MenuTitle)->SetPadding(FMargin(0,0,0,20));
    UTextBlock* Controls=Text(WidgetTree,TEXT("WASD 移动 · 鼠标观察 · 中键锁定\n左键连击 / 长按突刺 · 右键格挡 / 及时按下弹反\nShift 垫步 / 按住奔跑 · 迎向突刺垫步看破\nSpace 跳跃 / 空中近身再按踩踏 · R 伤药葫芦\n空中接雷后，在落地前按左键雷返"),16,Muted);
    Controls->SetAutoWrapText(true);
    List->AddChildToVerticalBox(Controls)->SetPadding(FMargin(0,0,0,22));
    ResumeButton=Button(WidgetTree,List,TEXT("继续战斗")); ResumeButton->OnClicked.AddDynamic(this,&UBattleHUDWidget::ResumeClicked);
    ReviveButton=Button(WidgetTree,List,TEXT("复活 · 恢复一半生命")); ReviveButton->OnClicked.AddDynamic(this,&UBattleHUDWidget::ReviveClicked);
    UButton* Restart=Button(WidgetTree,List,TEXT("重新挑战")); Restart->OnClicked.AddDynamic(this,&UBattleHUDWidget::RestartClicked);
    HideMenu();
}

void UBattleHUDWidget::NativeTick(const FGeometry& MyGeometry,float DeltaSeconds)
{
    Super::NativeTick(MyGeometry,DeltaSeconds);
    ABattleGameMode* GM=GetWorld()->GetAuthGameMode<ABattleGameMode>();
    if (!GM || !GM->Wolf || !GM->Boss || !WolfHealth) return;
    UBattleCombatComponent* W=GM->Wolf->Combat; UBattleCombatComponent* B=GM->Boss->Combat;
    WolfHealth->SetPercent(W->Health/FMath::Max(W->MaxHealth,1.f));
    WolfPosture->SetPercent(W->Posture/FMath::Max(W->MaxPosture,1.f));
    BossHealth->SetPercent(B->Health/FMath::Max(B->MaxHealth,1.f));
    BossPosture->SetPercent(B->Posture/FMath::Max(B->MaxPosture,1.f));
    BossName->SetText(FText::FromString(GM->Phase>=2?TEXT("巴之雷 · 弦一郎"):TEXT("苇名弦一郎")));
    Lives->SetText(FText::FromString(GM->Phase==0?TEXT("●   ●"):GM->Phase<3?TEXT("●"):TEXT("")));
    Supplies->SetText(FText::FromString(FString::Printf(TEXT("葫芦  %d    ·    复活  %d"),W->Gourds,W->Revives)));
    WolfPosture->SetFillColorAndOpacity(W->Posture>W->MaxPosture*.85f?FLinearColor(.97,.18,.06,1):PostureColor);
    const bool bDanger=GM->AnnouncementTime>0.f && GM->Announcement.ToString()==TEXT("危");
    AnnouncementLabel->SetText(GM->AnnouncementTime>0.f && !bDanger?GM->Announcement:FText::GetEmpty());
    PerilousRemaining=FMath::Max(0.f,PerilousRemaining-DeltaSeconds);
    Perilous->SetVisibility(bDanger || PerilousRemaining>0.f?ESlateVisibility::HitTestInvisible:ESlateVisibility::Hidden);
    FVector2D Screen;
    const FVector Head=GM->Boss->GetMesh()->GetSocketLocation(TEXT("Head"));
    const bool bProjected=UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(),Head,Screen,false);
    LockReticle->SetVisibility(bProjected && GM->Wolf->bLockedOn && !GM->bWon?ESlateVisibility::HitTestInvisible:ESlateVisibility::Hidden);
    if (UCanvasPanelSlot* S=Cast<UCanvasPanelSlot>(LockReticle->Slot)) S->SetPosition(Screen+FVector2D(0,-18));
    const bool bReady=B->State==EBattleState::DeathblowReady && !GM->bWon;
    ExecutionHint->SetVisibility(bProjected && bReady?ESlateVisibility::HitTestInvisible:ESlateVisibility::Hidden);
    if (UCanvasPanelSlot* S=Cast<UCanvasPanelSlot>(ExecutionHint->Slot)) S->SetPosition(Screen+FVector2D(0,-35));
}

void UBattleHUDWidget::ShowMenu(int32 Mode)
{
    if (!Menu) return;
    Menu->SetVisibility(ESlateVisibility::Visible);
    MenuTitle->SetText(FText::FromString(Mode==1?TEXT("死"):Mode==2?TEXT("忍殺成功"):TEXT("暂 停")));
    MenuTitle->SetColorAndOpacity(FSlateColor(Mode==1?FLinearColor(.85,.09,.04,1):Ivory));
    ResumeButton->SetVisibility(Mode==0?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    const ABattleCharacter* Wolf=Cast<ABattleCharacter>(GetOwningPlayerPawn());
    const bool bCanRevive=Mode==1 && Wolf && Wolf->Combat->Revives>0;
    ReviveButton->SetVisibility(bCanRevive?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
}
void UBattleHUDWidget::HideMenu() { if (Menu) Menu->SetVisibility(ESlateVisibility::Collapsed); }
void UBattleHUDWidget::FlashPerilous(float Seconds) { PerilousRemaining=Seconds; }
void UBattleHUDWidget::ResumeClicked() { if (ABattlePlayerController* PC=Cast<ABattlePlayerController>(GetOwningPlayer())) PC->ResumeBattle(); }
void UBattleHUDWidget::RestartClicked() { if (ABattlePlayerController* PC=Cast<ABattlePlayerController>(GetOwningPlayer())) PC->RestartBattle(); }
void UBattleHUDWidget::ReviveClicked() { if (ABattlePlayerController* PC=Cast<ABattlePlayerController>(GetOwningPlayer())) PC->ReviveWolf(); }
