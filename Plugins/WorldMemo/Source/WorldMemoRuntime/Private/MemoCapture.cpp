#include "MemoCapture.h"
#include "MemoTasks.h"
#include "WorldMemoSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Level.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/WidgetPath.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GeneralProjectSettings.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/EngineVersion.h"
#include "Modules/ModuleManager.h"
#include "UnrealClient.h"
#include "UObject/Package.h"
#include "Widgets/SViewport.h"

FString FMemoCapture::Package(const UObject* Obj, const UWorld* World)
{
    if (!Obj) return {};
    FString Name = Obj->GetOutermost()->GetName();
    if (World && !World->StreamingLevelsPrefix.IsEmpty())
        Name.ReplaceInline(*World->StreamingLevelsPrefix, TEXT(""), ESearchCase::CaseSensitive);
    return Name;
}
FVector FMemoCapture::Absolute(const UWorld* W, const FVector& P) { return W ? P + FVector(W->OriginLocation) : P; }
FVector FMemoCapture::Local(const UWorld* W, const FVector& P) { return W ? P - FVector(W->OriginLocation) : P; }

FWorldMemo FMemoCapture::Snapshot(APlayerController* PC)
{
    FWorldMemo N;
    N.Id = FWorldMemoStore::NewId();
    N.CreatedUtc = N.UpdatedUtc = FDateTime::UtcNow().ToIso8601();
    N.Project = FWorldMemoStore::ProjectKey();
    N.EngineVersion = FEngineVersion::Current().ToString();
    N.ProjectVersion = GetDefault<UGeneralProjectSettings>()->ProjectVersion;
    const auto* Settings = GetDefault<UWorldMemoSettings>();
    if (!Settings->Categories.IsEmpty()) N.Category = Settings->Categories[0];
    N.Build = Settings->BuildLabel;
    if (N.Build.IsEmpty()) N.Build = FString(FPlatformProperties::PlatformName()) + TEXT("-") +
        LexToString(FApp::GetBuildConfiguration()) + TEXT("-") + FApp::GetBuildVersion();
    if (!PC || !PC->GetWorld()) return N;
    UWorld* W = PC->GetWorld();
    N.Map = Package(W, W);
    N.MapName = FPaths::GetCleanFilename(N.Map);
    APawn* Pawn = PC->GetPawn();
    if (Pawn)
    {
        N.bHasPlayer = true;
        N.Player = Absolute(W, Pawn->GetActorLocation());
        N.PlayerRotation = Pawn->GetActorRotation();
    }
    FVector Lens = FVector::ZeroVector;
    FRotator Rotation = PC->GetControlRotation();
    PC->GetPlayerViewPoint(Lens, Rotation);
    if (Lens.ContainsNaN() || Rotation.ContainsNaN()) return N;
    N.bHasCamera = true;
    N.Camera = Absolute(W, Lens);
    N.CameraRotation = Rotation.GetNormalized();
    if (PC->PlayerCameraManager) N.Fov = PC->PlayerCameraManager->GetFOVAngle();
    FHitResult Hit;
    FCollisionQueryParams Filter(SCENE_QUERY_STAT(WorldMemoCentre), true, Pawn);
    if (W->LineTraceSingleByChannel(Hit, Lens, Lens + Rotation.Vector() * 500000., ECC_Visibility, Filter))
    {
        N.bHasHit = true;
        N.Hit = Absolute(W, Hit.ImpactPoint);
        if (AActor* A = Hit.GetActor())
        {
            N.Actor = A->GetPathName();
            N.Level = Package(A->GetLevel(), W);
            if (!W->StreamingLevelsPrefix.IsEmpty()) N.Actor.ReplaceInline(*W->StreamingLevelsPrefix, TEXT(""));
        }
        if (auto* C = Hit.GetComponent())
        {
            N.Component = C->GetName();
            if (auto* Mesh = Cast<UStaticMeshComponent>(C)) N.Asset = GetPathNameSafe(Mesh->GetStaticMesh());
            else if (auto* Skinned = Cast<USkinnedMeshComponent>(C)) N.Asset = GetPathNameSafe(Skinned->GetSkinnedAsset());
        }
    }
    return N;
}

FMemoCapture::~FMemoCapture() { Cancel(); }

void FMemoCapture::Unhook()
{
    if (Handle.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(Handle);
    Handle.Reset();
    if (!Path.IsEmpty() && FScreenshotRequest::IsScreenshotRequested()
        && FScreenshotRequest::GetFilename()==Path) FScreenshotRequest::Reset();
    Path.Reset();
}
void FMemoCapture::Cancel()
{
    Unhook();
    if (Timer.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(Timer);
    Timer.Reset();
    Present = nullptr;
    Photo.Reset();
}

void FMemoCapture::Begin(UGameViewportClient* Client, bool bEnabled, TFunction<void()> Show)
{
    Cancel();
    Viewport = Client;
    bReceived = !bEnabled;
    bWithUI = bEnabled && GetDefault<UWorldMemoSettings>()->bIncludeUI;
    // A UI screenshot reads the composited viewport. Let a full frame pass
    // after hiding our own notebook or pins, including requests from Tick.
    FirstCleanFrame = GFrameCounter + 2;
    Present = MoveTemp(Show);
    Deadline = FPlatformTime::Seconds() + 1.5;
    Timer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FMemoCapture::Tick));
    if (!bEnabled) return;
    Photo = MakeShared<FMemoPhoto>();
    const auto* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenshotDelegate"));
    if (!Client || !Client->Viewport || !FSlateApplication::IsInitialized() || GIsHighResScreenshot
        || FScreenshotRequest::IsScreenshotRequested() || Client->Viewport->GetSceneHDREnabled()
        || !FModuleManager::Get().LoadModule(TEXT("ImageWrapper"))
        || (!bWithUI && ((CVar && CVar->GetInt() == 0) || UGameViewportClient::OnScreenshotCaptured().IsBound())))
    {
        bReceived = Photo->bFailed = true;
        return;
    }
    if (bWithUI) return; // capture the game widget only, never a surrounding editor window
    Handle = UGameViewportClient::OnScreenshotCaptured().AddSP(this, &FMemoCapture::Captured);
    Path = FPaths::ProjectSavedDir() / TEXT("WorldMemo/Capture") / (FWorldMemoStore::NewId()+TEXT(".png"));
    FScreenshotRequest::RequestScreenshot(Path, false, false, false);
    Path = FScreenshotRequest::GetFilename();
}

void FMemoCapture::Captured(int32 W, int32 H, const TArray<FColor>& Pixels)
{
    if (!Photo || bReceived || FScreenshotRequest::GetFilename() != Path) return;
    if (W < 1 || H < 1 || int64(W) * H > 35840000 || int64(W) * H != Pixels.Num())
        bReceived = Photo->bFailed = true;
    else Compress(W, H, Pixels);
}

void FMemoCapture::Compress(int32 W, int32 H, TArray<FColor> Pixels)
{
    bReceived = true;
    const auto* Settings = GetDefault<UWorldMemoSettings>();
    const bool Jpeg = Settings->bUseJpeg;
    const int32 Edge = FMath::Clamp(Settings->MaxImageEdge, 0, 8192);
    const int32 Quality = Jpeg ? FMath::Clamp(Settings->JpegQuality, 1, 100) : 0;
    const double Scale = Edge ? FMath::Min(1., double(Edge)/FMath::Max(W,H)) : 1.;
    const int32 X = FMath::Max(1, FMath::RoundToInt(Scale * W)), Y = FMath::Max(1, FMath::RoundToInt(Scale * H));
    Photo->Size = FIntPoint(X,Y);
    Photo->Relative = TEXT("images/") + FWorldMemoStore::NewId() + (Jpeg ? TEXT(".jpg") : TEXT(".png"));
    const auto Data = MakeShared<TArray64<uint8>>();
    MemoTasks::Run([Data, Pixels = MoveTemp(Pixels), W,H,X,Y,Jpeg,Quality]() mutable
    {
        for (FColor& C : Pixels) C.A = 255;
        TArray<FColor> Small;
        if (W != X || H != Y) FImageUtils::ImageResize(W,H,Pixels,X,Y,Small,true);
        const FImageView View(Small.IsEmpty() ? Pixels.GetData() : Small.GetData(), X, Y);
        if (!FImageUtils::CompressImage(*Data, Jpeg ? TEXT("jpg") : TEXT("png"), View, Quality)) Data->Reset();
    }, [Slot = Photo, Data]()
    {
        Slot->Bytes = MoveTemp(*Data);
        Slot->bFailed = Slot->Bytes.Num() <= 16;
        Slot->bReady = !Slot->bFailed;
    });
}

bool FMemoCapture::Tick(float)
{
    if (bWithUI && !bReceived && Viewport.IsValid() && FSlateApplication::IsInitialized()
        && GFrameCounter >= FirstCleanFrame)
    {
        FWidgetPath VisiblePath;
        TArray<FColor> Pixels;
        FIntVector Size(0);
        auto Widget = Viewport->GetGameViewportWidget();
        if (Widget && FSlateApplication::Get().GeneratePathToWidgetUnchecked(Widget.ToSharedRef(),VisiblePath)
            && FSlateApplication::Get().TakeScreenshot(Widget.ToSharedRef(), Pixels, Size)
            && Size.X > 0 && Size.Y > 0 && int64(Size.X)*Size.Y == Pixels.Num() && Pixels.Num() <= 35840000)
            Compress(Size.X, Size.Y, MoveTemp(Pixels));
        else bReceived = Photo->bFailed = true;
    }
    if (!bReceived && FPlatformTime::Seconds() < Deadline) return true;
    if (!bReceived && Photo) Photo->bFailed = true;
    Unhook();
    Timer.Reset();
    auto Show = MoveTemp(Present);
    if (Show) Show();
    return false;
}
