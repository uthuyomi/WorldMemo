#pragma once

#include "CoreMinimal.h"
#include "WorldMemoTypes.h"
#include "Containers/Ticker.h"

class APlayerController;
class UGameViewportClient;

struct FMemoPhoto
{
    TArray64<uint8> Bytes;
    FString Relative;
    FIntPoint Size = FIntPoint::ZeroValue;
    bool bReady = false;
    bool bFailed = false;
};

class FMemoCapture : public TSharedFromThis<FMemoCapture>
{
public:
    static FWorldMemo Snapshot(APlayerController* PC);
    static FString Package(const UObject* Object, const UWorld* World);
    static FVector Absolute(const UWorld* World, const FVector& Local);
    static FVector Local(const UWorld* World, const FVector& AbsolutePoint);

    ~FMemoCapture();
    void Begin(UGameViewportClient* Client, bool bEnabled, TFunction<void()> Show);
    void Cancel();
    TSharedPtr<FMemoPhoto> Photo;
private:
    void Captured(int32 W, int32 H, const TArray<FColor>& Pixels);
    void Compress(int32 W, int32 H, TArray<FColor> Pixels);
    void Unhook();
    bool Tick(float);
    FDelegateHandle Handle;
    FTSTicker::FDelegateHandle Timer;
    FString Path;
    double Deadline = 0;
    bool bReceived = false;
    bool bWithUI = false;
    uint64 FirstCleanFrame = 0;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    TFunction<void()> Present;
};
