#include "FieldLabCheck.h"

#if !UE_BUILD_SHIPPING
#include "WorldMemoStore.h"
#include "WorldMemoSubsystem.h"
#include "WorldMemoSettings.h"
#include "Containers/Ticker.h"
#include "DynamicRHI.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "ImageUtils.h"
#include "ImageCore.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "Widgets/SViewport.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace FieldLabChecks
{
static void Key(FKey K, bool Ctrl=false)
{
    FModifierKeysState Mods(false,false,Ctrl,false,false,false,false,false,false);
    FKeyEvent E(K,Mods,0,false,0,0);
    FSlateApplication::Get().ProcessKeyDownEvent(E);
    FSlateApplication::Get().ProcessKeyUpEvent(E);
}
static void Type(const FString& Value)
{
    for (TCHAR C : Value)
        FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(C,FModifierKeysState(),uint32(0),false));
}

struct FRun
{
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<UWorldMemoSubsystem> Memo;
    FString Dir, Mode, Report, FirstId, Benchmark;
    FString FirstBody = TEXT("柱と台座の継ぎ目を確認  /  Check the plinth seam");
    FVector Start = FVector::ZeroVector;
    int32 Step = 0, Frames = 0, Scale = 0, Phase = 0;
    double Next = 0, Began = 0, Last = 0, BeganForPanel = 0;
    bool Passed = true;
    TArray<double> Samples, GameMs, GpuMs, Cpu;
    TUniquePtr<FArchive> Movie;
    int32 MovieFrame = 0;
    FWorldMemo Focus;

    void Mark(const TCHAR* Name, bool Ok)
    {
        Passed &= Ok;
        Report += FString(Ok ? TEXT("PASS ") : TEXT("FAIL ")) + Name + TEXT("\n");
        UE_LOG(LogTemp, Display, TEXT("FieldLab %s %s"),Name, Ok ? TEXT("PASS") : TEXT("FAIL"));
    }
    bool Finish()
    {
        if (Movie) { Movie->Close(); Movie.Reset(); }
        FFileHelper::SaveStringToFile(Report,*(Dir / TEXT("result.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        UE_LOG(LogTemp, Display, TEXT("FieldLab finished %s"),Passed ? TEXT("PASS") : TEXT("FAIL"));
        FPlatformMisc::RequestExitWithStatus(false,Passed ? 0 : 1);
        return false;
    }
    void Later(double Seconds)
    {
        ++Step;
        Next = FPlatformTime::Seconds()+Seconds;
    }
    bool Pixels(TArray<FColor>& Out, FIntVector& Size)
    {
        auto V = World->GetGameViewport()->GetGameViewportWidget();
        return V && FSlateApplication::Get().TakeScreenshot(V.ToSharedRef(),Out,Size)
            && Size.X>0 && Size.Y>0 && int64(Size.X)*Size.Y == Out.Num();
    }
    void Shot(const FString& Name)
    {
        TArray<FColor> Data;
        FIntVector Size(0);
        if (!Pixels(Data,Size)) {Mark(*Name,false); return;}
        for (auto& C : Data) C.A=255;
        TArray64<uint8> Bytes;
        Mark(*Name, FImageUtils::CompressImage(Bytes,TEXT("png"),FImageView(Data.GetData(),Size.X,Size.Y))
            && FFileHelper::SaveArrayToFile(Bytes,*(Dir / (Name+TEXT(".png")))));
    }
    void GameFocus()
    {
        FSlateApplication::Get().SetKeyboardFocus(World->GetGameViewport()->GetGameViewportWidget());
    }
    bool Bind()
    {
        if (!World.IsValid() || !World->GetGameViewport() || !World->GetGameViewport()->GetGameViewportWidget()) return false;
        PC = World->GetFirstPlayerController();
        if (!PC.IsValid() || !PC->GetPawn() || !PC->GetLocalPlayer()) return false;
        Memo=PC->GetLocalPlayer()->GetSubsystem<UWorldMemoSubsystem>();
        return Memo.IsValid();
    }
    bool Tick(float)
    {
        const double Now = FPlatformTime::Seconds();
        if (Now-Began > 210) { Mark(TEXT("timeout"),false);return Finish(); }
        if (Now<Next || !Bind()) return true;
#if WITH_EDITOR
        if (!Step && !MovieFrame && GShaderCompilingManager && GShaderCompilingManager->IsCompiling() && Now-Began<100)
            return true;
#endif
        if (Mode==TEXT("bench")) return Bench(Now);
        if (Mode==TEXT("demo")) return Demo();
        FWorldMemoStore Db;
        if (!Db.OpenDefault()) { Mark(TEXT("open"),false);Report+=Db.Error();return Finish(); }
        FWorldMemoQuery Q;
        TArray<FWorldMemo> List;
        int32 Total=0;
        const bool bRead = Db.Query(Q,List,Total);
        if (Mode==TEXT("reopen"))
        {
            Mark(TEXT("restart"),bRead && Total==1 && List[0].Body.Contains(TEXT("柱")) && List[0].Images.Num()>0);
            return Finish();
        }
        switch (Step)
        {
        case 0:
        {
            Mark(TEXT("empty isolated store"), bRead && Total==0);
            if (!Passed) return Finish();
            Start = PC->GetPawn()->GetActorLocation();
            GameFocus();
            auto N = Memo->Snapshot();
            Report += FString::Printf(TEXT("map=%s player=%s camera=%s actor=%s component=%s fov=%.2f\n"),
                *N.Map,*N.Player.ToString(),*N.Camera.ToString(),*N.Actor,*N.Component,N.Fov);
            Shot(TEXT("court"));
            Key(GetDefault<UWorldMemoSettings>()->QuickKey);
            Mark(TEXT("shortcut"),Memo->IsNotebookOpen());
            Later(.9);
            break;
        }
        case 1:
        {
            auto Focused = FSlateApplication::Get().GetKeyboardFocusedWidget();
            if (Focused) Report += TEXT("focus=")+Focused->GetTypeAsString()+TEXT("\n");
            Mark(TEXT("paused"),UGameplayStatics::IsGamePaused(World.Get()));
            Mark(TEXT("input blocked"), PC->IsMoveInputIgnored() && PC->IsLookInputIgnored() && World->GetGameViewport()->IgnoreInput());
            Type(FirstBody);
            Later(.45);
            break;
        }
        case 2: Shot(TEXT("quick"));Key(EKeys::Enter,true);Later(1.);break;
        case 3:
        {
            if (Memo->IsNotebookOpen() && Now < Began+15) return true;
            Mark(TEXT("returned"), !Memo->IsNotebookOpen() && !UGameplayStatics::IsGamePaused(World.Get())
                && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored() && !World->GetGameViewport()->IgnoreInput());
            Mark(TEXT("save"), bRead && Total==1);
            if (List.IsEmpty()) {Shot(TEXT("failure"));return Finish();}
            Focus=List[0];
            FirstId=Focus.Id;
            Mark(TEXT("Japanese Slate text"),Focus.Body==FirstBody);
            Mark(TEXT("camera and position"),Focus.bHasPlayer && Focus.bHasCamera && Focus.Fov>1 && Focus.Player.Equals(Start,.1));
            Mark(TEXT("target"),Focus.bHasHit && !Focus.Actor.IsEmpty() && !Focus.Component.IsEmpty() && !Focus.Asset.IsEmpty());
            Mark(TEXT("capture"),Focus.Images.Num()==1 && IFileManager::Get().FileSize(*(Db.Root()/Focus.Images[0]))>128);
            Focus.Category = TEXT("Architecture");
            Focus.Status = TEXT("Review");
            Focus.Severity = 3;
            Focus.Tags = {TEXT("courtyard"),TEXT("geometry")};
            Focus.Steps = TEXT("Face the centre of the sculpture.");
            Mark(TEXT("edit"),Memo->SaveMemo(Focus));
            FString Out;
            Mark(TEXT("export"), Memo->ExportMemos({Focus},Out));
            int32 Dups=0,Added=0;
            Mark(TEXT("duplicate"), Memo->ImportMemos(Out/TEXT("notes.json"),Added,Dups) && Dups==1 && !Added);
            Mark(TEXT("delete and restore"), Memo->DeleteMemo(Focus) && Memo->DeleteMemo(Focus,true));
            Memo->SetMarkersVisible(true);
            Memo->NavigateToMemo(FirstId);
            Later(.7);
            break;
        }
        case 4:
            Shot(TEXT("markers"));
            Mark(TEXT("inspect"), Memo->InspectMarker());
            Later(1.4);break;
        case 5:
            Shot(TEXT("notebook"));
            Memo->CloseNotebook();
            Memo->ClearNavigation();
            Memo->SetMarkersVisible(false);
            PC->GetPawn()->SetActorLocation(Start+FVector(0,180,0));
            Mark(TEXT("revisit started"),Memo->Revisit(FirstId));
            Later(1.);
            break;
        case 6:
        {
            const FVector Pos = PC->GetPawn()->GetActorLocation();
            Mark(TEXT("revisit grounded"),FVector::Dist2D(Pos,Start)<1 && Pos.Z<Start.Z && Pos.Z>0);
            FWorldMemo Unsafe = Focus;
            Unsafe.Id.Reset(); Unsafe.Revision=0; Unsafe.Player.Z+=20000;
            Mark(TEXT("unsafe started"),Memo->SaveMemo(Unsafe) && Memo->Revisit(Unsafe.Id));
            Mark(TEXT("trash unsafe"),Memo->DeleteMemo(Unsafe));
            Start=Pos;
            Later(.7);
            break;
        }
        case 7:
            Mark(TEXT("unsafe move refused"),PC->GetPawn()->GetActorLocation().Equals(Start,.1));
            Mark(TEXT("camera preview requested"),Memo->Revisit(FirstId,true));
            Later(.65);break;
        case 8:
        {
            Mark(TEXT("camera preview"),PC->GetViewTarget()!=PC->GetPawn());
            Memo->EndCameraPreview();
            Mark(TEXT("view restored"),PC->GetViewTarget()==PC->GetPawn());
            GetMutableDefault<UWorldMemoSettings>()->bPauseWhileWriting=false;
            GetMutableDefault<UWorldMemoSettings>()->bAutoCapture=false;
            Mark(TEXT("manual open"),Memo->OpenQuickMemo());
            Later(.4);break;
        }
        case 9:
            Mark(TEXT("unpaused"),!UGameplayStatics::IsGamePaused(World.Get()));
            Type(TEXT("Cancelled"));Key(EKeys::Escape);Later(.4);break;
        case 10:
        {
            Mark(TEXT("cancel"),!Memo->IsNotebookOpen() && Total==1);
            auto* C = GetMutableDefault<UWorldMemoSettings>();
            C->bAutoCapture=true;
            C->bUseJpeg=true;
            C->bIncludeUI=true;
            C->MaxImageEdge=640;
            Memo->OpenQuickMemo();
            Later(.7);break;
        }
        case 11: Type(TEXT("Optional UI shot"));Key(EKeys::Enter,true);Later(1.);break;
        case 12:
        {
            Mark(TEXT("jpeg and ui"),Total==2 && List[0].Images.Num()==1 && List[0].Images[0].EndsWith(TEXT(".jpg")));
            if (Total==2) Memo->DeleteMemo(List[0]);
            auto* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenshotDelegate"));
            if (Var) Var->Set(0, ECVF_SetByConsole);
            GetMutableDefault<UWorldMemoSettings>()->bIncludeUI=false;
            Memo->OpenQuickMemo();
            Later(.5);break;
        }
        case 13: Type(TEXT("Fallback no image"));Key(EKeys::Enter,true);Later(1.);break;
        case 14:
        {
            Mark(TEXT("capture failure still saves"),Total==2 && List[0].Images.IsEmpty() && List[0].Body==TEXT("Fallback no image"));
            if (Total==2) Memo->DeleteMemo(List[0]);
            return Finish();
        }
        }
        return true;
    }
    bool Demo();
    bool Bench(double Now);
};

#include "FieldLabBench.inl"
#include "FieldLabDemo.inl"
}

void RunFieldLabChecks(UWorld* W)
{
    FString Mode, Run;
    FGuid Guid;
    if (!FParse::Value(FCommandLine::Get(),TEXT("WorldMemoLab="),Mode)
        || !FParse::Value(FCommandLine::Get(),TEXT("WorldMemoRun="),Run)
        || !FGuid::ParseExact(Run,EGuidFormats::Digits,Guid)
        || !(Mode==TEXT("record") || Mode==TEXT("reopen") || Mode==TEXT("bench") || Mode==TEXT("demo"))) return;
    auto State=MakeShared<FieldLabChecks::FRun>();
    State->World = W;
    State->Mode = Mode;
    State->Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Automation/Lab")/Run/Mode);
    IFileManager::Get().MakeDirectory(*State->Dir,true);
    auto* Config = GetMutableDefault<UWorldMemoSettings>();
    Config->StorageRoot.Path=FPaths::GetPath(State->Dir)/TEXT("data");
    Config->Language = FParse::Param(FCommandLine::Get(),TEXT("JapaneseNotes"))
        ? EWorldMemoLanguage::Japanese : EWorldMemoLanguage::English;
    Config->bLightTheme=FParse::Param(FCommandLine::Get(),TEXT("LightNotes"));
    State->Began=FPlatformTime::Seconds();
    State->Next=State->Began+4.5;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([State](float Dt){return State->Tick(Dt);}));
}
#endif
