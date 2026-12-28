# Blueprint と C++ の利用ガイド

[English](../en/API.md) · [導入](Install.md) · [データ仕様](Data.md) · [操作ガイド](Guide.md)

WorldMemo はローカルプレイヤーごとのサブシステムとして動作します。既存の GameMode、HUD、Pawn、入力設定、PlayerController をそのまま使えます。標準ショートカットが反応するのは第1プレイヤーのゲーム画面にフォーカスがあるときです。分割画面でも標準パネルはビューポート全体を覆うため、プレイヤーごとに独立した UI が必要な場合は対象のローカルプレイヤーを指定し、独自の表示レイヤーを用意します。

## Blueprint の例 1　標準のクイックメモを開く

1. プラグインを有効にして再起動します。既存の **Player Controller** Blueprint に単発の入力イベントを追加します。[Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/enhanced-input-in-unreal-engine) を使う場合は、既存の Mapping Context で空きキーをデジタルアクションに割り当て、**Started** を使います。
2. アクション検索で **World Memo Subsystem** を探し、Local Player Subsystems の取得ノードを置きます。対象は自分のローカルプレイヤーです。Widget から呼ぶときは Get Owning Player を使います。マルチプレイ時は **Is Local Controller** で分岐し、取得結果を Is Valid で確認します。
3. Started をサブシステムの **Open Quick Memo** に接続します。戻り値が true なら開始できました。撮影処理の後で入力欄が開きます。画像が取得できない場合は本文だけでも保存できます。毎フレーム呼ぶ必要はありません。
4. Begin Play で **On Saved** に一度だけイベントをバインドします。受け取った World Memo を Break し、Id、Revision、Images、Body を確認します。Id を **Read Memo** に渡すと保存結果を読み直せます。別の入力に **Open Notebook** を割り当てます。
5. 入力を自前で管理するときは Project Settings で Shortcuts をオフにするか、**Set Shortcuts Enabled** に false を渡します。パネルが閉じると移動・視点・一時停止の制御がゲームへ戻ります。ゲーム側がデバイスを直接監視している場合は、**Is Notebook Open** が true の間、その処理を止めてください。

## Blueprint の例 2　独自の UMG 画面で記録する

入力イベントから **Snapshot** を呼び、戻り値を Draft という変数に昇格します。これで入力開始前の座標を保持できます。自分の Widget で本文を受け取ったら **Set Members in World Memo** の Body と必要な任意項目だけを表示して Draft に設定し、**Save Memo** に参照渡しします。失敗したときは下書きを保持します。成功時は更新後の Revision を保持し、次の編集前に Id で読み直します。

一覧は **Make World Memo Query → Search Memos → For Each Loop** で構成できます。Limit を 32 にし、Offset と取得件数の和が Total 未満のときだけ Offset を 32 増やします。Snapshot が取得するのは位置・対象・ビルドなどの情報です。ゲーム画面も自動で撮る場合は標準のクイックメモを使います。

参考になる資料は Epic の [Subsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/programming-subsystems-in-unreal-engine) と [UMG クイックスタート](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-ui-designer-quick-start-guide-in-unreal-engine) です。このリポジトリには [Blueprint のコンパイル・実行テスト](../../Plugins/WorldMemo/Source/WorldMemoEditor/Private/Tests/WorldMemoGraphTest.cpp) と [サンプルの操作コード](../../Source/WorldMemoLab/FieldLabCheck.cpp) があります。

### 保存と更新をテストする

| 手順 | 想定する結果 |
|---|---|
| Snapshot で Draft を作り、Body を「柱の表面を確認」、Tags に `courtyard`、Metadata に `lightingPass` と値 `afternoon` を設定。Save Memo を1回呼ぶ | 戻り値が true。同じ Id を Read Memo で取得すると Revision は1で、本文、タグと値が残ります。 |
| 読み出した値を Old と Working の2変数にコピーし、Working の Status だけを `Review` に変更して保存 | 再読込すると Revision は2、状態は確認待ちです。 |
| Old のまま再度 Save Memo を呼ぶ | 戻り値は false。Revision は2のままです。最新の項目を取り直し、異なる部分を表示して反映する変更を選びます。 |

保存には **変数** をつなぎます。イベントのたびに Snapshot を作り直すと新しい Id になり、更新になりません。自動テスト `WorldMemo.API.CompiledBlueprint` の `ImportObservation` と `RecordObservation` はテスト用に作るカスタムイベントです。実プロジェクトでは自分の入力イベントを使えます。

## C++ の例

利用側モジュールの Build.cs のコンストラクタに `PrivateDependencyModuleNames.Add("WorldMemoRuntime");` を追加します。公開ヘッダーで型を公開する場合は PublicDependencyModuleNames に追加します。Editor ターゲットを再ビルドし、ゲームモジュールのゲームスレッドで次の例を呼び出します。

```cpp
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "WorldMemoSubsystem.h"

bool ReportSurface(APlayerController* PC, const FString& Observation, FString& Id)
{
    Id.Reset();
    ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
    auto* Book = Player ? Player->GetSubsystem<UWorldMemoSubsystem>() : nullptr;
    if (!Book || Observation.TrimStartAndEnd().IsEmpty()) return false;

    FWorldMemo Note = Book->Snapshot();
    if (Note.Id.IsEmpty()) return false;
    Note.Body = Observation;
    Note.Category = TEXT("Material");
    Note.Tags.Add(TEXT("courtyard"));
    Note.Metadata.Add(TEXT("lightingPass"), TEXT("afternoon"));
    if (!Book->SaveMemo(Note)) return false;
    Id = Note.Id;
    return true;
}

bool RequestReview(UWorldMemoSubsystem* Book, const FString& Id)
{
    FWorldMemo Row;
    if (!Book || !Book->ReadMemo(Id, Row)) return false;
    Row.Status = TEXT("Review");
    return Book->SaveMemo(Row);
}
```

## 公開 API

| API | 使い方と戻り値 |
|---|---|
| OpenQuickMemo、OpenNotebook | パネルを開きます。既に操作中、またはセッションがない場合は false です。 |
| IsNotebookReady | 描画済みで、検索、書込み、表示用画像の読み込みが終了したときに true。画像ファイルの正常性は保証しません。自動操作はタイムアウトを設けてください。 |
| CloseNotebook、IsNotebookOpen | どちらのパネルも閉じられます。強制終了では未保存の編集を破棄します。既にワーカーに渡った書込みは完了する場合があります。 |
| Snapshot、SaveMemo | 位置を採取して1件を追加・更新します。最初の保存で Revision は 1 です。成功時に入力変数を更新します。他の編集で古くなった場合は再読込し、内容を照合してください。 |
| ReadMemo、SearchMemos | 有効な1件を Id で取得、または検索してページと総件数を取得します。削除済みの検索には bTrash を使います。 |
| DeleteMemo | レコードと false でごみ箱へ移し、true で復元します。Project と Revision を保持してください。 |
| ExportMemos、ImportMemos | 出力にはレコード配列、取込には信頼できる JSON ファイル名を渡します。成功したらディレクトリや件数を参照します。通信は発生しません。 |
| SetMarkersVisible、InspectMarker | マーカーを切り替え、画面中央に最も近い表示中のマーカーを開きます。 |
| NavigateToMemo、ClearNavigation | 現在のマップ内で記録地点への方向と距離を表示し、案内を解除します。 |
| Revisit、EndCameraPreview | 安全確認付きの移動を要求します。CameraOnly はカメラの一時再現です。EndCameraPreview で元の視点に戻し、待機中の要求も取り消します。 |
| OnSaved | サブシステムまたはゲーム内標準パネルの保存成功時に通知します。取込、ストアの直接操作、ごみ箱への移動は別です。 |
| OnTravelFinished | 開始した要求の結果と理由を返します。理由は moved、preview、unsafe、blocked、context、bounds、camera、timeout です。開始を拒否した場合は Revisit が即時に false を返します。キャンセル時に通知はありません。 |

## 拡張の境界

- **UI**　独自の UMG や Slate からサブシステムを利用できます。Slate では [WorldMemoWidgets.h](../../Plugins/WorldMemo/Source/WorldMemoRuntime/Public/WorldMemoWidgets.h) の `FWorldMemoPanelActions` を構成し、許可する操作だけを渡して `WorldMemoWidgets::Notebook` を組み込めます。スタイルと訳語は MemoUI.cpp にあります。翻訳時も保存用のカテゴリ名と状態値は維持します。[ゲーム内 Slate](https://dev.epicgames.com/documentation/unreal-engine/using-slate-ingame-in-unreal-engine) も参照してください。
- **エディター**　Editor ターゲットだけで `WorldMemoEditor` に依存させます。`IWorldMemoEditorModule::CreateNotebook(OnClose)` でツールメニューと同じパネルを埋め込めます。`FocusMemo` は現在のマップの透視ビューを移動します。独自パネルを破棄するときは、モジュールをアンロードする前に Widget を解放し、`ReleaseRegion()` で一時的に読み込んだ範囲を解放します。
- **マーカー**　`FWorldMemoStore::QueryMarkers(Map, Eye, RadiusCm, Limit, bHideResolved, Out)` は、絶対座標 Eye から半径 RadiusCm 以内にあるピンを近い順に最大500件返します。距離の単位は cm です。`FWorldMemoMarker` の内容は Id、Category、Position です。本文は必要なときに `Find` で取得できます。標準パネルは約2秒ごとに表示上限の3倍までを候補に取り、画面に投影して重なりを抑えます。
- **ストレージ**　Blueprint の同期 API は少量の処理向けです。大量処理ではゲームスレッドで有効設定と上限、`FWorldMemoStore::DefaultRoot()`、`ProjectKey()` を取得し、値をワーカーへ渡します。ワーカー内で独立したストアを構築して `Open` を呼び、結果と失敗時の `Error()` を確認します。UObject を触る前にゲームスレッドへ戻します。同じプロセスで同じパスに接続する場合は SQLite の処理を直列化します。ネットワーク共有や複数プロセスでの同時書込みは避けてください。
- **データ交換**　単一レコードは `Encode` と `Decode`、ファイル全体は `Import` と `Export` で扱います。任意の短い文字列は Metadata に入れます。取込データに記載されたアセットを自動ロードしたり、コマンドを実行したりしないでください。
- **権限とビルド**　標準画面とサブシステムは設定を確認します。低レベルのストアを直接呼ぶ C++ 側では権限を確認してください。製品版への開発機能の混入や、任意座標を受け取る RPC の追加は避けてください。[公開ヘッダー](../../Plugins/WorldMemo/Source/WorldMemoRuntime/Public) と [エージェント向け資料](Agents.md) も用意しています。
