#include "MemoTasks.h"
#include "Misc/CoreDelegates.h"
#include "WorldMemoSettings.h"
#include "Modules/ModuleManager.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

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
    TUniqueFunction<void()> Done;
    TUniqueFunction<void()> Work;
    TUniqueFunction<bool()> CanStart;

    void TryStart()
    {
        if (CanStart && !CanStart()) return;
        CanStart = nullptr;
        Future = Async(EAsyncExecution::ThreadPool, MoveTemp(Work));
    }
};

// Removing a ticker suppresses callbacks but can leave its delegate alive until
// the next tick, or until the process exits. In particular, a TFuture owns a
// pooled event that must be released before the engine tears the pool down.
// Only this queue owns jobs. The ticker has no ownership of futures or widgets.
class FJobQueue final
{
    FTSTicker& Clock;
    FTSTicker::FDelegateHandle Tick;
    TArray<TUniquePtr<FJob>> Pending;
    bool bClosing = false;

    bool Poll(float)
    {
        check(IsInGameThread());
        TArray<TUniqueFunction<void()>> Ready;
        for (int32 I = Pending.Num() - 1; I >= 0; --I)
        {
            if (!Pending[I]->Future.IsValid()) Pending[I]->TryStart();
            if (!Pending[I]->Future.IsReady()) continue;
            Ready.Add(MoveTemp(Pending[I]->Done));
            Pending.RemoveAt(I, 1, EAllowShrinking::No);
        }
        // A completion may queue more work. Finish iterating before calling it.
        for (int32 I = Ready.Num() - 1; I >= 0 && !bClosing; --I) Ready[I]();
        if (!Pending.IsEmpty()) return true;
        Tick.Reset();
        return false;
    }

public:
    explicit FJobQueue(FTSTicker& InClock) : Clock(InClock) {}
    ~FJobQueue() { if (!bClosing) Drain(); }

    bool Submit(TUniqueFunction<void()> Work, TUniqueFunction<void()> Done,
                TUniqueFunction<bool()> CanStart = nullptr)
    {
        check(IsInGameThread());
        if (bClosing) return false;
        auto Job = MakeUnique<FJob>();
        Job->Done = MoveTemp(Done);
        Job->Work = MoveTemp(Work);
        Job->CanStart = MoveTemp(CanStart);
        Job->TryStart();
        Pending.Add(MoveTemp(Job));
        if (!Tick.IsValid()) Tick = Clock.AddTicker(FTickerDelegate::CreateRaw(this, &FJobQueue::Poll));
        return true;
    }

    void Drain()
    {
        check(IsInGameThread());
        bClosing = true;
        if (Tick.IsValid()) FTSTicker::RemoveTicker(Tick);
        Tick.Reset();
        for (const auto& Job : Pending) if (Job->Future.IsValid()) Job->Future.Wait();
        // A quick save may still be waiting for optional image compression.
        // Persist the captured text even if Slate receives no further ticks.
        for (const auto& Job : Pending) if (!Job->Future.IsValid()) Job->Work();
        Pending.Empty();
    }
};

static TUniquePtr<FJobQueue> Queue;

void Run(TUniqueFunction<void()> Work, TUniqueFunction<void()> Done, TUniqueFunction<bool()> CanStart)
{
    check(IsInGameThread());
    if (Queue) Queue->Submit(MoveTemp(Work), MoveTemp(Done), MoveTemp(CanStart));
}

void Drain()
{
    if (Queue) Queue->Drain();
}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldMemoQueueShutdown, "WorldMemo.Runtime.ShutdownBetweenTicks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWorldMemoQueueShutdown::RunTest(const FString&)
{
    FTSTicker TestClock;
    const auto Worker = MakeShared<int32>(0);
    const auto Completions = MakeShared<int32>(0);
    TWeakPtr<int32> Captured;
    {
        MemoTasks::FJobQueue Local(TestClock);
        {
            const auto Payload = MakeShared<int32>(1);
            Captured = Payload;
            TestTrue(TEXT("Accepted before shutdown"), Local.Submit(
                [Worker]() { ++*Worker; },
                [Payload, Completions]() { *Completions += *Payload; }));
        }
        TestTrue(TEXT("Callback owns its payload"), Captured.IsValid());
        const auto TextWrites = MakeShared<int32>(0);
        TestTrue(TEXT("Accepted while optional capture is pending"), Local.Submit(
            [TextWrites]() { ++*TextWrites; }, [Completions]() { ++*Completions; }, []() { return false; }));
        TestEqual(TEXT("Save waits for capture during normal play"), *TextWrites, 0);
        Local.Drain();
        TestEqual(TEXT("Worker finished"), *Worker, 1);
        TestEqual(TEXT("Pending text persisted during shutdown"), *TextWrites, 1);
        TestFalse(TEXT("Payload released without another tick"), Captured.IsValid());
        TestEqual(TEXT("UI callback suppressed during shutdown"), *Completions, 0);
        TestFalse(TEXT("No late submissions"), Local.Submit([]() {}, []() {}));
        Local.Drain();
        TestEqual(TEXT("No second write"), *TextWrites, 1);
    }
    TestClock.Tick(0.1f);
    TestEqual(TEXT("Removed delegate stays inactive after destruction"), *Completions, 0);
    return true;
}
#endif

class FWorldMemoModule : public IModuleInterface
{
    FDelegateHandle Quit;
    virtual void StartupModule() override
    {
        MemoTasks::Queue = MakeUnique<MemoTasks::FJobQueue>(FTSTicker::GetCoreTicker());
        Quit = FCoreDelegates::OnEnginePreExit.AddStatic(&MemoTasks::Drain);
    }
    virtual void ShutdownModule() override
    {
        FCoreDelegates::OnEnginePreExit.Remove(Quit);
        MemoTasks::Drain();
        MemoTasks::Queue.Reset();
    }
};

IMPLEMENT_MODULE(FWorldMemoModule, WorldMemoRuntime)
