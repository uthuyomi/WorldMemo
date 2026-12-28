#pragma once

#include "MemoUI.h"
#include "Widgets/SCompoundWidget.h"
#include "Brushes/SlateRoundedBoxBrush.h"

class SEditableTextBox;
class SMultiLineEditableTextBox;
class SScrollBox;
class SBox;
class STextBlock;

class SMemoPanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMemoPanel) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&, FWorldMemoPanelActions InActions, const FWorldMemo* Draft,
                   TSharedPtr<FMemoPhoto> Picture, const FString& InitialId);
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent&) override;
    void Focus();

private:
    FWorldMemoPanelActions Actions;
    bool bQuick = false, bWorking = false, bComparing = false;
    double WaitingUntil = 0;
    FWorldMemo Current;
    FWorldMemoQuery Filter;
    TArray<FWorldMemo> Page;
    TSet<FString> Selected;
    TSharedPtr<FMemoPhoto> Photo;
    int32 PageCount = 0, ImageIndex = 0;
    TSharedPtr<SMultiLineEditableTextBox> Body;
    TSharedPtr<SEditableTextBox> Search, Tag, Tags, Assignee, Target, Steps;
    TSharedPtr<STextBlock> Status, Matches, Count;
    TSharedPtr<SScrollBox> Rows;
    TSharedPtr<SBox> Detail, Preview;
    FLinearColor Surface, Mid, Primary, Muted, Accent, Warning;
    FSlateRoundedBoxBrush Frame{FLinearColor::White, 12.f};
    FSlateRoundedBoxBrush Round{FLinearColor::White, 6.f};
    FButtonStyle ButtonStyle, PrimaryStyle, ActiveStyle;
    FEditableTextBoxStyle InputStyle;
    bool bJapanese = false;
    bool bConfirmLeave = false;
    bool bDirty = false;
    int32 Generation = 0, FocusAttempts = 0;
    EActiveTimerReturnType InitialFocus(double, float);

    FString L(const TCHAR* English, const TCHAR* Japanese) const;
    FSlateFontInfo Font(int32 Size, bool bBold = false) const;
    TSharedRef<STextBlock> Text(const FString& Word, int32 Size, FLinearColor Color, bool bBold = false) const;
    TSharedRef<SWidget> Button(const FString& Word, TFunction<void()> Callback, bool bPrimary = false, bool bActive = false);
    TSharedRef<SWidget> Input(TSharedPtr<SEditableTextBox>& Box, const FString& Value, const FString& Hint);
    TSharedRef<SWidget> Field(const FString& Caption, TSharedRef<SWidget> Content);
    TSharedRef<SWidget> Editor(float Height);
    TSharedRef<SWidget> Quick();
    TSharedRef<SWidget> Notebook();
    TSharedRef<SWidget> Pick(const TArray<FString>& Values, const FString& Value, TFunction<void(FString)> Changed, const FString& All = {});
    void Message(const FString& Value, bool bError = false);
    void Close();
    bool CanLeave();
    void Change();
    void Save();
    EActiveTimerReturnType WaitForPhoto(double, float);
    void Write();
    void Load(const FString& Keep = {});
    void OpenDetail(FWorldMemo Note);
    void Images();
    void ApplyFilter();
    void Export();
    void Import();
    void Backup();
    void UpdateCount();
    void Mutate(bool bUndo);
    void Attach();
    FReply Key(const FGeometry&, const FKeyEvent&);
};
