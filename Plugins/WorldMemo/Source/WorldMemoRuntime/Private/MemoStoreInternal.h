#pragma once

#include "WorldMemoStore.h"
#include "SQLiteDatabase.h"

struct FWorldMemoStore::FImpl
{
    FSQLiteDatabase DB;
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
    bool HasRoom(int64 Extra);
    bool Finish(bool bOk);
};
