#pragma once

#include "WorldMemoStore.h"
#include "SQLiteDatabase.h"
#include "Misc/ScopeLock.h"

/** UE's bundled SQLite platform can hold only one write handle per file.
 * Serialize transactions per canonical path, even across PIE and worker tasks.
 * No handle survives the last short-lived store using it. */
struct FMemoConnection
{
    FCriticalSection Gate;
    FSQLiteDatabase DB;
    int32 Users = 0;
    ~FMemoConnection() { if (DB.IsValid()) DB.Close(); }
};

struct FWorldMemoStore::FImpl
{
    explicit FImpl(const FString& Directory = FString());
    ~FImpl();
    FString Key;
    FMemoConnection& Shared;
    FSQLiteDatabase& DB;
    bool bReady = false;
    FString Path;
    FString Project;
    FString Message;
    int64 Quota = 0;

    bool Fail(const TCHAR* Reason)
    {
        Message = Reason;
        return false;
    }
    bool Sql(const TCHAR* Command) { return DB.Execute(Command); }
    bool Write(FWorldMemo& Note, bool bImport);
    bool AddMarkerIndex();
    bool IndexMarker(const FWorldMemo& Note);
    bool HasRoom(int64 Extra);
    bool Finish(bool bOk);
};
