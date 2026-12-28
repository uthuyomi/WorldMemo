#pragma once

#include "WorldMemoWidgets.h"
#include "MemoCapture.h"

namespace WorldMemoWidgets
{
    TSharedRef<SWidget> Quick(const FWorldMemoPanelActions& Actions, const FWorldMemo& Draft, TSharedPtr<FMemoPhoto> Photo);
    bool IsPresented(const TSharedPtr<SWidget>& Panel);
    void Focus(const TSharedPtr<SWidget>& Panel);
}
