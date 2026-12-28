#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

struct FWorldMemo;
namespace WorldMemoJson
{
    bool SafeDepth(const FString& Source);
    bool Read(const TSharedPtr<FJsonObject>& Obj, FWorldMemo& Out);
    TSharedRef<FJsonObject> Write(const FWorldMemo& Note);
}
