#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "WorldPartition/WorldPartitionStreamingSource.h"
#include "WorldMemoTypes.h"

class ACameraActor;
class APlayerController;
class UWorldPartitionSubsystem;
class ULevelStreaming;

class FMemoTravel : public IWorldPartitionStreamingSourceProvider, public TSharedFromThis<FMemoTravel>
{
public:
    virtual ~FMemoTravel();
    bool Start(APlayerController* Controller, const FWorldMemo& Memo, bool bViewOnly, TFunction<void(bool,FString)> Result);
    void Stop();
    void DescribePreview(APlayerController* Controller, FWorldMemo& Out) const;
    virtual bool GetStreamingSource(FWorldPartitionStreamingSource& Out) const override;
    virtual const UObject* GetStreamingSourceOwner() const override;

private:
    void ReleaseSource();
    bool Step(float);
    bool Finish(bool bOk, const FString& Reason);
    bool Move(const FVector& Position);
    bool Allowed() const;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<UWorldPartitionSubsystem> Partition;
    TWeakObjectPtr<ULevelStreaming> Level;
    TWeakObjectPtr<ACameraActor> Preview;
    TWeakObjectPtr<AActor> Previous;
    FWorldMemo Note;
    FTSTicker::FDelegateHandle Timer;
    TFunction<void(bool,FString)> Callback;
    double Started = 0;
    bool bCamera = false;
    bool bLevelRequested = false;
    bool bWasLoaded = false;
    bool bWasVisible = false;
};
