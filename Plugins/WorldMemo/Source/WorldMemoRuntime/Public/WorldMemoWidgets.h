#pragma once

#include "CoreMinimal.h"
#include "WorldMemoTypes.h"

class SWidget;

/** The editor and game share these widgets. Bind only operations the host allows. */
struct WORLDMEMORUNTIME_API FWorldMemoPanelActions
{
    TFunction<void()> Close;
    TFunction<void(const FWorldMemo&)> Saved;
    TFunction<bool(const FWorldMemo&)> Locate;
    TFunction<bool(const FWorldMemo&, bool)> Travel;
    TFunction<void(const FWorldMemo&, TFunction<void(bool)>)> Attach;
    TFunction<void()> EndView;
    TFunction<FVector()> Origin;
    TFunction<FString()> Map;
    bool bEditor = false;
};

namespace WorldMemoWidgets
{
    WORLDMEMORUNTIME_API TSharedRef<SWidget> Notebook(const FWorldMemoPanelActions& Actions, const FString& InitialId = FString());
    WORLDMEMORUNTIME_API bool Japanese();
    WORLDMEMORUNTIME_API FString Label(const FString& Token);
}
