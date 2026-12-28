// The optional gpu session records the UTC sampling windows for external
// Windows counters. The regular, uncapped bench does not read the wall clock.
bool FRun::Bench(double Now)
{
    static constexpr int32 Sizes[] = {100,1000,10000};
    static const TCHAR* Names[] = {TEXT("idle"),TEXT("notebook"),TEXT("markers")};
    const int32 Count = Sizes[Scale];
    auto Mean = [](const TArray<double>& Values)
    {
        double Sum = 0;
        for (double X : Values) Sum += X;
        return Values.IsEmpty() ? -1. : Sum/Values.Num();
    };
    if (Step==0)
    {
        if (!Scale) Benchmark = TEXT("count,phase,frames,frame_mean_ms,frame_p95_ms,game_mean_ms,gpu_mean_ms,cpu_process_percent,rss_mib,private_mib\n");
        FWorldMemoStore Db;
        FWorldMemoQuery Q;
        Q.Limit = 32;
        TArray<FWorldMemo> Page;
        int32 Existing = 0;
        if (!Db.OpenDefault() || !Db.Query(Q,Page,Existing) || Existing >= Count)
        {
            Mark(TEXT("Use a fresh run ID for benchmarks"),false);return Finish();
        }
        auto Seed = Memo->Snapshot();
        Seed.Revision = 1;
        Seed.Body = TEXT("Inspection · 広場のタイルと柱の継ぎ目を確認");
        Seed.Tags = {TEXT("courtyard"),TEXT("geometry")};
        FRandomStream Random(Count);
        FString Json = TEXT("{\"schemaVersion\":1,\"notes\":[");
        while (Existing < Count-1)
        {
            Seed.Id = FWorldMemoStore::NewId();
            Seed.Severity = Existing % 6;
            Seed.Player.X = Random.FRandRange(-5000.f,5000.f);
            Seed.Player.Y = Random.FRandRange(-5000.f,5000.f);
            Seed.Hit = Seed.Player;
            Json += FWorldMemoStore::Encode(Seed);
            if (++Existing < Count-1) Json += TEXT(",");
        }
        Json += TEXT("]}");
        const FString File = Dir / TEXT("seed.json");
        int32 Added=0,Dups=0;
        if (!FFileHelper::SaveStringToFile(Json,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
            || !Db.Import(File,Added,Dups) || Dups)
        {
            Mark(TEXT("seed import"),false);Report+=Db.Error();return Finish();
        }
        Json.Empty();
        Seed.Id.Reset();Seed.Revision=0;
        TArray<double> SaveTimes, ListTimes, SearchTimes;
        for (int32 I=0;I<20;++I)
        {
            Seed.Severity = I % 6;
            double StartTime = FPlatformTime::Seconds();
            if (!Db.Put(Seed)) {Mark(TEXT("write"),false);return Finish();}
            SaveTimes.Add((FPlatformTime::Seconds()-StartTime)*1000.);
            Q.Text.Reset();
            StartTime=FPlatformTime::Seconds();
            if (!Db.Query(Q,Page,Existing) || Existing!=Count || Page.Num()!=32) {Mark(TEXT("page"),false);return Finish();}
            ListTimes.Add((FPlatformTime::Seconds()-StartTime)*1000.);
            Q.Text=TEXT("広場");
            StartTime=FPlatformTime::Seconds();
            if (!Db.Query(Q,Page,Existing) || Existing!=Count) {Mark(TEXT("search"),false);return Finish();}
            SearchTimes.Add((FPlatformTime::Seconds()-StartTime)*1000.);
        }
        Report += FString::Printf(TEXT("n=%d mean_commit_ms=%.4f mean_first32_ms=%.4f mean_search_ms=%.4f\n"),
            Count,Mean(SaveTimes),Mean(ListTimes),Mean(SearchTimes));
        Phase = 0; Later(.4);
        return true;
    }
    if (Step == 1)
    {
        if (Phase==1)
        {
            bLogged=false;
            if (!Memo->OpenNotebook()) {Mark(TEXT("list open"),false);return Finish();}
        }
        if (Phase==2 && !Memo->SetMarkersVisible(true)) {Mark(TEXT("markers"),false);return Finish();}
        Samples.Reset();GameMs.Reset();GpuMs.Reset();Cpu.Reset();
        BeganForPanel=Last=Now;
        Frames=0;
        ++Step;
        return true;
    }
    if (Step==2)
    {
        ++Frames;
        if (Phase==1 && !bLogged && Memo->IsNotebookReady())
        {
            bLogged = true;
            Report+=FString::Printf(TEXT("n=%d notebook_first_paint_ms=%.4f\n"),Count,(Now-BeganForPanel)*1000.);
        }
        if (Frames==45 && Mode==TEXT("gpu")) GpuStart = FDateTime::UtcNow().GetTicks();
        if (Frames>45)
        {
            Samples.Add((Now-Last)*1000.);
            GameMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
            const uint32 Cycles = RHIGetGPUFrameCycles();
            if (Cycles) GpuMs.Add(FPlatformTime::ToMilliseconds(Cycles));
            const float Load = FPlatformTime::GetCPUTime().CPUTimePct;
            if (Load > 0.f) Cpu.Add(Load);
        }
        Last=Now;
        if (Samples.Num()<600) return true;
        if (Phase==1 && !bLogged) { Mark(TEXT("no list paint"),false); return Finish(); }
        if (GpuStart)
        {
            if (GpuWindows.IsEmpty()) GpuWindows = TEXT("count,phase,start_ticks,end_ticks\n");
            GpuWindows += FString::Printf(TEXT("%d,%s,%lld,%lld\n"), Count, Names[Phase],
                static_cast<long long>(GpuStart), static_cast<long long>(FDateTime::UtcNow().GetTicks()));
            GpuStart = 0;
        }
        Samples.Sort();
        auto Memory = FPlatformMemory::GetStats();
        Benchmark += FString::Printf(TEXT("%d,%s,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.3f,%.3f\n"),
            Count,Names[Phase],Samples.Num(),Mean(Samples),Samples[FMath::CeilToInt(.95*Samples.Num())-1],Mean(GameMs),Mean(GpuMs),Mean(Cpu),
            double(Memory.UsedPhysical)/1048576.,double(Memory.UsedVirtual)/1048576.);
        if (Phase==1) Memo->CloseNotebook();
        if (Phase==2) Memo->SetMarkersVisible(false);
        ++Phase;
        Step = 1;
        if (Phase==3) { ++Scale;Step=0; }
        Next = Now+.35;
        if (Scale==3)
        {
            if (Mode==TEXT("gpu"))
                Mark(TEXT("sample windows"), FFileHelper::SaveStringToFile(GpuWindows,*(Dir/TEXT("windows.csv")),
                    FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
            Mark(TEXT("benchmark"),FFileHelper::SaveStringToFile(Benchmark,*(Dir/TEXT("timings.csv")),
                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
            return Finish();
        }
    }
    return true;
}
