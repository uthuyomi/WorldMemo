#if WITH_DEV_AUTOMATION_TESTS
#include "MemoComposition.h"
#include "SMemoPanel.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldMemoComposition, "WorldMemo.Runtime.ImeComposition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWorldMemoComposition::RunTest(const FString&)
{
    if (!TestTrue(TEXT("Slate available"), FSlateApplication::IsInitialized())) return false;
    bool Closed = false;
    FWorldMemoPanelActions Actions;
    Actions.Close = [&Closed]() { Closed = true; };
    // No id or backing store. Even a failed shortcut guard must never create a note.
    FWorldMemo Draft;
    auto Panel = SNew(SMemoPanel, Actions, &Draft, TSharedPtr<FMemoPhoto>(), FString());
    auto Preview = [&Panel](FKey K, bool Ctrl = false)
    {
        FModifierKeysState Mods(false,false,Ctrl,false,false,false,false,false,false);
        FKeyEvent Key(K,Mods,0,false,0,0);
        return Panel->OnPreviewKeyDown(Panel->GetCachedGeometry(), Key).IsEventHandled();
    };

    auto Context = WorldMemoInput::TBoxAccess<SMultiLineEditableTextBox>::Context(Panel->Body);
    if (!TestTrue(TEXT("Body IME context"), Context.IsValid())) return false;
    Context->BeginComposition();
    Context->SetTextInRange(0,0,TEXT("はしら"));
    Context->UpdateCompositionRange(0,3);
    TestTrue(TEXT("Pre-edit active"), Panel->HasComposition());
    TestTrue(TEXT("Candidate Enter reserves the key"), Preview(EKeys::Enter));
    TestTrue(TEXT("Candidate Esc reserves the key"), Preview(EKeys::Escape));
    TestTrue(TEXT("Candidate Ctrl+Enter reserves the key"), Preview(EKeys::Enter,true));
    TestFalse(TEXT("No close during composition"), Closed);
    TestFalse(TEXT("No partial save"), Panel->bWorking);
    Context->SetTextInRange(0,3,TEXT("柱"));
    Context->UpdateCompositionRange(0,1);
    Context->EndComposition();
    TestFalse(TEXT("Composition ended"), Panel->HasComposition());
    TestEqual(TEXT("Converted text"), Panel->Body->GetText().ToString(), FString(TEXT("柱")));
    TestFalse(TEXT("Normal Enter returns to the text editor"), Preview(EKeys::Enter));

    Panel->Search = SNew(SEditableTextBox);
    auto Query = WorldMemoInput::TBoxAccess<SEditableTextBox>::Context(Panel->Search);
    if (!TestTrue(TEXT("Filter IME context"), Query.IsValid())) return false;
    Query->BeginComposition();
    Query->SetTextInRange(0,0,TEXT("かべ"));
    Query->UpdateCompositionRange(0,2);
    TestTrue(TEXT("Search pre-edit active"), Panel->HasComposition());
    TestTrue(TEXT("No premature search"), Preview(EKeys::Enter));
    Preview(EKeys::Escape);
    TestFalse(TEXT("No close while filtering"), Closed);
    Query->EndComposition();
    TestFalse(TEXT("Filter released"), Panel->HasComposition());
    Preview(EKeys::Escape);
    TestTrue(TEXT("Normal Escape closes"), Closed);
    return true;
}
#endif
