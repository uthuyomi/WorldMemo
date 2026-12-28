#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "LabSlate.h"
#include "IWorldMemoEditorModule.h"
#include "Modules/ModuleManager.h"
#include "WorldMemoSubsystem.h"
#include "WorldMemoSettings.h"
#include "WorldMemoStore.h"
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "LevelEditorViewport.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/Package.h"
#include "Widgets/Docking/SDockTab.h"

namespace FieldLabPIE
{
struct FState
{
    FAutomationTestBase* Test;
    FString Path, Project;
    EWorldMemoLanguage Language;
    bool Capture = false, Pause = false;
    int32 Stage = 0;
    double Deadline = 0;
    FWorldMemo Record;
    TSharedPtr<SWidget> Panel;

    explicit FState(FAutomationTestBase* Host) : Test(Host)
    {
        auto* S = GetMutableDefault<UWorldMemoSettings>();
        Path = S->StorageRoot.Path;
        Project = S->ProjectKey;
        Language = S->Language;
        Capture = S->bAutoCapture;
        Pause = S->bPauseWhileWriting;
        S->Language = EWorldMemoLanguage::English;
        S->StorageRoot.Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()
            /TEXT("Automation/PIE")/FWorldMemoStore::NewId());
        S->ProjectKey = TEXT("LabPIE");
        S->bAutoCapture = false;
        S->bPauseWhileWriting = true;
    }
    ~FState()
    {
        Panel.Reset();
        auto* S = GetMutableDefault<UWorldMemoSettings>();
        S->StorageRoot.Path = Path;
        S->ProjectKey = Project;
        S->Language = Language;
        S->bAutoCapture = Capture;
        S->bPauseWhileWriting = Pause;
    }
    bool Timeout()
    {
        const double Now=FPlatformTime::Seconds();
        if (Deadline==0) Deadline=Now+45.;
        if (Now<Deadline) return false;
        Test->AddError(FString::Printf(TEXT("PIE integration timed out at step %d"),Stage));
        return true;
    }
};

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FWriteInPlay, TSharedPtr<FState>, State);
bool FWriteInPlay::Update()
{
    if (State->Timeout()) return true;
    UWorld* W = GEditor->PlayWorld.Get();
    if (!W || !W->HasBegunPlay() || !W->GetGameViewport()) return false;
    auto* P = W->GetFirstPlayerController();
    if (!P || !P->GetLocalPlayer() || !P->GetPawn()) return false;
    auto* Book = P->GetLocalPlayer()->GetSubsystem<UWorldMemoSubsystem>();
    if (!State->Test->TestNotNull(TEXT("PIE subsystem"),Book)) return true;
    if (State->Stage==0)
    {
        if (!State->Test->TestTrue(TEXT("Open PIE sheet"), Book->OpenQuickMemo())) return true;
        ++State->Stage;
        return false;
    }
    if (State->Stage==1)
    {
        auto Focus = FSlateApplication::Get().GetKeyboardFocusedWidget();
        if (!Focus || !Focus->GetTypeAsString().Contains(TEXT("EditableText"))) return false;
        State->Test->TestTrue(TEXT("PIE controls blocked"),P->IsMoveInputIgnored() && P->IsLookInputIgnored());
        for (TCHAR C : FString(TEXT("PIE からの点検")))
            FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(C,FModifierKeysState(),uint32(0),false));
        FKeyEvent Enter(EKeys::Enter,FModifierKeysState(false,false,true,false,false,false,false,false,false),0,false,0,0);
        FSlateApplication::Get().ProcessKeyDownEvent(Enter);
        FSlateApplication::Get().ProcessKeyUpEvent(Enter);
        ++State->Stage;
        return false;
    }
    if (Book->IsNotebookOpen()) return false;
    State->Test->TestTrue(TEXT("Release controls"),!P->IsMoveInputIgnored() && !P->IsLookInputIgnored()
        && !UGameplayStatics::IsGamePaused(W) && !W->GetGameViewport()->IgnoreInput());
    TArray<FWorldMemo> Rows;
    int32 Count=0;
    if (!State->Test->TestTrue(TEXT("One saved note"),Book->SearchMemos(FWorldMemoQuery(),Rows,Count)
        && Count==1 && Rows.Num()==1)) return true;
    State->Record=Rows[0];
    State->Test->TestEqual(TEXT("Unicode"),State->Record.Body,FString(TEXT("PIE からの点検")));
    State->Test->TestEqual(TEXT("Strip PIE prefix"),State->Record.Map,FString(TEXT("/Engine/Maps/Entry")));
    State->Test->TestTrue(TEXT("Text-only record"),State->Record.Images.IsEmpty());
    ++State->Stage;
    return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FInspectAfterPlay, TSharedPtr<FState>, State);
bool FInspectAfterPlay::Update()
{
    if (State->Record.Id.IsEmpty() || State->Timeout()) return true;
    if (GEditor->PlayWorld) return false;
    auto* Module = FModuleManager::GetModulePtr<IWorldMemoEditorModule>(TEXT("WorldMemoEditor"));
    if (!State->Test->TestNotNull(TEXT("Editor integration"),Module)) return true;
    if (State->Stage==3)
    {
        // Use the tab's panel without opening an OS window in a headless test process.
        State->Panel = Module->CreateNotebook([](){});
        ++State->Stage;
        return false;
    }
    auto Button = FieldLabUI::FindButton(State->Panel.ToSharedRef(), TEXT("Focus viewport"));
    if (!Button) return false;
    State->Stage=5;
    auto* View = GCurrentLevelEditingViewportClient;
    if (!View || !View->IsPerspective())
    {
        View = nullptr;
        for (auto* Candidate : GEditor->GetLevelViewportClients())
            if (Candidate && Candidate->IsPerspective()) { View=Candidate; break; }
    }
    if (!State->Test->TestNotNull(TEXT("Perspective level viewport"),View)) return true;
    const FVector OldPosition = View->GetViewLocation();
    const FRotator OldRotation = View->GetViewRotation();
    const float Fov = View->ViewFOV;
    View->SetViewLocation(State->Record.Camera+FVector(200,0,0));
    Button->SimulateClick();
    State->Test->TestTrue(TEXT("Move the editor viewport"), View->GetViewLocation().Equals(State->Record.Camera,.1));
    View->SetViewLocation(OldPosition);
    View->SetViewRotation(OldRotation);
    View->ViewFOV = Fov;
    View->Invalidate();
    State->Panel.Reset();
    Module->ReleaseRegion();
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoPlayIntegration, "WorldMemo.Lab.PlayAndFocus",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMemoPlayIntegration::RunTest(const FString&)
{
    if (!GEditor || GEditor->PlayWorld || !GEditor->GetEditorWorldContext().World()
        || GEditor->GetEditorWorldContext().World()->GetOutermost()->GetName()!=TEXT("/Engine/Maps/Entry")
        || FGlobalTabmanager::Get()->FindExistingLiveTab(FTabId(TEXT("WorldMemo"))))
    {
        AddError(TEXT("Run in a fresh WorldMemoLab editor on Entry, with the notebook closed."));
        return false;
    }
    auto State=MakeShared<FieldLabPIE::FState>(this);
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FieldLabPIE::FWriteInPlay(State));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    ADD_LATENT_AUTOMATION_COMMAND(FieldLabPIE::FInspectAfterPlay(State));
    return true;
}
#endif
