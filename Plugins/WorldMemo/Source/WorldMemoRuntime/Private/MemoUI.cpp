#include "MemoUI.h"
#include "SMemoPanel.h"
#include "MemoComposition.h"
#include "MemoTasks.h"
#include "WorldMemoSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

namespace WorldMemoWidgets
{
bool Japanese()
{
    const auto Language = GetDefault<UWorldMemoSettings>()->Language;
    return Language == EWorldMemoLanguage::Japanese || (Language == EWorldMemoLanguage::System
        && FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName() == TEXT("ja"));
}
FString Label(const FString& Token)
{
    if (!Japanese()) return Token;
    static const TMap<FString,FString> Labels = {
        {TEXT("General"),TEXT("一般メモ")}, {TEXT("Bug"),TEXT("バグ")}, {TEXT("Terrain"),TEXT("地形")},
        {TEXT("Architecture"),TEXT("建築")}, {TEXT("Vegetation"),TEXT("植生")}, {TEXT("Collision"),TEXT("コリジョン")},
        {TEXT("Lighting"),TEXT("ライティング")}, {TEXT("Material"),TEXT("マテリアル")}, {TEXT("Animation"),TEXT("アニメーション")},
        {TEXT("NPC-AI"),TEXT("NPC・AI")}, {TEXT("UI"),TEXT("UI")}, {TEXT("Sound"),TEXT("サウンド")},
        {TEXT("Performance"),TEXT("パフォーマンス")}, {TEXT("Suggestion"),TEXT("改善提案")}, {TEXT("Other"),TEXT("その他")},
        {TEXT("Open"),TEXT("未対応")}, {TEXT("In progress"),TEXT("対応中")}, {TEXT("Review"),TEXT("確認待ち")},
        {TEXT("Resolved"),TEXT("対応済み")}, {TEXT("On hold"),TEXT("保留")}, {TEXT("Updated"),TEXT("更新順")},
        {TEXT("Distance"),TEXT("距離順")}, {TEXT("Severity"),TEXT("重要度順")}, {TEXT("Created"),TEXT("作成順")}
    };
    if (const FString* Word = Labels.Find(Token)) return *Word;
    return Token;
}

TSharedRef<SWidget> Quick(const FWorldMemoPanelActions& Actions, const FWorldMemo& Draft, TSharedPtr<FMemoPhoto> Photo)
{
    return SNew(SMemoPanel, Actions, &Draft, Photo, FString());
}

TSharedRef<SWidget> Notebook(const FWorldMemoPanelActions& Actions, const FString& InitialId)
{
    return SNew(SMemoPanel, Actions, static_cast<const FWorldMemo*>(nullptr), TSharedPtr<FMemoPhoto>(), InitialId);
}

bool IsPresented(const TSharedPtr<SWidget>& Panel)
{
    return Panel && StaticCastSharedPtr<SMemoPanel>(Panel)->IsPresented();
}

void Focus(const TSharedPtr<SWidget>& Panel)
{
    if (Panel) StaticCastSharedPtr<SMemoPanel>(Panel)->Focus();
}
}

int32 SMemoPanel::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
    FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool Enabled) const
{
    const int32 Result = SCompoundWidget::OnPaint(Args, Geometry, Clip, Elements, Layer, Style, Enabled);
    if (!bLoading) bPresented = true;
    return Result;
}

FString SMemoPanel::L(const TCHAR* English, const TCHAR* Japanese) const { return bJapanese ? Japanese : English; }
FSlateFontInfo SMemoPanel::Font(int32 Size, bool bBold) const
{
    return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}
TSharedRef<STextBlock> SMemoPanel::Text(const FString& Word, int32 Size, FLinearColor Tint, bool bBold) const
{
    return SNew(STextBlock).Text(FText::FromString(Word)).Font(Font(Size,bBold)).ColorAndOpacity(Tint)
        .OverflowPolicy(ETextOverflowPolicy::Ellipsis);
}

TSharedRef<SWidget> SMemoPanel::Button(const FString& Word, TFunction<void()> Callback, bool bPrimary, bool bActive)
{
    return SNew(SButton).ButtonStyle(bPrimary ? &PrimaryStyle : bActive ? &ActiveStyle : &ButtonStyle)
        .ContentPadding(FMargin(11,7)).HAlign(HAlign_Center).VAlign(VAlign_Center)
        .OnClicked_Lambda([Callback=MoveTemp(Callback),Weak=SharedThis(this).ToWeakPtr()]()
        {
            if (auto Self = Weak.Pin(); Self && !Self->bWorking) Callback();
            return FReply::Handled();
        })[Text(Word,10,bPrimary ? FLinearColor(.006f,.032f,.04f) : Primary,true)];
}

TSharedRef<SWidget> SMemoPanel::Input(TSharedPtr<SEditableTextBox>& Box, const FString& Value, const FString& Hint)
{
    const bool bFilter = &Box == &Search || &Box == &Tag;
    return SAssignNew(Box,SEditableTextBox).Style(&InputStyle).HintText(FText::FromString(Hint))
        .OnTextCommitted_Lambda([this,bFilter](const FText&, ETextCommit::Type Type)
        { if (bFilter && Type == ETextCommit::OnEnter) ApplyFilter(); })
        .OnTextChanged_Lambda([this,bFilter](const FText&){if (!bFilter) Change();})
        .Text(FText::FromString(Value)).ClearKeyboardFocusOnCommit(false).SelectAllTextWhenFocused(false);
}

TSharedRef<SWidget> SMemoPanel::Field(const FString& Caption, TSharedRef<SWidget> Content)
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,4)[Text(Caption,9,Muted,true)]
        + SVerticalBox::Slot().AutoHeight()[Content];
}

TSharedRef<SWidget> SMemoPanel::Editor(float Height)
{
    return SNew(SBox).HeightOverride(Height)
        [ SAssignNew(Body,SMultiLineEditableTextBox).Style(&InputStyle)
            .Font(Font(bQuick ? 14 : 12)).Text(FText::FromString(Current.Body))
            .HintText(FText::FromString(L(TEXT("What did you notice?"),TEXT("気になったことを入力…"))))
            .AutoWrapText(true).AllowMultiLine(true).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
            .OnTextChanged_Lambda([this](const FText&){ Change(); })
            .OnKeyDownHandler(FOnKeyDown::CreateSP(this, &SMemoPanel::Key)) ];
}

void SMemoPanel::Construct(const FArguments&, FWorldMemoPanelActions InActions, const FWorldMemo* Draft,
    TSharedPtr<FMemoPhoto> Picture, const FString& InitialId)
{
    Actions = MoveTemp(InActions);
    Photo = Picture;
    bQuick = Draft != nullptr;
    bJapanese = WorldMemoWidgets::Japanese();
    if (Draft) Current = *Draft;
    const bool Light = GetDefault<UWorldMemoSettings>()->bLightTheme;
    auto Color = [](const TCHAR* Hex){return FLinearColor::FromSRGBColor(FColor::FromHex(Hex));};
    Surface = Color(Light ? TEXT("F4F7F9") : TEXT("111D2B"));
    Mid = Color(Light ? TEXT("E1EAF1") : TEXT("213247"));
    Primary = Color(Light ? TEXT("102437") : TEXT("F4F8FC"));
    Muted = Color(Light ? TEXT("445B71") : TEXT("B1C6DB"));
    Accent = Color(Light ? TEXT("057566") : TEXT("5DE3BC"));
    Warning = Color(Light ? TEXT("982C1A") : TEXT("FFB982"));
    const auto Green = Color(TEXT("68E6BF"));
    const auto Hover = Color(Light ? TEXT("C5D8E6") : TEXT("364C64"));
    ButtonStyle = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
    ButtonStyle.SetNormal(FSlateRoundedBoxBrush(Mid,5.f)).SetHovered(FSlateRoundedBoxBrush(Hover,5.f))
        .SetPressed(FSlateRoundedBoxBrush(Hover,5.f)).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,1,0,0));
    PrimaryStyle = ButtonStyle;
    PrimaryStyle.SetNormal(FSlateRoundedBoxBrush(Green,5.f)).SetHovered(FSlateRoundedBoxBrush(Color(TEXT("93F5D7")),5.f))
        .SetPressed(FSlateRoundedBoxBrush(Green,5.f));
    ActiveStyle = ButtonStyle;
    ActiveStyle.SetNormal(FSlateRoundedBoxBrush(Mid,5.f,Accent,1.5f));
    InputStyle = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
    const auto Paper = Color(Light ? TEXT("FFFFFF") : TEXT("0A1420"));
    InputStyle.SetFont(Font(11)).SetPadding(FMargin(10,7)).SetForegroundColor(Primary).SetFocusedForegroundColor(Primary)
        .SetBackgroundColor(FLinearColor::White)
        .SetBackgroundImageNormal(FSlateRoundedBoxBrush(Paper,5.f,Hover,1.f))
        .SetBackgroundImageHovered(FSlateRoundedBoxBrush(Paper,5.f,Muted,1.f))
        .SetBackgroundImageFocused(FSlateRoundedBoxBrush(Paper,5.f,Accent,1.5f));
    Sheet = SNew(SBox).WidthOverride(bQuick ? 704.f : 1100.f)
        .HeightOverride(bQuick ? FOptionalSize() : FOptionalSize(756.f))
        [ SNew(SBorder).Padding(bQuick ? 21.f : 18.f).BorderImage(&Frame).BorderBackgroundColor(Surface)
            [bQuick ? Quick() : Notebook()] ];
    auto Scaled = SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
        [ SNew(SDPIScaler).DPIScale(Actions.bEditor ? 1.f : bQuick ? 1.24f : 1.32f)[Sheet.ToSharedRef()] ];
    ChildSlot
    [ SNew(SOverlay)
       + SOverlay::Slot()
       [ SNew(SBorder).HAlign(HAlign_Center).VAlign(bQuick ? VAlign_Bottom : VAlign_Center)
        .Padding(bQuick ? FMargin(18,12,18,42) : FMargin(10))
        .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(.001f,.004f,.012f,Actions.bEditor ? 1.f : bQuick ? .14f : .52f))
        .OnMouseButtonDown_Lambda([this](const FGeometry&,const FPointerEvent&){Focus();return FReply::Handled();})[Scaled] ]
       + SOverlay::Slot().Padding(12)
       [ SAssignNew(Expanded,SBox).Visibility(EVisibility::Collapsed) ] ];
    if (!bQuick) Load(InitialId);
    // A newly attached viewport overlay may not have an arranged Slate path yet.
    // Retry during layout and stop as soon as the user has focus in the sheet.
    RegisterActiveTimer(0.f,FWidgetActiveTimerDelegate::CreateSP(this,&SMemoPanel::InitialFocus));
}

TSharedRef<SWidget> SMemoPanel::Quick()
{
    FString Info = Current.MapName + TEXT("    /    ") + (Current.bHasHit
        ? FPaths::GetBaseFilename(Current.Asset).Left(30) : L(TEXT("Free view"),TEXT("視点のみ")));
    if (Current.bHasHit && (Current.Asset.IsEmpty() || Info.EndsWith(TEXT("None"))))
        Info = Current.MapName + TEXT("    /    ") + Current.Component;
    FString Camera = L(TEXT("Text only"),TEXT("本文のみ"));
    if (Photo && !Photo->bFailed) Camera = FString::Printf(TEXT("%d × %d"), Photo->Size.X, Photo->Size.Y);
    if (Photo && Photo->bFailed) Camera = L(TEXT("No capture · text is safe"),TEXT("撮影なし・本文は保存可能"));
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [ SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("WorldMemo"),17,Accent,true)]
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(16,0,10,0)[Text(Info,11,Primary)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(Camera,10,Muted)] ]
        + SVerticalBox::Slot().AutoHeight().Padding(0,15,0,14)[Editor(92)]
        + SVerticalBox::Slot().AutoHeight()
        [ SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [ SAssignNew(Status,STextBlock).Font(Font(10)).ColorAndOpacity(Muted)
                .Text(FText::FromString(L(TEXT("Enter for a new line"),TEXT("Enter で改行")))).WrapTextAt(350) ]
            + SHorizontalBox::Slot().AutoWidth()[Button(L(TEXT("Cancel   Esc"),TEXT("取消   Esc")), [this](){Close();})]
            + SHorizontalBox::Slot().AutoWidth().Padding(9,0,0,0)
            [Button(L(TEXT("Save   Ctrl+Enter"),TEXT("保存   Ctrl+Enter")), [this](){Save();},true)] ];
}

EActiveTimerReturnType SMemoPanel::InitialFocus(double, float)
{
    if (!HasFocusedDescendants()) Focus();
    return HasFocusedDescendants() || ++FocusAttempts >= 4
        ? EActiveTimerReturnType::Stop : EActiveTimerReturnType::Continue;
}

void SMemoPanel::Focus()
{
    if (!FSlateApplication::IsInitialized()) return;
    if (bQuick && Body) FSlateApplication::Get().SetKeyboardFocus(Body);
    else if (Search) FSlateApplication::Get().SetKeyboardFocus(Search);
    else FSlateApplication::Get().SetKeyboardFocus(AsShared());
}

void SMemoPanel::Message(const FString& Value, bool bError)
{
    if (Status)
    {
        Status->SetColorAndOpacity(bError ? Warning : Accent);
        Status->SetText(FText::FromString(Value));
        Status->SetToolTipText(FText::FromString(Value));
    }
}

void SMemoPanel::Change() { bDirty = true; bConfirmLeave = false; }
bool SMemoPanel::CanLeave()
{
    if (bWorking) return false;
    if (bDirty && !bQuick && !bConfirmLeave)
    {
        bConfirmLeave = true;
        Message(L(TEXT("Unsaved changes. Repeat to discard or save first."),TEXT("未保存です。もう一度押すと変更を破棄します。")), true);
        return false;
    }
    bDirty = bConfirmLeave = false;
    return true;
}

void SMemoPanel::Close()
{
    if (CanLeave() && Actions.Close) Actions.Close();
}

bool SMemoPanel::HasComposition() const
{
    using WorldMemoInput::IsComposing;
    return IsComposing(Body) || IsComposing(Search) || IsComposing(Tag) || IsComposing(Tags)
        || IsComposing(Assignee) || IsComposing(Target) || IsComposing(Steps);
}

FReply SMemoPanel::Key(const FGeometry&, const FKeyEvent& E)
{
    if (Expanded && Expanded->GetVisibility()==EVisibility::Visible)
    {
        if (E.GetKey()==EKeys::Escape) { if (!E.IsRepeat()) CloseExpanded(); return FReply::Handled(); }
        if (E.IsControlDown() || E.IsCommandDown()) return FReply::Handled();
        return FReply::Unhandled();
    }
    if (E.GetKey() == EKeys::Escape) { if (!E.IsRepeat()) Close(); return FReply::Handled(); }
    if ((E.IsControlDown() || E.IsCommandDown()) && E.GetKey() == EKeys::Enter)
    {
        if (!E.IsRepeat()) Save();
        return FReply::Handled();
    }
    if (E.IsControlDown() && E.GetKey() == EKeys::F && Search)
    {
        Focus();
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

FReply SMemoPanel::OnPreviewKeyDown(const FGeometry& G, const FKeyEvent& E)
{
    // Some platforms forward the same key to Slate while the IME owns it.
    // Never cancel, insert a newline, move focus or persist a partial candidate.
    if ((E.GetKey()==EKeys::Escape || E.GetKey()==EKeys::Enter
        || (E.IsControlDown() && E.GetKey()==EKeys::F)) && HasComposition())
        return FReply::Handled();
    // Search and tag edits would otherwise consume Escape before the panel.
    if (E.GetKey()==EKeys::Escape || E.IsControlDown() || E.IsCommandDown()) return Key(G,E);
    return FReply::Unhandled();
}

FReply SMemoPanel::OnKeyDown(const FGeometry& G, const FKeyEvent& E) { return Key(G,E); }

void SMemoPanel::Save()
{
    if (bWorking || bLoading || !Body || Filter.bTrash || Current.Id.IsEmpty() || HasComposition()) return;
    Current.Body = Body->GetText().ToString().TrimStartAndEnd();
    if (Current.Body.IsEmpty() || Current.Body.Len() > 16384)
    {
        Message(L(TEXT("Enter 1–16,384 characters."),TEXT("本文を1～16,384文字で入力してください。")),true);
        return;
    }
    if (!bQuick)
    {
        Current.Assignee = Assignee->GetText().ToString().TrimStartAndEnd();
        Current.Steps = Steps->GetText().ToString();
        Current.Target = Target->GetText().ToString();
        Current.Tags.Reset();
        TArray<FString> Values;
        Tags->GetText().ToString().Replace(TEXT("、"),TEXT(",")).ParseIntoArray(Values,TEXT(","),true);
        for (auto& S : Values) { S.TrimStartAndEndInline(); if (!S.IsEmpty()) Current.Tags.AddUnique(S); }
    }
    bWorking = true;
    Body->SetIsReadOnly(true);
    Message(L(TEXT("Saving…"),TEXT("保存中…")));
    struct FResult
    {
        FWorldMemo Note;
        TSharedPtr<FMemoPhoto> Image;
        bool Ok = false;
        FString Error;
    };
    auto Result = MakeShared<FResult>();
    Result->Note = Current;
    // The widget may be destroyed before the encoding callback. Hand the save
    // to the queue now. Work also succeeds without a pending image at shutdown.
    MemoTasks::Run([Result,Loc=FMemoLocation::Current()]()
    {
        FWorldMemoStore Store;
        if (Loc.Connect(Store))
        {
            if (const auto& Image = Result->Image)
                Result->Ok = Store.PutWithImage(Result->Note,Image->Relative,Image->Bytes);
            if (!Result->Ok) Result->Ok = Store.Put(Result->Note);
        }
        Result->Error = Store.Error();
    }, [Result, Weak=SharedThis(this).ToWeakPtr()]()
    {
        auto S = Weak.Pin();
        if (!S) return;
        S->bWorking = false;
        S->Body->SetIsReadOnly(false);
        if (!Result->Ok)
        {
            if (Result->Error == TEXT("recovery-required"))
                S->Message(S->L(TEXT("Copy your text. Close the game and run Tools/recover.py."),
                    TEXT("本文を控え、終了後に Tools/recover.py で復旧してください。")), true);
            else S->Message(S->L(TEXT("Save failed · "),TEXT("保存できません · "))+Result->Error, true);
            return;
        }
        S->bDirty = S->bConfirmLeave = false;
        if (S->Actions.Saved) S->Actions.Saved(Result->Note);
        if (S->bQuick) S->Close();
        else
        {
            S->Load(Result->Note.Id);
            S->Message(S->L(TEXT("Saved"),TEXT("保存しました")));
        }
    }, [Result,Slot=Photo,Until=FPlatformTime::Seconds()+5.]()
    {
        if (!Slot || Slot->bFailed) return true;
        if (!Slot->bReady) return FPlatformTime::Seconds() >= Until;
        Result->Image = Slot;
        return true;
    });
}
