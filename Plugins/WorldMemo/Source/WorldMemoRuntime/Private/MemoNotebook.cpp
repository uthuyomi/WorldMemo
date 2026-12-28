#include "SMemoPanel.h"
#include "MemoTasks.h"
#include "WorldMemoSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace WorldMemoNotebook
{
static const TArray<FString> States = { TEXT("Open"), TEXT("In progress"), TEXT("Review"), TEXT("Resolved"), TEXT("On hold") };
static const TArray<FString> Orders = { TEXT("Updated"), TEXT("Distance"), TEXT("Severity"), TEXT("Created") };

static TArray<FString> Categories()
{
    auto Items = GetDefault<UWorldMemoSettings>()->Categories;
    Items.RemoveAll([](const FString& S){return S.IsEmpty();});
    if (Items.IsEmpty()) Items.Add(TEXT("General"));
    return Items;
}

static FString Date(const FString& Utc)
{
    FDateTime When;
    return FDateTime::ParseIso8601(*Utc, When) ? When.ToString(TEXT("%m/%d  %H:%M")) + TEXT(" UTC") : Utc;
}
}

TSharedRef<SWidget> SMemoPanel::Pick(const TArray<FString>& Values, const FString& Value, TFunction<void(FString)> Changed, const FString& All)
{
    TArray<FString> Options = Values;
    if (!All.IsEmpty()) Options.Insert(FString(), 0);
    const bool bFiltering = !All.IsEmpty() || Values == WorldMemoNotebook::Orders;
    auto Title = Text(Value.IsEmpty() ? All : WorldMemoWidgets::Label(Value),10,Primary,true);
    Title->SetToolTipText(Title->GetText());
    return SNew(SComboButton).ButtonStyle(&ButtonStyle).ContentPadding(FMargin(9,7)).ForegroundColor(Primary)
        .OnGetMenuContent_Lambda([this, Options, Title, Changed, All, bFiltering]()
        {
            auto Menu = SNew(SScrollBox);
            for (const auto& Item : Options)
            {
                const FString Word = Item.IsEmpty() ? All : WorldMemoWidgets::Label(Item);
                Menu->AddSlot().Padding(0,1)
                    [Button(Word, [this,Changed,Title,Item,Word,bFiltering]()
                    {
                        FSlateApplication::Get().DismissAllMenus();
                        if (bFiltering && !CanLeave()) return;
                        Title->SetText(FText::FromString(Word));
                        Title->SetToolTipText(Title->GetText());
                        Changed(Item);
                    })];
            }
            return SNew(SBox).MinDesiredWidth(139.f).MaxDesiredHeight(290.f)[Menu];
        }).ButtonContent()[Title];
}

TSharedRef<SWidget> SMemoPanel::Notebook()
{
    using namespace WorldMemoNotebook;
    Filter.Limit = 32;
    auto SearchBox = Input(Search,TEXT(""),L(TEXT("Search text, actor, build…"),TEXT("本文・Actor・ビルドを検索…")));
    auto TagBox = Input(Tag,TEXT(""),L(TEXT("Exact tag"),TEXT("タグ名")));

    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [ SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("WorldMemo"),17,Accent,true)]
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(13,0)
            [SAssignNew(Matches,STextBlock).Font(Font(10)).ColorAndOpacity(Muted)]
            + SHorizontalBox::Slot().AutoWidth().Padding(0,0,6,0)
            [Button(L(TEXT("Backup"),TEXT("バックアップ")), [this](){ Backup(); })]
            + SHorizontalBox::Slot().AutoWidth().Padding(0,0,6,0)
            [Button(L(TEXT("Import inbox"),TEXT("受信箱から取込")), [this](){ Import(); })]
            + SHorizontalBox::Slot().AutoWidth().Padding(0,0,6,0)
            [Button(L(TEXT("Trash"),TEXT("ごみ箱")), [this]()
                { if (CanLeave()) {Filter.bTrash = !Filter.bTrash; Selected.Reset(); Filter.Offset = 0; Load();} })]
            + SHorizontalBox::Slot().AutoWidth().Padding(0,0,6,0)
            [Button(L(TEXT("Refresh"),TEXT("更新")), [this](){ if (CanLeave()) Load(Current.Id); })]
            + SHorizontalBox::Slot().AutoWidth()
            [Button(L(TEXT("Close   Esc"),TEXT("閉じる   Esc")), [this](){ Close(); })] ]
        + SVerticalBox::Slot().AutoHeight().Padding(0,14,0,12)
        [ SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).Padding(0,0,6,0)[SearchBox]
            + SHorizontalBox::Slot().FillWidth(.45f).Padding(0,0,6,0)[TagBox]
            + SHorizontalBox::Slot().AutoWidth().Padding(0,0,8,0)
            [Button(L(TEXT("Find"),TEXT("検索")), [this](){ ApplyFilter(); },true)]
            + SHorizontalBox::Slot().FillWidth(.54f).Padding(0,0,6,0)
            [Pick(Categories(),{},[this](FString V){ Filter.Category=V; ApplyFilter(); },L(TEXT("Category"),TEXT("全カテゴリ")))]
            + SHorizontalBox::Slot().FillWidth(.52f).Padding(0,0,6,0)
            [Pick(States,{},[this](FString V){ Filter.Status=V; ApplyFilter(); },L(TEXT("All states"),TEXT("全ステータス")))]
            + SHorizontalBox::Slot().FillWidth(.54f).Padding(0,0,6,0)
            [SAssignNew(MapFilter,SBox)]
            + SHorizontalBox::Slot().FillWidth(.46f)
            [Pick(Orders,Orders[0],[this](FString V)
                { Filter.Order = EWorldMemoOrder(Orders.IndexOfByKey(V)); ApplyFilter(); })] ]
        + SVerticalBox::Slot().FillHeight(1)
        [ SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(.36f).Padding(0,0,13,0)
            [ SNew(SVerticalBox)
                + SVerticalBox::Slot().FillHeight(1)[SAssignNew(Rows,SScrollBox)]
                + SVerticalBox::Slot().AutoHeight().Padding(0,8,0,0)
                [ SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth()[Button(TEXT("<"), [this]()
                        { if (CanLeave()) { Filter.Offset = FMath::Max(0, Filter.Offset-Filter.Limit); Load(); } })]
                    + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(8,0,0,0)
                    [SAssignNew(Count,STextBlock).Font(Font(10)).ColorAndOpacity(Muted)]
                    + SHorizontalBox::Slot().AutoWidth().Padding(0,0,5,0)[Button(L(TEXT("Page"),TEXT("ページ選択")), [this]()
                    {
                        const bool All = !Page.ContainsByPredicate([this](const FWorldMemo& N){ return !Selected.Contains(N.Id); });
                        for (const auto& N : Page) { if (All) Selected.Remove(N.Id); else Selected.Add(N.Id); }
                        UpdateCount();
                    })]
                    + SHorizontalBox::Slot().AutoWidth()[Button(TEXT(">"), [this]()
                        { if (Filter.Offset+Filter.Limit < PageCount && CanLeave()) { Filter.Offset += Filter.Limit; Load(); } })] ] ]
            + SHorizontalBox::Slot().FillWidth(.64f)[SAssignNew(Detail,SBox)] ]
        + SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)
        [ SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [ SAssignNew(Status,STextBlock).Font(Font(10)).ColorAndOpacity(Muted)
                .Text(FText::FromString(L(TEXT("Select notes to export · otherwise exports the current note"),
                    TEXT("チェックしたメモを出力します。未選択なら表示中の1件です。"))))
                .OverflowPolicy(ETextOverflowPolicy::Ellipsis) ]
            + SHorizontalBox::Slot().AutoWidth().Padding(5,0,0,0)
            [Button(L(TEXT("Copy folder path"),TEXT("保存先をコピー")), [this]()
                { FPlatformApplicationMisc::ClipboardCopy(*FWorldMemoStore::DefaultRoot()); Message(L(TEXT("Path copied"),TEXT("パスをコピーしました"))); })]
            + SHorizontalBox::Slot().AutoWidth().Padding(5,0,0,0)
            [Button(L(TEXT("Copy Markdown"),TEXT("Markdown コピー")), [this]()
            {
                if (bDirty || Current.Id.IsEmpty()) {Message(L(TEXT("Save or select first"),TEXT("先に保存または選択してください")),true);return;}
                FPlatformApplicationMisc::ClipboardCopy(*FWorldMemoStore::Markdown(Current));
                Message(L(TEXT("Copied · check details before posting"),TEXT("コピーしました。送信前に内容を確認してください。")));
            })]
            + SHorizontalBox::Slot().AutoWidth().Padding(5,0,0,0)
            [Button(L(TEXT("Export ZIP + files"),TEXT("ZIP と各形式を出力")), [this](){Export();},true)] ];
}

void SMemoPanel::ApplyFilter()
{
    if (!CanLeave()) return;
    Filter.Text = Search->GetText().ToString();
    Filter.Tag = Tag->GetText().ToString().TrimStartAndEnd();
    Filter.Offset = 0;
    Selected.Reset();
    Load();
}

void SMemoPanel::UpdateCount()
{
    Count->SetText(FText::FromString(FString::Printf(TEXT("%d / %d   ·   %d %s"),
        Filter.Offset / Filter.Limit + 1, FMath::Max(1,FMath::DivideAndRoundUp(PageCount,Filter.Limit)),
        Selected.Num(), *L(TEXT("selected"),TEXT("件選択")))));
}

void SMemoPanel::Load(const FString& Keep)
{
    struct FPage
    {
        TArray<FWorldMemo> Rows;
        TArray<FString> Maps;
        FWorldMemo Chosen;
        int32 Total = 0;
        FString Error;
        bool bOk = false;
    };
    bLoading = true;
    bPresented = false;
    const int32 Ticket = ++Generation;
    Rows->SetEnabled(false);
    Detail->SetEnabled(false);
    Matches->SetText(FText::FromString(L(TEXT("Loading…"),TEXT("読込中…"))));
    Filter.Origin = Actions.Origin ? Actions.Origin() : FVector::ZeroVector;
    auto Result = MakeShared<FPage>();
    MemoTasks::Run([Result,Keep,Q=Filter,Loc=FMemoLocation::Current()]()
    {
        FWorldMemoStore Db;
        if (!Loc.Connect(Db) || !Db.Query(Q,Result->Rows,Result->Total) || !Db.ListMaps(Result->Maps))
        {
            Result->Error = Db.Error();
            return;
        }
        const bool Found = !Keep.IsEmpty() && Db.Find(Keep,Result->Chosen,Q.bTrash);
        if (!Found && !Result->Rows.IsEmpty()) Result->Chosen = Result->Rows[0];
        Result->bOk = true;
    },[Weak=SharedThis(this).ToWeakPtr(),Result,Ticket]()
    {
        auto S = Weak.Pin();
        if (!S || S->Generation != Ticket) return;
        S->bLoading = false;
        S->Rows->SetEnabled(true);
        S->Detail->SetEnabled(true);
        if (!Result->bOk)
        {
            S->Matches->SetText(FText::FromString(S->L(TEXT("Unavailable"),TEXT("取得失敗"))));
            if (Result->Error == TEXT("recovery-required"))
                S->Message(S->L(TEXT("Journal present. Close the game and use Tools/recover.py."),
                    TEXT("未処理のジャーナルがあります。終了後に Tools/recover.py で復旧してください。")),true);
            else S->Message(S->L(TEXT("Cannot open notebook · "),TEXT("一覧を取得できません · "))+Result->Error,true);
            return;
        }
        S->Page = MoveTemp(Result->Rows);
        S->PageCount = Result->Total;
        if (S->Filter.Offset && S->Page.IsEmpty()) { S->Filter.Offset = 0; S->Load(); return; }
        S->DisplayPage(MoveTemp(Result->Chosen), MoveTemp(Result->Maps));
    });
}

void SMemoPanel::DisplayPage(FWorldMemo Chosen, TArray<FString> Maps)
{
    const FString ThisMap = Actions.Map ? Actions.Map() : FString();
    if (!ThisMap.IsEmpty()) Maps.AddUnique(ThisMap);
    if (!Filter.Map.IsEmpty()) Maps.AddUnique(Filter.Map);
    MapFilter->SetContent(Pick(Maps, Filter.Map, [this](FString V){Filter.Map=V;ApplyFilter();},
        L(TEXT("All maps"),TEXT("全マップ"))));
    FString Title = Filter.bTrash ? L(TEXT("Trash"),TEXT("ごみ箱")) : L(TEXT("Notebook"),TEXT("メモ一覧"));
    Matches->SetText(FText::FromString(Title + TEXT("   /   ") + FString::FromInt(PageCount)));
    UpdateCount();
    Rows->ClearChildren();
    Rows->ScrollToStart();
    for (const auto& N : Page)
    {
        FString Heading = N.Body.Left(100).Replace(TEXT("\n"),TEXT(" ")).Replace(TEXT("\r"),TEXT(""));
        FString Sub = WorldMemoWidgets::Label(N.Category)+TEXT("   /   ")+WorldMemoWidgets::Label(N.Status)
            +TEXT("   /   P")+FString::FromInt(N.Severity);
        const FString Caption = N.MapName.Left(20) + TEXT("   ·   ") + WorldMemoNotebook::Date(N.UpdatedUtc);
        Rows->AddSlot().Padding(0,0,3,6)
            [ SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0)
                [SNew(SCheckBox).IsChecked_Lambda([this,Id=N.Id](){return Selected.Contains(Id)? ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
                    .OnCheckStateChanged_Lambda([this,Id=N.Id](ECheckBoxState State)
                    { if (State==ECheckBoxState::Checked) Selected.Add(Id); else Selected.Remove(Id); UpdateCount(); })]
                + SHorizontalBox::Slot().FillWidth(1)
                [ SNew(SButton).ButtonStyle(&ButtonStyle).ButtonColorAndOpacity_Lambda([this,Id=N.Id](){return Current.Id==Id ? FLinearColor(1.1f,1.6f,1.45f) : FLinearColor::White;})
                    .ContentPadding(FMargin(12,8)).HAlign(HAlign_Fill)
                    .OnClicked_Lambda([this, N](){ if (CanLeave()) OpenDetail(N); return FReply::Handled(); })
                    [ SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()[Text(Sub,9,Accent,true)]
                        + SVerticalBox::Slot().AutoHeight().Padding(0,4)[Text(Heading,12,Primary,true)]
                        + SVerticalBox::Slot().AutoHeight()[Text(Caption,9,Muted)] ] ] ];
    }
    OpenDetail(Chosen);
}

void SMemoPanel::OpenDetail(FWorldMemo N)
{
    using namespace WorldMemoNotebook;
    bDirty = bConfirmLeave = bComparing = false;
    Current = MoveTemp(N);
    ImageIndex = 0;
    ++Generation;
    Body.Reset();
    Preview.Reset();
    PendingImages.Reset();
    if (Current.Id.IsEmpty())
    {
        Detail->SetContent(SNew(SBorder).BorderImage(&Round).BorderBackgroundColor(Mid)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)
            [Text(L(TEXT("No notes here. Open Quick Memo in play."),TEXT("該当なし。プレイ中にクイックメモを開けます。")),12,Muted)]);
        return;
    }
    const auto& Note = Current;
    auto Area = SNew(SVerticalBox);
    auto Buttons = SNew(SHorizontalBox);
    auto Add = [&](const FString& Label, TFunction<void()> Callback, bool bMain=false)
    {
        Buttons->AddSlot().AutoWidth().Padding(0,0,5,0)[Button(Label,MoveTemp(Callback),bMain)];
    };
    if (!Filter.bTrash)
    {
        Add(L(TEXT("Save"),TEXT("保存")), [this](){ Save(); },true);
        if (Actions.Locate) Add(Actions.bEditor ? L(TEXT("Focus viewport"),TEXT("現地を表示")) : L(TEXT("Guide"),TEXT("案内")), [this]()
        {
            if (!CanLeave()) return;
            if (!Actions.Map || Current.Map != Actions.Map())
                Message(L(TEXT("Open the recorded map first"),TEXT("記録先のマップを開いてください")),true);
            else if (!Actions.Locate(Current))
                Message(L(TEXT("This view or location is unavailable"),TEXT("視点または位置を確認できません")),true);
        });
        if (Actions.Travel)
        {
            for (bool View : {false,true})
            {
                if (View ? !Note.bHasCamera : !Note.CanUsePlayerPosition()) continue;
                Add(View ? L(TEXT("Camera"),TEXT("視点")) : L(TEXT("Go"),TEXT("移動")), [this,View]()
                {
                    if (CanLeave() && !Actions.Travel(Current,View)) Message(L(TEXT("Travel unavailable"),TEXT("移動条件を満たしません")),true);
                });
            }
        }
        if (Actions.EndView) Add(L(TEXT("Reset view"),TEXT("案内解除")), [this](){Actions.EndView();});
        Add(L(TEXT("Undo edit"),TEXT("編集を戻す")), [this](){ Mutate(true); });
    }
    Add(Filter.bTrash ? L(TEXT("Restore"),TEXT("復元")) : L(TEXT("Delete"),TEXT("削除")), [this](){Mutate(false);});
    const bool bSameMap = Actions.Map && Note.Map == Actions.Map();
    const FString Distance = Note.HasInspectionOrigin() && bSameMap
        ? FString::Printf(TEXT("%.1f m"),FVector::Dist(Filter.Origin,Note.InspectionOrigin())*.01) : TEXT("—");
    FString Place = FString::Printf(TEXT("%s    /    %s    /    %s"), *Note.MapName,*Distance,*Date(Note.CreatedUtc));
    if (Note.IsPreviewRecord()) Place += L(TEXT("    /    Camera preview"),TEXT("    /    視点再現中の記録"));
    Area->AddSlot().AutoHeight().Padding(0,0,0,8)[Text(Place,10,Muted,true)];
    Area->AddSlot().AutoHeight()[Editor(74)];
    Body->SetIsReadOnly(Filter.bTrash);
    auto Options = SNew(SVerticalBox);
    Options->AddSlot().AutoHeight().Padding(0,7)
    [ SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(.33f).Padding(0,0,6,0)
        [Field(L(TEXT("Category"),TEXT("カテゴリ")), Pick(Categories(),Note.Category,[this](FString V){Current.Category=V;Change();}))]
        + SHorizontalBox::Slot().FillWidth(.31f).Padding(0,0,6,0)
        [Field(L(TEXT("Status"),TEXT("対応状況")), Pick(States,Note.Status,[this](FString V){Current.Status=V;Change();}))]
        + SHorizontalBox::Slot().FillWidth(.16f).Padding(0,0,6,0)
        [Field(L(TEXT("Severity"),TEXT("重要度")), Pick({TEXT("0"),TEXT("1"),TEXT("2"),TEXT("3"),TEXT("4"),TEXT("5")},
            FString::FromInt(Note.Severity),[this](FString V){Current.Severity=FCString::Atoi(*V);Change();}))]
        + SHorizontalBox::Slot().FillWidth(.33f)
        [Field(L(TEXT("Assignee"),TEXT("担当者")),Input(Assignee,Note.Assignee,L(TEXT("Optional"),TEXT("任意"))))] ];
    Options->AddSlot().AutoHeight().Padding(0,0,0,7)
    [ SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1).Padding(0,0,6,0)
        [Field(L(TEXT("Tags"),TEXT("タグ")),Input(Tags,FString::Join(Note.Tags,TEXT(", ")),L(TEXT("Comma separated"),TEXT("カンマ区切り"))))]
        + SHorizontalBox::Slot().FillWidth(1)
        [Field(L(TEXT("Target"),TEXT("修正対象")),Input(Target,Note.Target,Note.Component))] ];
    Options->AddSlot().AutoHeight()[Field(L(TEXT("Reproduction"),TEXT("再現手順")),Input(Steps,Note.Steps,L(TEXT("Steps to reproduce"),TEXT("再現方法を記入"))))];

    Options->SetEnabled(!Filter.bTrash);
    Area->AddSlot().AutoHeight()[Options];
    Area->AddSlot().AutoHeight().Padding(0,10,0,4)[SAssignNew(Preview,SBox)];
    const auto Position = Note.InspectionOrigin();
    FString Technical = Note.HasInspectionOrigin()
        ? FString::Printf(TEXT("XYZ   %.1f   %.1f   %.1f cm     /     FOV  %.1f°"),Position.X,Position.Y,Position.Z,Note.Fov)
        : L(TEXT("No recorded position"),TEXT("位置情報なし"));
    Technical += FString::Printf(TEXT("\n%s\n%s\n%s"),*Note.Actor,*Note.Asset,*Note.Build);
    if (!Note.IssueUrl.IsEmpty()) Technical += TEXT("\n")+Note.IssueUrl;
    Area->AddSlot().AutoHeight().Padding(0,7)
        [SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Muted).Text(FText::FromString(Technical))
            .AutoWrapText(true).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)];
    Detail->SetContent(SNew(SVerticalBox)
        + SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot().Padding(0,0,7,0)[Area]]
        + SVerticalBox::Slot().AutoHeight().Padding(0,9,0,0)[Buttons]);
    Images();
    bDirty = false;
}

void SMemoPanel::Mutate(bool bUndo)
{
    if (!CanLeave()) return;
    FWorldMemoStore Db;
    if (!Db.OpenDefault() || !(bUndo ? Db.Undo(Current) : Db.Trash(Current,Filter.bTrash)))
    {
        Message(L(TEXT("No previous edit, or record changed. Refresh."),TEXT("履歴がないか更新が競合しました。一覧を更新してください。")),true);
        return;
    }
    Selected.Remove(Current.Id);
    Load(bUndo ? Current.Id : FString());
    Message(L(TEXT("Notebook updated"),TEXT("一覧を更新しました")));
}

void SMemoPanel::Attach()
{
    if (bDirty) { Message(L(TEXT("Save changes first"),TEXT("先に変更を保存してください")),true); return; }
    bWorking = true;
    Actions.Attach(Current,[Weak=SharedThis(this).ToWeakPtr()](bool Ok)
    {
        if (auto S = Weak.Pin())
        {
            S->bWorking = false;
            if (Ok) S->Load(S->Current.Id);
            S->Message(Ok ? S->L(TEXT("Attached"),TEXT("画像を追加しました")) : S->L(TEXT("Capture failed"),TEXT("撮影できませんでした")),!Ok);
        }
    });
}

void SMemoPanel::Export()
{
    if (bLoading || bDirty || (Selected.IsEmpty() && Current.Id.IsEmpty())) { Message(L(TEXT("Save or select first"),TEXT("先に保存または選択してください")),true);return; }
    TArray<FString> Ids = Selected.Array();
    if (Ids.IsEmpty()) Ids.Add(Current.Id);
    bWorking = true;
    Message(L(TEXT("Exporting…"),TEXT("出力中…")));
    auto Result = MakeShared<FString>();
    MemoTasks::Run([Ids=MoveTemp(Ids),Trash=Filter.bTrash,Loc=FMemoLocation::Current(),Result]()
    {
        FWorldMemoStore Db;
        if (!Loc.Connect(Db)) return;
        TArray<FWorldMemo> Notes;
        for (const auto& Id : Ids)
        {
            FWorldMemo N;
            if (!Db.Find(Id,N,Trash)) return;
            Notes.Add(MoveTemp(N));
        }
        Db.Export(Notes,*Result);
    },[Weak=SharedThis(this).ToWeakPtr(),Result]()
    {
        if (auto S = Weak.Pin())
        {
            S->bWorking = false;
            if (Result->IsEmpty()) S->Message(S->L(TEXT("Export failed. Try a smaller selection."),TEXT("出力失敗。選択数と空き容量を確認してください。")),true);
            else S->Message(S->L(TEXT("Exported · "),TEXT("出力しました · "))+*Result);
        }
    });
}

void SMemoPanel::Backup()
{
    bWorking = true;
    auto Result = MakeShared<bool>(false);
    MemoTasks::Run([Loc=FMemoLocation::Current(),Result]()
    {
        FWorldMemoStore Db;
        FString File;
        *Result = Loc.Connect(Db) && Db.Backup(File);
    },[Weak=SharedThis(this).ToWeakPtr(),Result]()
    {
        if (auto S = Weak.Pin())
        {
            S->bWorking = false;
            S->Message(*Result ? S->L(TEXT("Database saved in backups/ · copy images/ separately"),TEXT("DBを backups/ に保存。images/ も別途コピーしてください"))
                : S->L(TEXT("Backup failed"),TEXT("バックアップ失敗")),!*Result);
        }
    });
}

void SMemoPanel::Import()
{
    if (!CanLeave()) return;
    bWorking = true;
    auto Result = MakeShared<FIntPoint>(-1,0);
    MemoTasks::Run([Loc=FMemoLocation::Current(),Result]()
    {
        FWorldMemoStore Db;
        int32 Added = 0, Duplicates = 0;
        if (Loc.Connect(Db) && Db.Import(Loc.Path/TEXT("inbox/notes.json"),Added,Duplicates)) *Result = FIntPoint(Added,Duplicates);
    },[Weak=SharedThis(this).ToWeakPtr(),Result]()
    {
        if (auto S = Weak.Pin())
        {
            S->bWorking = false;
            if (Result->X < 0) S->Message(S->L(TEXT("Check inbox/notes.json and project key"),TEXT("inbox/notes.json とプロジェクトIDを確認してください")), true);
            else
            {
                S->Load();
                S->Message(FString::Printf(TEXT("%s %d    %s %d"),*S->L(TEXT("Imported"),TEXT("取込")),Result->X,
                    *S->L(TEXT("Duplicates"),TEXT("重複")),Result->Y));
            }
        }
    });
}
