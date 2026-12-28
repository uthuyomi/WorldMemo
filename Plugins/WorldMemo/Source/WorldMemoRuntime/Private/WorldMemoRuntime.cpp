#include "MemoTasks.h"
#include "Misc/CoreDelegates.h"
#include "WorldMemoSettings.h"
#include "Modules/ModuleManager.h"

FMemoLocation FMemoLocation::Current()
{
    if (!GetDefault<UWorldMemoSettings>()->Active()) return {};
    return { FWorldMemoStore::DefaultRoot(), FWorldMemoStore::ProjectKey(), GetDefault<UWorldMemoSettings>()->QuotaMiB };
}

namespace MemoTasks
{
struct FJob
{
    TFuture<void> Future;
    FTSTicker::FDelegateHandle Tick;
    TUniqueFunction<void()> Done;
};
static TArray<TSharedPtr<FJob>> Jobs;

void Run(TUniqueFunction<void()> Work, TUniqueFunction<void()> Done)
{
    check(IsInGameThread());
    auto Job = MakeShared<FJob>();
    Jobs.Add(Job);
    Job->Done = MoveTemp(Done);
    Job->Future = Async(EAsyncExecution::ThreadPool, MoveTemp(Work));
    Job->Tick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Job](float)
    {
        if (!Job->Future.IsReady()) return true;
        Jobs.Remove(Job);
        Job->Done();
        return false;
    }));
}

void Drain()
{
    for (const auto& Job : Jobs)
    {
        FTSTicker::GetCoreTicker().RemoveTicker(Job->Tick);
        Job->Future.Wait();
    }
    Jobs.Empty();
}
}

class FWorldMemoModule : public IModuleInterface
{
    FDelegateHandle Quit;
    virtual void StartupModule() override
    {
        Quit = FCoreDelegates::OnEnginePreExit.AddStatic(&MemoTasks::Drain);
    }
    virtual void ShutdownModule() override
    {
        FCoreDelegates::OnEnginePreExit.Remove(Quit);
        MemoTasks::Drain();
    }
};

IMPLEMENT_MODULE(FWorldMemoModule, WorldMemoRuntime)
