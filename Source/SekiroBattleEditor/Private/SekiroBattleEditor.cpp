#include "Modules/ModuleManager.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/IInputProcessor.h"
#include "Input/Events.h"
#include "Editor.h"
#include "BattleGameMode.h"

class FBattlePlayShortcuts : public IInputProcessor
{
public:
    virtual void Tick(float,FSlateApplication&,TSharedRef<ICursor>) override {}
    virtual bool HandleKeyDownEvent(FSlateApplication&,const FKeyEvent& Event) override
    {
        if (Event.GetKey()==EKeys::Escape && Event.IsShiftDown() && GEditor && GEditor->PlayWorld
            && GEditor->PlayWorld->GetAuthGameMode<ABattleGameMode>())
        {
            GEditor->RequestEndPlayMap(); return true;
        }
        return false;
    }
};
class FSekiroBattleEditorModule : public IModuleInterface
{
    TSharedPtr<FBattlePlayShortcuts> Shortcuts;
public:
    virtual void StartupModule() override
    {
        if (!IsRunningCommandlet() && FSlateApplication::IsInitialized())
        { Shortcuts=MakeShared<FBattlePlayShortcuts>(); FSlateApplication::Get().RegisterInputPreProcessor(Shortcuts,0); }
    }
    virtual void ShutdownModule() override
    {
        if (Shortcuts && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(Shortcuts);
        Shortcuts.Reset();
    }
};
IMPLEMENT_MODULE(FSekiroBattleEditorModule, SekiroBattleEditor);
