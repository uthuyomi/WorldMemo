#include "MemoTravel.h"
#include "MemoCapture.h"
#include "WorldMemoSettings.h"
#include "WorldMemoStore.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"

FMemoTravel::~FMemoTravel() { Stop(); }

void FMemoTravel::DescribePreview(APlayerController* Controller, FWorldMemo& Out) const
{
    if (Controller && PC.Get()==Controller && Preview.IsValid() && Controller->GetViewTarget()==Preview.Get())
        Out.Metadata.Add(TEXT("worldmemo.previewOf"), Note.Id);
}

bool FMemoTravel::Allowed() const
{
#if UE_BUILD_SHIPPING
    return false;
#else
    const auto* Settings = GetDefault<UWorldMemoSettings>();
    return Settings->Active() && Settings->bAllowTravel && PC.IsValid() && World.IsValid()
        && PC->GetWorld() == World.Get() && PC->IsLocalController() && PC->HasAuthority()
        && World->GetNetMode() == NM_Standalone && World->IsGameWorld()
        && Note.Project == FWorldMemoStore::ProjectKey() && !Note.Map.IsEmpty()
        && Note.Map == FMemoCapture::Package(World.Get(), World.Get());
#endif
}

bool FMemoTravel::GetStreamingSource(FWorldPartitionStreamingSource& Out) const
{
    if (!World.IsValid()) return false;
    Out = FWorldPartitionStreamingSource(TEXT("WorldMemo"), FMemoCapture::Local(World.Get(), bCamera ? Note.Camera : Note.Player),
        Note.CameraRotation, EStreamingSourceTargetState::Activated, false, EStreamingSourcePriority::High, false);
    return true;
}
const UObject* FMemoTravel::GetStreamingSourceOwner() const { return PC.Get(); }

bool FMemoTravel::Start(APlayerController* Controller, const FWorldMemo& Memo, bool bViewOnly, TFunction<void(bool,FString)> Result)
{
    if (!Controller || Timer.IsValid() || (bViewOnly ? !Memo.bHasCamera : !Memo.CanUsePlayerPosition())) return false;
    Stop();
    PC = Controller;
    World = Controller->GetWorld();
    Note = Memo;
    bCamera = bViewOnly;
    if (!Allowed()) return false;
    const FVector Target = FMemoCapture::Local(World.Get(), bCamera ? Note.Camera : Note.Player);
    if (Target.ContainsNaN() || Target.GetAbsMax() > HALF_WORLD_MAX) return false;
    if (World->GetWorldPartition())
    {
        Partition = World->GetSubsystem<UWorldPartitionSubsystem>();
        if (!Partition.IsValid()) return false;
        Partition->RegisterStreamingSourceProvider(this);
    }
    // Only request levels already declared by the host. Never resolve an imported asset path.
    if (!Note.Level.IsEmpty() && Note.Level != Note.Map && !World->GetWorldPartition())
    {
        for (ULevelStreaming* L : World->GetStreamingLevels())
        {
            if (!L) continue;
            FString PackageName = L->GetWorldAssetPackageName();
            if (!World->StreamingLevelsPrefix.IsEmpty()) PackageName.ReplaceInline(*World->StreamingLevelsPrefix, TEXT(""));
            if (PackageName != Note.Level) continue;
            Level = L;
            bWasLoaded = L->ShouldBeLoaded();
            bWasVisible = L->ShouldBeVisible();
            bLevelRequested = true;
            L->SetShouldBeLoaded(true);
            L->SetShouldBeVisible(true);
            break;
        }
        if (!Level.IsValid()) return false;
    }
    Callback = MoveTemp(Result);
    Started = FPlatformTime::Seconds();
    Timer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FMemoTravel::Step), .05f);
    return true;
}

void FMemoTravel::ReleaseSource()
{
    if (Partition.IsValid()) Partition->UnregisterStreamingSourceProvider(this);
    Partition.Reset();
    if (bLevelRequested && Level.IsValid())
    {
        Level->SetShouldBeVisible(bWasVisible);
        Level->SetShouldBeLoaded(bWasLoaded);
    }
    Level.Reset();
    bLevelRequested = false;
}

void FMemoTravel::Stop()
{
    if (Timer.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(Timer);
    Timer.Reset();
    Callback = nullptr;
    if (Preview.IsValid())
    {
        if (PC.IsValid() && PC->GetViewTarget() == Preview.Get())
            PC->SetViewTarget(Previous.IsValid() ? Previous.Get() : PC->GetPawn());
        Preview->Destroy();
    }
    Preview.Reset();
    Previous.Reset();
    ReleaseSource();
}

bool FMemoTravel::Finish(bool bOk, const FString& Reason)
{
    Timer.Reset();
    // A host streaming volume or the player's source takes over after successful movement.
    if (bOk && !bCamera) bLevelRequested = false;
    if (!bOk || !bCamera) ReleaseSource();
    auto Done = MoveTemp(Callback);
    if (Done) Done(bOk, Reason);
    return false;
}

bool FMemoTravel::Step(float)
{
    if (!Allowed()) return Finish(false, TEXT("context"));
    const double Elapsed = FPlatformTime::Seconds() - Started;
    if (Elapsed > 12.) return Finish(false, TEXT("timeout"));
    if (Elapsed < .25 || (Partition.IsValid() && !Partition->IsStreamingCompleted(this))
        || (bLevelRequested && (!Level.IsValid() || !Level->IsLevelLoaded() || !Level->IsLevelVisible()))) return true;
    const FVector P = FMemoCapture::Local(World.Get(), bCamera ? Note.Camera : Note.Player);
    if (P.ContainsNaN() || P.GetAbsMax() > HALF_WORLD_MAX) return Finish(false, TEXT("bounds"));
    if (!bCamera)
    {
        const bool bMoved = Move(P);
        return Finish(bMoved, bMoved ? TEXT("moved") : TEXT("unsafe"));
    }
    FCollisionQueryParams Q(SCENE_QUERY_STAT(WorldMemoCamera), false, PC->GetPawn());
    if (World->OverlapBlockingTestByChannel(P, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(5), Q))
        return Finish(false, TEXT("blocked"));
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Preview = World->SpawnActor<ACameraActor>(P, Note.CameraRotation, Params);
    if (!Preview.IsValid()) return Finish(false, TEXT("camera"));
    Preview->GetCameraComponent()->SetConstraintAspectRatio(false);
    if (Note.Fov > 1 && Note.Fov < 179) Preview->GetCameraComponent()->SetFieldOfView(float(Note.Fov));
    Previous = PC->GetViewTarget();
    PC->SetViewTarget(Preview.Get());
    return Finish(true, TEXT("preview"));
}

bool FMemoTravel::Move(const FVector& Position)
{
    APawn* Pawn = PC->GetPawn();
    if (!Pawn || !Pawn->HasAuthority() || Pawn->GetAttachParentActor()) return false;
    auto* Body = Cast<UPrimitiveComponent>(Pawn->GetRootComponent());
    if (!Body || !Body->IsQueryCollisionEnabled() || Body->IsSimulatingPhysics()) return false;
    const auto* Capsule = Cast<UCapsuleComponent>(Body);
    const auto* Ball = Cast<USphereComponent>(Body);
    if (!Capsule && !Ball) return false; // irregular pawns need a host-defined relocation policy
    const float Radius = Capsule ? Capsule->GetScaledCapsuleRadius() : Ball->GetScaledSphereRadius();
    const float Half = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : Radius;
    if (Radius < 1 || Half > 2000 || Half < Radius) return false;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(WorldMemoFloor), false, Pawn);
    FHitResult Floor;
    const FVector Down(0,0,Half + (Ball ? 180 : 50));
    if (!World->LineTraceSingleByChannel(Floor, Position, Position - Down, ECC_Pawn, Q)
        || Floor.bStartPenetrating || Floor.ImpactNormal.Z < .75 || Floor.Distance < Half - 6) return false;
    const FVector Dest = Floor.ImpactPoint + FVector(0,0,Half + 3);
    const auto Shape = FCollisionShape::MakeCapsule(Radius + 1, Half + 1);
    const FRotator Facing(0, Note.PlayerRotation.Yaw, 0);
    if (World->OverlapBlockingTestByChannel(Dest, FQuat::Identity, ECC_Pawn, Shape, Q)
        || World->OverlapBlockingTestByProfile(Dest, FQuat::Identity, Body->GetCollisionProfileName(), Shape, Q)) return false;
    if (!Pawn->TeleportTo(Dest, Facing, false, true)) return false;
    if (auto* Movement = Pawn->GetMovementComponent()) Movement->StopMovementImmediately();
    if (Note.bHasCamera) PC->SetControlRotation(Note.CameraRotation);
    return true;
}
