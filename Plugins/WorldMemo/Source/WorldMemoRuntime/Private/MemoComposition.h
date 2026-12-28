#pragma once

#include "GenericPlatform/ITextInputMethodSystem.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Text/SMultiLineEditableText.h"
#include "Widgets/Text/SlateEditableTextLayout.h"

namespace WorldMemoInput
{
// Slate boxes expose their editor, and editors their layout, to subclasses.
// Use typed member pointers so we can read the actual context without casting
// native controls, replacing the platform IME, or depending on a window handle.
template <typename T>
struct TEditAccess : T
{
    static TSharedPtr<ITextInputMethodContext> Context(const TSharedPtr<T>& Editor)
    {
        if (!Editor) return {};
        const auto& Layout = Editor.Get()->*(&TEditAccess::EditableTextLayout);
        if (!Layout) return {};
        return Layout->GetTextInputMethodContext();
    }
};

template <typename T>
struct TBoxAccess : T
{
    template <typename EditorType>
    static TSharedPtr<ITextInputMethodContext> Read(const TSharedPtr<EditorType>& Editor)
    {
        return TEditAccess<EditorType>::Context(Editor);
    }

    static TSharedPtr<ITextInputMethodContext> Context(const TSharedPtr<T>& Box)
    {
        if (!Box) return {};
        return Read(Box.Get()->*(&TBoxAccess::EditableText));
    }
};

template <typename T>
bool IsComposing(const TSharedPtr<T>& Box)
{
    const auto Context = TBoxAccess<T>::Context(Box);
    return Context && Context->IsComposing();
}
}
