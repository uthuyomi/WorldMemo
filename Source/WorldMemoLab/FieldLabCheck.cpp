#include "FieldLabCheck.h"

#if UE_BUILD_SHIPPING
#include "WorldMemoStore.h"
#include "WorldMemoSettings.h"
#include "WorldMemoSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// The standalone sample has a read-only negative test. It cannot enable features.
void RunFieldLabChecks(UWorld* W)
{
    FString Mode, Run;
    FGuid Guid;
    if (!FParse::Value(FCommandLine::Get(),TEXT("WorldMemoLab="),Mode) || Mode!=TEXT("shipping")
        || !FParse::Value(FCommandLine::Get(),TEXT("WorldMemoRun="),Run)
        || !FGuid::ParseExact(Run,EGuidFormats::Digits,Guid)) return;
    auto* PC = W->GetFirstPlayerController();
    auto* Player = PC ? PC->GetLocalPlayer() : nullptr;
    auto* Book = Player ? Player->GetSubsystem<UWorldMemoSubsystem>() : nullptr;
    FWorldMemoStore Db;
    const bool bOff = Player && !GetDefault<UWorldMemoSettings>()->Active() && !Db.OpenDefault()
        && (!Book || (!Book->IsNotebookOpen() && !Book->OpenQuickMemo()
            && !Book->OpenNotebook() && !Book->SetMarkersVisible(true)));
    const FString Dir = FPaths::ProjectSavedDir()/TEXT("Automation/Lab")/Run/Mode;
    IFileManager::Get().MakeDirectory(*Dir,true);
    const bool bWrote = FFileHelper::SaveStringToFile(bOff ? TEXT("PASS Shipping defaults") : TEXT("FAIL Shipping defaults"),
        *(Dir/TEXT("result.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FPlatformMisc::RequestExitWithStatus(false,bOff && bWrote ? 0 : 1);
}
#else
#include "WorldMemoStore.h"
#include "LabSlate.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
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
#include "HttpModule.h"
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
    TWeakObjectPtr<ACameraActor> ExternalCamera;
    bool bPreviousAutoCamera = true;
    TWeakObjectPtr<APawn> Body;
    FString Dir, Mode, Report, FirstId, Benchmark, GpuWindows;
    int64 GpuStart = 0;
    FString FirstBody = TEXT("柱と台座の継ぎ目を確認  /  Check the plinth seam");
    FVector Start = FVector::ZeroVector;
    int32 Step = 0, Frames = 0, Scale = 0, Phase = 0;
    double Next = 0, Began = 0, Last = 0, BeganForPanel = 0;
    bool Passed = true, bLogged = false;
    TArray<double> Samples, GameMs, GpuMs, Cpu;
    TUniquePtr<FArchive> Movie;
    int32 MovieFrame = 0;
    FWorldMemo Focus;
    TArray<FColor> Reference;
    FIntVector ReferenceSize = FIntVector(0);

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
    bool MatchesCleanView(const FString& Path)
    {
        FImage Image;
        if (!Reference.Num() || !FImageUtils::LoadImage(*Path,Image)
            || Image.SizeX<=0 || Image.SizeY<=0 || Image.NumSlices!=1) return false;
        Image.ChangeFormat(ERawImageFormat::BGRA8,EGammaSpace::sRGB);
        const auto Frame=Image.AsBGRA8();
        double Delta=0;
        constexpr int32 Width=40, Height=24;
        for (int32 J=0; J<Height; ++J)
            for (int32 I=0; I<Width; ++I)
            {
                const double X=(I+.5)/Width, Y=(J+.5)/Height;
                const FColor A = Reference[int32(Y*ReferenceSize.Y)*ReferenceSize.X+int32(X*ReferenceSize.X)];
                const FColor B = Frame[int32(Y*Image.SizeY)*Image.SizeX+int32(X*Image.SizeX)];
                Delta += FMath::Abs(int(A.R)-B.R)+FMath::Abs(int(A.G)-B.G)+FMath::Abs(int(A.B)-B.B);
            }
        Reference.Reset();
        Delta/=3.*Width*Height;
        Report+=FString::Printf(TEXT("additional capture sample MAE %.3f / 255\n"),Delta);
        return Delta < 15.;
    }
    void GameFocus()
    {
        FSlateApplication::Get().SetKeyboardFocus(World->GetGameViewport()->GetGameViewportWidget());
    }
    bool Click(const TCHAR* English, const TCHAR* Japanese)
    {
        auto Root = World->GetGameViewport()->GetGameViewportWidget();
        const FString Label = GetDefault<UWorldMemoSettings>()->Language == EWorldMemoLanguage::Japanese ? Japanese : English;
        if (!Root) return false;
        auto Button = FieldLabUI::FindButton(Root.ToSharedRef(),Label);
        if (!Button) return false;
        Button->SimulateClick();
        return true;
    }
    bool Bind()
    {
        if (!World.IsValid() || !World->GetGameViewport() || !World->GetGameViewport()->GetGameViewportWidget()) return false;
        PC = World->GetFirstPlayerController();
        if (!PC.IsValid() || (!PC->GetPawn() && Step!=23 && Step!=24 && Step!=27) || !PC->GetLocalPlayer()) return false;
        Memo=PC->GetLocalPlayer()->GetSubsystem<UWorldMemoSubsystem>();
        return Memo.IsValid();
    }
    bool Tick(float)
    {
        const double Now = FPlatformTime::Seconds();
        if (Now-Began > 320) { Mark(TEXT("timeout"),false);return Finish(); }
        if (Now<Next || !Bind()) return true;
#if WITH_EDITOR
        if (!Step && !MovieFrame && GShaderCompilingManager && GShaderCompilingManager->IsCompiling() && Now-Began<100)
            return true;
#endif
        if (Mode==TEXT("bench") || Mode==TEXT("gpu")) return Bench(Now);
        if (Mode==TEXT("shutdown"))
        {
            if (!Step)
            {
                GetMutableDefault<UWorldMemoSettings>()->bAutoCapture = false;
                FWorldMemoStore Store;
                FWorldMemoQuery EmptyQuery;
                TArray<FWorldMemo> EmptyPage;
                int32 Existing = -1;
                Mark(TEXT("empty isolated store"), Store.OpenDefault()
                    && Store.Query(EmptyQuery, EmptyPage, Existing) && Existing == 0);
                if (!Passed) return Finish();
                GameFocus();
                Mark(TEXT("quick entry"), Memo->OpenQuickMemo());
                if (!Passed) return Finish();
                Later(.35);
                return true;
            }
            if (!Memo->IsNotebookReady() && Now < Next+12.) return true;
            Mark(TEXT("quick painted"), Memo->IsNotebookReady());
            if (!Passed) return Finish();
            Type(TEXT("終了直前の保存 / Last frame"));
            Key(EKeys::Enter,true);
            Mark(TEXT("queued save"), Memo->IsNotebookOpen() && !Memo->IsNotebookReady());
            Mark(TEXT("queued markers"), Memo->SetMarkersVisible(true));
            // Exit before another tick. The external check also requires a zero
            // process exit and the exact committed row in this isolated store.
            return Finish();
        }
        if (Mode==TEXT("demo")) return Demo();
        // Wait for the operation being measured. Slow rendering or IO must not
        // turn a delayed widget into an unrelated key press on the next screen.
        if (Mode==TEXT("record") && Now < Next+12.)
        {
            const bool bOpening = Step==1 || Step==5 || Step==9 || Step==11 || Step==13
                || Step==15 || Step==16 || Step==17 || Step==18 || Step==19 || Step==20 || Step==21 || Step==26;
            const bool bClosing = Step==3 || Step==10 || Step==12 || Step==14;
            if (bOpening && !Memo->IsNotebookReady()) return true;
            if (bClosing && Memo->IsNotebookOpen()) return true;
        }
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
            const auto& Http = FHttpModule::Get();
            Mark(TEXT("offline host"),World->GetNetMode()==NM_Standalone && !World->GetNetDriver()
                && !Http.IsHttpEnabled() && Http.IsNullHttpEnabled());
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
            Mark(TEXT("quick painted"),Memo->IsNotebookReady());
            Mark(TEXT("paused"),UGameplayStatics::IsGamePaused(World.Get()));
            Mark(TEXT("input blocked"), PC->IsMoveInputIgnored() && PC->IsLookInputIgnored() && World->GetGameViewport()->IgnoreInput());
            Type(FirstBody);
            Later(.45);
            break;
        }
        case 2: Shot(TEXT("quick"));Key(EKeys::Enter,true);Later(1.);break;
        case 3:
        {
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
            Mark(TEXT("page painted"),Memo->IsNotebookReady());
            Shot(TEXT("notebook"));
            Mark(TEXT("details action"),Click(TEXT("Details"),TEXT("記録情報")));
            Step=28;Next=Now+.45;
            break;
        case 28:
            Shot(TEXT("details"));
            Key(EKeys::Escape);
            Mark(TEXT("leave details"),Memo->IsNotebookOpen());
            Key(EKeys::Escape);
            Mark(TEXT("escape from notebook"),!Memo->IsNotebookOpen());
            Step=5;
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
            auto PreviewNote = Memo->Snapshot();
            const FString* Source = PreviewNote.Metadata.Find(TEXT("worldmemo.previewOf"));
            Mark(TEXT("camera provenance"),Source && *Source==FirstId && PreviewNote.bHasPlayer && PreviewNote.bHasCamera
                && PreviewNote.InspectionOrigin().Equals(PreviewNote.Camera,.1) && !PreviewNote.CanUsePlayerPosition());
            PreviewNote.Body=TEXT("Review from the preview camera");
            Mark(TEXT("guard remote pawn"),Memo->SaveMemo(PreviewNote) && !Memo->Revisit(PreviewNote.Id)
                && PC->GetViewTarget()!=PC->GetPawn() && Memo->DeleteMemo(PreviewNote));
            Memo->EndCameraPreview();
            Mark(TEXT("leave preview context"),!Memo->Snapshot().IsPreviewRecord());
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
            if (VarForTest()) VarForTest()->Set(1,ECVF_SetByConsole);
            GetMutableDefault<UWorldMemoSettings>()->bIncludeUI=true;
            PC->SetControlRotation(FRotator(0,28,0));
            Step=22;
            Next=Now+.6;
            break;
        }
        case 22:
            Mark(TEXT("clean reference"),Pixels(Reference,ReferenceSize));
            Mark(TEXT("reopen for second capture"),Memo->OpenNotebook());
            Step=14; Later(.9);break;
        case 15:
            Mark(TEXT("attach action"), Click(TEXT("+ Capture"),TEXT("追加撮影")));
            Later(1.65);break;
        case 16:
            Mark(TEXT("second image"),Total==1 && List[0].Images.Num()==2);
            Mark(TEXT("own UI excluded"),Total==1 && List[0].Images.Num()==2
                && MatchesCleanView(Db.Root()/List[0].Images[1]));
            Mark(TEXT("compare action"), Click(TEXT("Compare"),TEXT("比較")));
            Later(.85);break;
        case 17:
            Shot(TEXT("compare"));
            Mark(TEXT("expand action"),Click(TEXT("Expand"),TEXT("拡大")));
            Later(.65);break;
        case 18:
            Shot(TEXT("expanded"));
            Key(EKeys::Escape);
            Mark(TEXT("leave expanded view"),Memo->IsNotebookOpen());
            Later(.65);break;
        case 19:
            Mark(TEXT("detach action"), Click(TEXT("Detach"),TEXT("添付解除")));
            Mark(TEXT("save action"), Click(TEXT("Save"),TEXT("保存")));
            Later(.9);break;
        case 20:
            Mark(TEXT("detach saved"),Total==1 && List[0].Images.Num()==1 && List[0].Images==Focus.Images);
            Mark(TEXT("undo action"),Click(TEXT("Undo edit"),TEXT("編集を戻す")));
            Later(.65);break;
        case 21:
            Mark(TEXT("undo restores attachment"),Total==1 && List[0].Images.Num()==2);
            Key(EKeys::Escape);
            Body=PC->GetPawn();
            Start=Body->GetActorLocation();
            ExternalCamera=World->SpawnActor<ACameraActor>(Start+FVector(-260,55,185),FRotator(-7,0,0));
            Mark(TEXT("camera actor"),ExternalCamera.IsValid());
            if(!ExternalCamera.IsValid())return Finish();
            ExternalCamera->GetCameraComponent()->SetFieldOfView(67);
            ExternalCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
            PC->SetViewTarget(ExternalCamera.Get());
            Step=23;Next=Now+.45;
            break;
        case 23:
        {
            auto Third=Memo->Snapshot();
            Mark(TEXT("offset third-person view"),Third.bHasPlayer && Third.bHasCamera && Third.Player.Equals(Start,.2)
                && Third.Camera.Equals(ExternalCamera->GetActorLocation(),.2)
                && FMath::Abs(Third.Fov-67.)<.2 && Third.CanUsePlayerPosition());
            bPreviousAutoCamera=PC->bAutoManageActiveCameraTarget;
            PC->bAutoManageActiveCameraTarget=false;
            PC->UnPossess();
            // Allow the default controller to finish changing play state before
            // binding our free camera. It may reset its view on the next tick.
            Step=27;Next=Now+.4;
            break;
        }
        case 27:
            ExternalCamera->SetActorLocation(Start+FVector(-35,-340,265));
            PC->SetViewTarget(ExternalCamera.Get());
            Step=24;Next=Now+.5;
            break;
        case 24:
        {
            auto Free=Memo->Snapshot();
            Free.Body=TEXT("Free camera test");
            Mark(TEXT("free view target"),!PC->GetPawn() && PC->GetViewTarget()==ExternalCamera.Get());
            Mark(TEXT("free camera without pawn"),!Free.bHasPlayer && Free.bHasCamera && FMath::Abs(Free.Fov-67.)<.2
                && Free.Camera.Equals(ExternalCamera->GetActorLocation(),.2) && Free.InspectionOrigin().Equals(Free.Camera));
            Mark(TEXT("save without pawn"),Memo->SaveMemo(Free) && !Memo->Revisit(Free.Id) && Memo->DeleteMemo(Free));
            if (!Body.IsValid()) { Mark(TEXT("recover pawn"),false);return Finish(); }
            PC->bAutoManageActiveCameraTarget=bPreviousAutoCamera;
            PC->Possess(Body.Get());
            PC->SetViewTarget(Body.Get());
            ExternalCamera->Destroy();
            Later(.4);
            break;
        }
        case 25:
        {
            auto* C=GetMutableDefault<UWorldMemoSettings>();
            C->bAutoCapture=false;
            C->bPauseWhileWriting=true;
            PC->SetIgnoreMoveInput(true);
            PC->SetIgnoreLookInput(true);
            PC->SetShowMouseCursor(true);
            World->GetGameViewport()->SetIgnoreInput(true);
            Mark(TEXT("external pause"),PC->SetPause(true));
            Mark(TEXT("nested overlay"),Memo->OpenQuickMemo());
            Later(.4);
            break;
        }
        case 26:
            Key(EKeys::Escape);
            Mark(TEXT("prior UI ownership preserved"),!Memo->IsNotebookOpen() && PC->IsMoveInputIgnored()
                && PC->IsLookInputIgnored() && PC->bShowMouseCursor && World->GetGameViewport()->IgnoreInput()
                && UGameplayStatics::IsGamePaused(World.Get()));
            PC->SetPause(false);
            PC->SetIgnoreMoveInput(false);
            PC->SetIgnoreLookInput(false);
            PC->SetShowMouseCursor(false);
            World->GetGameViewport()->SetIgnoreInput(false);
            Mark(TEXT("balanced input counters"),!PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored());
            return Finish();
        }
        return true;
    }
    IConsoleVariable* VarForTest() const
    {
        return IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenshotDelegate"));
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
        || !(Mode==TEXT("record") || Mode==TEXT("reopen") || Mode==TEXT("bench") || Mode==TEXT("demo")
            || Mode==TEXT("shutdown") || Mode==TEXT("gpu"))) return;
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
