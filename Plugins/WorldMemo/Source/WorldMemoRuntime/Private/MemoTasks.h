#pragma once

#include "CoreMinimal.h"
#include "Async/Async.h"
#include "Containers/Ticker.h"
#include "WorldMemoStore.h"

struct FMemoLocation
{
    FString Path;
    FString Project;
    int32 Quota = 0;
    static FMemoLocation Current();
    bool Connect(FWorldMemoStore& Store) const { return Store.Open(Path, Project, Quota); }
};

namespace MemoTasks
{
    // The task owns only plain data. Continuations execute on the game thread.
    // Optional CanStart checks plain data on the game thread until it's ready.
    // During shutdown deferred Work must be able to run without its optional data.
    void Run(TUniqueFunction<void()> Work, TUniqueFunction<void()> Done,
             TUniqueFunction<bool()> CanStart = nullptr);
    void Drain();
}
