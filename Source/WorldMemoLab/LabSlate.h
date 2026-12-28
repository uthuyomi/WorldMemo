#pragma once

#if !UE_BUILD_SHIPPING
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

namespace FieldLabUI
{
inline bool Contains(const TSharedRef<SWidget>& Root, const FString& Label)
{
    if (Root->GetType() == FName(TEXT("STextBlock")))
        return StaticCastSharedRef<STextBlock>(Root)->GetText().ToString().Equals(Label, ESearchCase::CaseSensitive);
    FChildren* Children = Root->GetChildren();
    if (Children)
        for (int32 Index=0; Index<Children->Num(); ++Index)
            if (Contains(Children->GetChildAt(Index),Label)) return true;
    return false;
}

inline TSharedPtr<SButton> FindButton(const TSharedRef<SWidget>& Root, const FString& Label)
{
    if (!Root->GetVisibility().IsVisible() || !Root->IsEnabled()) return {};
    if (Root->GetType() == FName(TEXT("SButton")) && Contains(Root,Label))
        return StaticCastSharedRef<SButton>(Root);
    FChildren* Children = Root->GetChildren();
    if (Children)
        for (int32 Index=0; Index<Children->Num(); ++Index)
            if (auto Button=FindButton(Children->GetChildAt(Index),Label)) return Button;
    return {};
}
}
#endif
