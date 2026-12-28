#include "WorldMemoSubsystem.h"
#include "MemoCapture.h"
#include "MemoMarkers.h"
#include "MemoTasks.h"
#include "MemoTravel.h"
#include "MemoUI.h"
#include "WorldMemoSettings.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/SViewport.h"

class FWorldMemoSession : public IInputProcessor, public TSharedFromThis<FWorldMemoSession>
{
public:
    TWeakObjectPtr<UWorldMemoSubsystem> Owner;
    TWeakObjectPtr<ULocalPlayer> User;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    TWeakPtr<SWidget> OldFocus;
    TSharedPtr<SWidget> Panel;
    TSharedPtr<FMemoCapture> Capture = MakeShared<FMemoCapture>();
    TSharedPtr<FMemoTravel> Travel = MakeShared<FMemoTravel>();
    TSharedPtr<SMemoMarkers> Markers;
    FTSTicker::FDelegateHandle RefreshTimer;
    bool bShortcuts = true, bBusy = false, bIgnore = false, bCursor = false, bPaused = false;
    EMouseLockMode Lock = EMouseLockMode::DoNotLock;

    APlayerController* PC() const { return User.IsValid() ? User->PlayerController.Get() : nullptr; }
    FWorldMemo Snapshot() const
    {
        auto* P = PC();
        FWorldMemo Result = FMemoCapture::Snapshot(P);
        Travel->DescribePreview(P,Result);
        return Result;
    }
    UGameViewportClient* VP() const
    {
        auto* P = PC();
        return P && P->GetWorld() ? P->GetWorld()->GetGameViewport() : nullptr;
    }

    virtual const TCHAR* GetDebugName() const override { return TEXT("WorldMemo"); }
    virtual void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
    virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& E) override
    {
        if (bBusy || !bShortcuts || E.IsRepeat() || E.IsControlDown() || E.IsAltDown()
            || E.IsCommandDown() || E.IsShiftDown() || !Owner.IsValid()) return false;
        const auto* S = GetDefault<UWorldMemoSettings>();
        const FKey K = E.GetKey();
        if (!S->Active() || (K != S->QuickKey && K != S->ListKey && K != S->MarkerKey && K != S->InspectKey)) return false;
        auto* V = VP();
        if (!V || V->IgnoreInput() || !User->IsPrimaryPlayer()) return false;
        auto Widget = V->GetGameViewportWidget();
        if (!Widget || !Widget->HasKeyboardFocus()) return false;
        if (K == S->QuickKey) return Open(true);
        if (K == S->ListKey) return Open(false);
        if (K == S->MarkerKey) return Owner->SetMarkersVisible(!Markers || !Markers->Pins());
        return Owner->InspectMarker();
    }

    void Close()
    {
        Capture->Cancel();
        if (!bBusy) return;
        bBusy = false;
        if (auto* V = Viewport.Get())
        {
            if (Panel) V->RemoveViewportWidgetContent(Panel.ToSharedRef());
            V->SetIgnoreInput(bIgnore);
            V->SetMouseLockMode(Lock);
        }
        Panel.Reset();
        if (auto* P = Controller.Get())
        {
            P->SetIgnoreMoveInput(false);
            P->SetIgnoreLookInput(false);
            if (bPaused && UGameplayStatics::IsGamePaused(P)) P->SetPause(false);
            P->SetShowMouseCursor(bCursor);
            if (P->PlayerInput) P->PlayerInput->FlushPressedKeys();
            if (FSlateApplication::IsInitialized())
            {
                auto Focus = OldFocus.Pin();
                if (Focus) FSlateApplication::Get().SetKeyboardFocus(Focus);
                else if (Viewport.IsValid()) FSlateApplication::Get().SetKeyboardFocus(Viewport->GetGameViewportWidget());
            }
        }
        bPaused = false;
        OldFocus.Reset();
        Controller.Reset();
        Viewport.Reset();
        if (Markers && Markers->Active()) Markers->SetVisibility(EVisibility::HitTestInvisible);
    }

    void Reset()
    {
        Close();
        Travel->Stop();
        if (RefreshTimer.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(RefreshTimer);
        RefreshTimer.Reset();
        if (Markers && VP()) VP()->RemoveViewportWidgetContent(Markers.ToSharedRef());
        Markers.Reset();
    }

    void Saved(const FWorldMemo& N)
    {
        if (Markers) Markers->Refresh();
        if (Owner.IsValid()) Owner->OnSaved.Broadcast(N);
    }

    bool UpdateMarkers()
    {
        if (!VP()) return false;
        if (!Markers)
        {
            Markers = SNew(SMemoMarkers, PC());
            VP()->AddViewportWidgetContent(Markers.ToSharedRef(), 5100);
        }
        return true;
    }

    void SyncMarkers()
    {
        if (!Markers) return;
        if (!Markers->Active())
        {
            if (VP()) VP()->RemoveViewportWidgetContent(Markers.ToSharedRef());
            Markers.Reset();
        }
        if (RefreshTimer.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(RefreshTimer);
        RefreshTimer.Reset();
        if (Markers && Markers->Pins())
            RefreshTimer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FWorldMemoSession::Refresh), 2.f);
    }

    bool Refresh(float)
    {
        if (!Markers || !Markers->Pins() || !VP()) return false;
        if (!bBusy) Markers->Refresh();
        return true;
    }

    void Attach(FWorldMemo Note, TFunction<void(bool)> Done)
    {
        if (!Panel || !Viewport.IsValid() || Note.Images.Num() >= 16) { Done(false); return; }
        Panel->SetVisibility(EVisibility::Collapsed);
        Capture->Begin(Viewport.Get(), true, [Weak = AsWeak(), Note, Done]()
        {
            auto S = Weak.Pin();
            if (!S || !S->Panel) return;
            S->Panel->SetVisibility(EVisibility::Visible);
            WorldMemoWidgets::Focus(S->Panel);
            const auto Photo = S->Capture->Photo;
            const double Until = FPlatformTime::Seconds() + 8.;
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak, Photo, Note, Done, Until](float)
            {
                if (!Weak.IsValid()) return false;
                if (!Photo || Photo->bFailed || FPlatformTime::Seconds() > Until) { Done(false); return false; }
                if (!Photo->bReady) return true;
                auto N = MakeShared<FWorldMemo>(Note);
                auto Ok = MakeShared<bool>(false);
                MemoTasks::Run([N, Ok, Photo, Loc=FMemoLocation::Current()]()
                {
                    FWorldMemoStore Db;
                    *Ok = Loc.Connect(Db) && Db.PutWithImage(*N,Photo->Relative,Photo->Bytes);
                }, [Weak, N, Ok, Done]()
                {
                    if (auto Host = Weak.Pin())
                    {
                        if (*Ok) Host->Saved(*N);
                        Done(*Ok);
                    }
                });
                return false;
            }));
        });
    }

    FWorldMemoPanelActions Actions()
    {
        FWorldMemoPanelActions A;
        auto Weak = AsWeak();
        A.Close = [Weak](){ if (auto S = Weak.Pin()) S->Close(); };
        A.Saved = [Weak](const FWorldMemo& N){ if (auto S = Weak.Pin()) S->Saved(N); };
        A.Locate = [Weak](const FWorldMemo& N)
        {
            if (auto S = Weak.Pin(); S && S->Owner.IsValid() && S->Owner->NavigateToMemo(N.Id))
            {
                S->Close();
                return true;
            }
            return false;
        };
        if (GetDefault<UWorldMemoSettings>()->bAllowTravel && !UE_BUILD_SHIPPING && PC() && PC()->GetNetMode() == NM_Standalone)
        {
            A.Travel = [Weak](const FWorldMemo& N, bool Camera)
            {
                if (auto S = Weak.Pin(); S && S->Owner.IsValid() && S->Owner->Revisit(N.Id, Camera))
                {
                    S->Close();
                    return true;
                }
                return false;
            };
        }
        A.EndView = [Weak]()
        {
            if (auto S = Weak.Pin(); S && S->Owner.IsValid())
            {
                S->Owner->EndCameraPreview();
                S->Owner->ClearNavigation();
            }
        };
        A.Attach = [Weak](const FWorldMemo& N,TFunction<void(bool)> Done)
        { if (auto S = Weak.Pin()) S->Attach(N, MoveTemp(Done)); };
        A.Origin = [Weak]()
        {
            if (auto S = Weak.Pin(); S && S->PC())
            {
                auto* P = S->PC();
                FVector Loc;
                FRotator Rotation;
                P->GetPlayerViewPoint(Loc, Rotation);
                return FMemoCapture::Absolute(P->GetWorld(), Loc);
            }
            return FVector::ZeroVector;
        };
        A.Map = [Weak]()
        {
            if (auto S = Weak.Pin(); S && S->PC())
            {
                auto* W = S->PC()->GetWorld();
                return FMemoCapture::Package(W,W);
            }
            return FString();
        };
        return A;
    }

    bool Open(bool bQuick, const FString& Id = {})
    {
        auto* P = PC();
        auto* V = VP();
        const auto* Settings = GetDefault<UWorldMemoSettings>();
        if (bBusy || !Settings->Active() || !P || !V || !FSlateApplication::IsInitialized() || !P->IsLocalController()) return false;
        bBusy = true;
        Viewport = V;
        Controller = P;
        OldFocus = FSlateApplication::Get().GetKeyboardFocusedWidget();
        bCursor = P->bShowMouseCursor;
        bIgnore = V->IgnoreInput();
        Lock = V->GetMouseLockMode();
        V->SetIgnoreInput(true);
        P->SetIgnoreMoveInput(true);
        P->SetIgnoreLookInput(true);
        if (P->PlayerInput) P->PlayerInput->FlushPressedKeys();
        if (Markers) Markers->SetVisibility(EVisibility::Collapsed);
        FWorldMemo Draft;
        if (bQuick) Draft = Snapshot();
        bPaused = Settings->bPauseWhileWriting && P->GetNetMode() == NM_Standalone
            && !UGameplayStatics::IsGamePaused(P) && P->SetPause(true);
        Capture->Begin(V, bQuick && Settings->bAutoCapture, [Weak = AsWeak(), Draft, bQuick, Id]()
        {
            auto S = Weak.Pin();
            if (!S) return;
            if (!S->Controller.IsValid() || !S->Viewport.IsValid()) { S->Close(); return; }
            S->Panel = bQuick ? WorldMemoWidgets::Quick(S->Actions(), Draft, S->Capture->Photo)
                             : WorldMemoWidgets::Notebook(S->Actions(), Id);
            S->Viewport->AddViewportWidgetContent(S->Panel.ToSharedRef(), 5500);
            S->Viewport->SetMouseLockMode(EMouseLockMode::DoNotLock);
            S->Controller->SetShowMouseCursor(true);
            if (auto SlateUser = S->User->GetSlateUser())
            {
                FSlateApplication::Get().ReleaseAllPointerCapture(SlateUser->GetUserIndex());
                if (auto Cursor = FSlateApplication::Get().GetPlatformCursor()) Cursor->Lock(nullptr);
            }
            WorldMemoWidgets::Focus(S->Panel);
        });
        return true;
    }
};

void UWorldMemoSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    const auto* Settings = GetDefault<UWorldMemoSettings>();
    if (!Settings->Active() || !FSlateApplication::IsInitialized()) return;
    Session = MakeShared<FWorldMemoSession>();
    Session->Owner = this;
    Session->User = GetLocalPlayer();
    Session->bShortcuts = Settings->bShortcuts;
    FSlateApplication::Get().RegisterInputPreProcessor(Session, 0);
}

void UWorldMemoSubsystem::Deinitialize()
{
    if (Session)
    {
        if (FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(Session);
        Session->Reset();
        Session.Reset();
    }
    Super::Deinitialize();
}

void UWorldMemoSubsystem::PlayerControllerChanged(APlayerController* NewPC)
{
    if (Session) Session->Reset();
    Super::PlayerControllerChanged(NewPC);
}

bool UWorldMemoSubsystem::OpenQuickMemo() { return Session && Session->Open(true); }
bool UWorldMemoSubsystem::OpenNotebook() { return Session && Session->Open(false); }
void UWorldMemoSubsystem::CloseNotebook() { if (Session) Session->Close(); }
bool UWorldMemoSubsystem::IsNotebookOpen() const { return Session && Session->bBusy; }
bool UWorldMemoSubsystem::IsNotebookReady() const { return Session && WorldMemoWidgets::IsPresented(Session->Panel); }
void UWorldMemoSubsystem::SetShortcutsEnabled(bool Enabled) { if (Session) Session->bShortcuts = Enabled; }

FWorldMemo UWorldMemoSubsystem::Snapshot() const
{
    return Session && GetDefault<UWorldMemoSettings>()->Active() ? Session->Snapshot() : FWorldMemo();
}

bool UWorldMemoSubsystem::SaveMemo(FWorldMemo& Note)
{
    FWorldMemoStore Store;
    if (!Store.OpenDefault() || !Store.Put(Note)) return false;
    if (Session) Session->Saved(Note);
    return true;
}

bool UWorldMemoSubsystem::ReadMemo(const FString& Id, FWorldMemo& Note) const
{
    FWorldMemoStore Store;
    return Store.OpenDefault() && Store.Find(Id, Note);
}

bool UWorldMemoSubsystem::SearchMemos(const FWorldMemoQuery& Filter, TArray<FWorldMemo>& Notes, int32& Total) const
{
    FWorldMemoStore Store;
    return Store.OpenDefault() && Store.Query(Filter, Notes, Total);
}

bool UWorldMemoSubsystem::DeleteMemo(const FWorldMemo& Note, bool Restore)
{
    FWorldMemoStore Store;
    if (!Store.OpenDefault() || !Store.Trash(Note, Restore)) return false;
    if (Session && Session->Markers) Session->Markers->Refresh();
    return true;
}

bool UWorldMemoSubsystem::ExportMemos(const TArray<FWorldMemo>& Notes, FString& Directory) const
{
    FWorldMemoStore Store;
    return Store.OpenDefault() && Store.Export(Notes, Directory);
}

bool UWorldMemoSubsystem::ImportMemos(const FString& File, int32& Added, int32& Duplicates)
{
    FWorldMemoStore Store;
    return Store.OpenDefault() && Store.Import(File, Added, Duplicates);
}

bool UWorldMemoSubsystem::SetMarkersVisible(bool Visible)
{
    if (!Session || !GetDefault<UWorldMemoSettings>()->Active() || !Session->UpdateMarkers()) return false;
    Session->Markers->ShowPins(Visible);
    Session->SyncMarkers();
    return true;
}

bool UWorldMemoSubsystem::InspectMarker()
{
    if (!Session || !Session->Markers || Session->Markers->Closest().IsEmpty()) return false;
    return Session->Open(false, Session->Markers->Closest());
}

bool UWorldMemoSubsystem::NavigateToMemo(const FString& Id)
{
    FWorldMemo N;
    if (!Session || !ReadMemo(Id,N) || !N.HasInspectionOrigin() || !Session->PC()) return false;
    auto* W = Session->PC()->GetWorld();
    if (N.Map != FMemoCapture::Package(W,W) || !Session->UpdateMarkers()) return false;
    Session->Markers->Guide(&N);
    Session->SyncMarkers();
    return true;
}

void UWorldMemoSubsystem::ClearNavigation()
{
    if (Session && Session->Markers)
    {
        Session->Markers->Guide(nullptr);
        Session->SyncMarkers();
    }
}

bool UWorldMemoSubsystem::Revisit(const FString& Id, bool CameraOnly)
{
    FWorldMemo N;
    if (!Session || !ReadMemo(Id,N)) return false;
    return Session->Travel->Start(Session->PC(), N, CameraOnly, [Weak = TWeakObjectPtr<UWorldMemoSubsystem>(this)](bool Ok, FString Reason)
    {
        if (auto* S = Weak.Get()) S->OnTravelFinished.Broadcast(Ok, Reason);
    });
}

void UWorldMemoSubsystem::EndCameraPreview() { if (Session) Session->Travel->Stop(); }
