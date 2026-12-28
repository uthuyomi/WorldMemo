#include "IWorldMemoEditorModule.h"
#include "WorldMemoWidgets.h"
#include "WorldMemoSettings.h"
#include "WorldMemoStore.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Framework/Docking/TabManager.h"
#include "LevelEditorViewport.h"
#include "Modules/ModuleManager.h"
#include "ToolMenus.h"
#include "UObject/Package.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorldPartition/WorldPartition.h"
#include "WorldPartition/LoaderAdapter/LoaderAdapterShape.h"

class FWorldMemoEditorModule final : public IWorldMemoEditorModule
{
    const FName TabName = TEXT("WorldMemo");
    TWeakPtr<SDockTab> Tab;
    TWeakObjectPtr<UWorldPartitionEditorLoaderAdapter> Loader;
    TWeakObjectPtr<UWorldPartition> Partition;

    static UWorld* EditorWorld()
    {
        return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    }

    static FLevelEditorViewportClient* ActiveView()
    {
        auto* W = EditorWorld();
        if (!W) return nullptr;
        auto Suitable = [W](FLevelEditorViewportClient* View)
        {
            return View && View->GetWorld()==W && View->IsPerspective();
        };
        if (Suitable(GCurrentLevelEditingViewportClient)) return GCurrentLevelEditingViewportClient;
        for (auto* View : GEditor->GetLevelViewportClients()) if (Suitable(View)) return View;
        return nullptr;
    }

    virtual void ReleaseRegion() override
    {
        if (Partition.IsValid() && Loader.IsValid() && Partition->GetRegisteredEditorLoaderAdapters().Contains(Loader.Get()))
            Partition->ReleaseEditorLoaderAdapter(Loader.Get());
        Partition.Reset();
        Loader.Reset();
    }

    virtual bool FocusMemo(const FWorldMemo& Note) override
    {
        auto* W = EditorWorld();
        auto* View = ActiveView();
        if (!GetDefault<UWorldMemoSettings>()->Active() || !View || !W || View->GetWorld() != W || Note.Map != W->GetOutermost()->GetName()
            || !Note.Project.Equals(FWorldMemoStore::ProjectKey(),ESearchCase::CaseSensitive)
            || !Note.HasInspectionOrigin()) return false;
        const FVector Point = (Note.bHasCamera ? Note.Camera : Note.Player) - FVector(W->OriginLocation);
        if (Point.ContainsNaN() || Point.GetAbsMax() > HALF_WORLD_MAX ||
            (Note.bHasCamera ? Note.CameraRotation : Note.PlayerRotation).ContainsNaN()) return false;
        ReleaseRegion();
        if (auto* WP = W->GetWorldPartition(); WP && WP->IsStreamingEnabled())
        {
            Partition = WP;
            const FBox Box = FBox::BuildAABB(Point,FVector(12800.));
            Loader = WP->CreateEditorLoaderAdapter<FLoaderAdapterShape>(W,Box,TEXT("WorldMemo"));
            if (!Loader.IsValid() || !Loader->GetLoaderAdapter()) { ReleaseRegion(); return false; }
            Loader->GetLoaderAdapter()->Load();
            if (!Loader.IsValid() || !Loader->GetLoaderAdapter()->IsLoaded()) { ReleaseRegion(); return false; }
        }
        View->SetViewLocation(Point);
        View->SetViewRotation(Note.bHasCamera ? Note.CameraRotation : Note.PlayerRotation);
        if (Note.Fov > 1 && Note.Fov < 179) View->ViewFOV = float(Note.Fov);
        View->Invalidate();
        return true;
    }

    virtual TSharedRef<SWidget> CreateNotebook(TFunction<void()> OnClose) override
    {
        FWorldMemoPanelActions A;
        A.bEditor = true;
        A.Close = MoveTemp(OnClose);
        A.Origin = []()
        {
            auto* W = EditorWorld();
            auto* V = ActiveView();
            return W && V ? V->GetViewLocation()+FVector(W->OriginLocation) : FVector::ZeroVector;
        };
        A.Map = [](){ auto* W = EditorWorld(); return W ? W->GetOutermost()->GetName() : FString(); };
        A.Locate = [this](const FWorldMemo& N){ return FocusMemo(N); };
        return WorldMemoWidgets::Notebook(A);
    }

    TSharedRef<SDockTab> Spawn(const FSpawnTabArgs&)
    {
        auto Panel = SNew(SDockTab).TabRole(ETabRole::NomadTab);
        Tab = Panel;
        Panel->SetContent(CreateNotebook([this](){ if (auto T=Tab.Pin()) T->RequestCloseTab(); }));
        Panel->SetOnTabClosed(SDockTab::FOnTabClosedCallback::CreateLambda([this](TSharedRef<SDockTab>){ ReleaseRegion(); }));
        return Panel;
    }

    void Menu()
    {
        FToolMenuOwnerScoped Owner(this);
        UToolMenu* Tools = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Tools->FindOrAddSection("WorldMemo").AddMenuEntry(TabName, FText::FromString(TEXT("WorldMemo")),
            FText::FromString(WorldMemoWidgets::Japanese() ? TEXT("探索メモを開く") : TEXT("Browse playtest notes")),
            FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([this](){FGlobalTabmanager::Get()->TryInvokeTab(TabName);})));
    }

    virtual void StartupModule() override
    {
        if (IsRunningCommandlet() || !GetDefault<UWorldMemoSettings>()->Active()) return;
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabName,FOnSpawnTab::CreateRaw(this,&FWorldMemoEditorModule::Spawn))
            .SetDisplayName(FText::FromString(TEXT("WorldMemo"))).SetMenuType(ETabSpawnerMenuType::Hidden);
        UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this,&FWorldMemoEditorModule::Menu));
    }

    virtual void ShutdownModule() override
    {
        if (IsRunningCommandlet()) return;
        if (auto Open = Tab.Pin()) Open->RequestCloseTab();
        ReleaseRegion();
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabName);
    }
};
IMPLEMENT_MODULE(FWorldMemoEditorModule, WorldMemoEditor)
