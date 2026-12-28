# 設計と導入時の判断

[English](../en/Design.md) · [導入](Install.md) · [API](API.md) · [検証](Verification.md)

## 現場の使い方を引き継ぐ

以前の探索メモで特に便利だったのは、歩きながら気づいた時点で日本語の短い記録を残し、同じ視点に戻って確認できることでした。修飾キーなしのショートカット、入力前の視点取得、画面中央の判定、プレイヤーとカメラを分けた記録、任意の画像、自由記述、後から見直す手順を引き継ぎました。以前のテキストと画像のペアは[移行ツール](Data.md)で原本に変更を加えずに読み取れます。

旧方式は固有キャラクターの入力ループ、UI の状態、地図の目印、固定ドライブに結び付いていました。キーや操作状態が他の画面と競合しやすく、画像やファイル保存の失敗で本文も失う余地がありました。そのまま組み込むと導入先でキャラクターの変更が必要です。そこで、ローカルプレイヤーごとに処理を管理し、設定は導入側で選べるようにしました。記録するだけでレベルに Actor が残ったりマップファイルが変わったりすることはありません。元ゲームのコードと素材は配布物に含めません。

## 責務とデータの流れ

[プラグイン記述子](../../Plugins/WorldMemo/WorldMemo.uplugin)で Runtime と Editor を宣言します。[UE のプラグイン仕様](https://dev.epicgames.com/documentation/en-us/unreal-engine/plugins-in-unreal-engine)と[サブシステムの生存期間](https://dev.epicgames.com/documentation/en-us/unreal-engine/programming-subsystems-in-unreal-engine)に沿い、Editor が Runtime を参照します。ゲームは Editor なしでリンクできます。

| 担当 | 実装 | 役割 |
|---|---|---|
| セッション | WorldMemoSubsystem | LocalPlayer の生存期間、フォーカス、キー、現コントローラ、一時停止、入力の復帰、Blueprint イベント、終了処理。 |
| 位置と撮影 | MemoCapture | ゲームスレッドでカメラ、Pawn、ビルド、Visibility の命中情報を取得し、パネル表示前に画素をコピー。別スレッドで縮小と圧縮。 |
| 一覧 | MemoUI、MemoNotebook、MemoImages | Slate、32件単位のページ、古い検索結果の破棄、表示時の画像読込み、拡大比較、編集の保護。 |
| 保存 | WorldMemoStore、MemoJson | プロジェクト別の SQLiteCore、パラメータ化した SQL、版付き JSON、更新競合の検出。ワーカーと値を受け渡す。 |
| 現地確認 | MemoTravel、MemoMarkers | ワールドの位置を画面に投影するマーカー、近傍検索、案内、一時的な視点再現。永続マーカー Actor は生成しない。 |
| 外部連携 | MemoExport、Tools | ローカルで JSON、Markdown、CSV、ZIP を作成。受入検査、移行、復旧と、任意の独立した Issue ツール。 |
| レベル編集 | WorldMemoEditor | ツールメニュー、ドッキング可能な Slate パネル、透視ビュー移動、一時的な領域の読込み。 |

画像取得・圧縮・添付・容量判定に失敗した場合は本文だけの保存を試します。本文も確定できなければ、入力内容を残してパネルにエラーを表示します。画面からの読出しとオブジェクト生成にはゲームスレッドを使います。UI では主要な保存、画像の展開、一覧の検索、書出しを別スレッドに渡します。C++ や Blueprint の同期処理、ごみ箱、直前の編集を戻す操作などには待ち時間が生じます。大量処理は[API](API.md)、失敗時の手順は[データ仕様](Data.md)を参照してください。

### 入力と表示

[ゲーム内 Slate](https://dev.epicgames.com/documentation/unreal-engine/using-slate-ingame-in-unreal-engine) により、同じパネルをゲームとエディターで使えます。複数行の編集欄にフォーカスを移して入力し、閉じたときにコントローラの入力抑制、マウス、フォーカスを戻します。ビューポートを通らず機器を直接監視するゲーム処理は、記入中でも反応する場合があります。該当する処理を Is Notebook Open で抑制してください。PIE や既存ゲームで F8 を使う場合はキーを変更できます。

ゲームパッド、複合キー、キー変更画面などに合わせるには組込みキーをオフにし、[Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/enhanced-input-in-unreal-engine) からサブシステムを呼びます。画面は導入側の [UMG](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-ui-designer-quick-start-guide-in-unreal-engine) や Slate に差し替えられます。既存の入力マッピングにアセットを挿入しません。日英表示では言語選択と共通のカテゴリ・状態 ID を使います。他言語には表示関数とカテゴリ名を追加し、対象言語とフォントもパッケージに含めてください。自動翻訳は行いません。

### SQLite と JSON を採用した理由

| 方式 | 読み書き | 復旧と受渡し |
|---|---|---|
| 単一 JSON | 小さな例を作りやすい。変更のたびに全体の再書込み、検索のたびに全件読込みが生じ得る。 | 点検しやすい。ファイルの破損が全件に影響し得る。 |
| 1件ずつテキストや JSON | 編集の影響を限定できる。大量のフォルダを横断してタグや距離で一覧にするには別の索引が必要。 | 個別保管に向く。一括更新や重複判定の調整が必要。 |
| SQLiteCore と JSON 本文 | 更新順・マップの索引、トランザクション、版照合、ページ分割が使える。部分一致や距離順は対象行を走査する場合がある。 | ジャーナル復旧には対応するファイルシステムが必要。交換には JSON と相対画像パスを使用。 |

表は仕組みを比較したものです。[実測](Verification.md)の対象は採用した実装です。正規化した同じパスでは、同一プロセス内で接続を共有して処理を直列化します。ローカルの保存先を使い、同時に書くプロセスをひとつにしてください。画像は DB の外にあるため、ファイル移動と DB 確定の間に異常終了すると未参照画像が残る場合があります。空でないジャーナルや WAL が残れば通常の読込みを止めます。原本を保全して別フォルダへ復旧します。

### 空間情報と安全な移動

UE5 の[大規模座標系](https://dev.epicgames.com/documentation/en-us/unreal-engine/large-world-coordinates-project-conversion-guidelines-in-unreal-engine-5)に合わせ、原点の移動分を加えた絶対 cm を倍精度で記録し、使うときに現在の原点を引きます。カメラ、プレイヤー、命中点を用途ごとに区別します。視点再現中の新規メモは元 ID を残し、再現中のカメラを点検場所とします。対象 Actor が改名・削除されても記録座標は残ります。

[World Partition](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine) では一時的なストリーミングソースで対象の有効化を要求し、完了を待ちます。通常のストリーミングでは導入先が宣言済みのレベルと照合して読込みと表示を確認します。移動後の領域維持はホストのストリーミングボリュームやプレイヤー側が担当します。視点の一時再現では解除までソースを維持します。マップ相違、安全でない移動先、タイムアウトでは中止します。物理移動の対象は足場がある場所で直立する球・カプセル形状の Pawn に限ります。動的なデータレイヤーや名前が変わる Level Instance、独自重力、移動床、Actor ごとの権限は導入先で個別に確認します。マップの自動切替や任意のアセット読込みは行いません。

[非同期キュー](../../Plugins/WorldMemo/Source/WorldMemoRuntime/Private/WorldMemoRuntime.cpp)が Future を所有します。処理待ちのときだけ Ticker を登録します。解除後にもデリゲートが残ることがあるため、デリゲートには同期オブジェクトを持たせません。`OnEnginePreExit` で新規受付を止め、実行済みの作業を待ち、画面への通知を止めます。画像の圧縮待ちで未着手だった本文は画像なしで書込みを試みます。未保存の下書きや強制終了の復旧には適用されません。

## 関連ツールとの使い分け

2026年12月28日に資料と掲載情報を調べました。第三者の実装の取り込みや比較ベンチマークは行っていません。

| ツール | 公開資料の用途 | WorldMemo と併用する場合 |
|---|---|---|
| [World Bookmarks](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-bookmarks) | エディターのカメラ、範囲、データレイヤーなどの作業状態を復元。 | 編集範囲をブックマークし、プレイごとの観察をメモで管理する。 |
| [Doodle](https://dev.epicgames.com/documentation/unreal-engine/doodle-in-unreal-engine) | エディター画面に描き込んでレビュー用のスケッチを保存。 | 構図を絵で説明し、ゲームで発見した位置をメモに残す。 |
| [Level Notes & Reviews](https://www.fab.com/listings/12bcace7-701f-4f16-8035-28b587c8f5ef) | エディターや PIE のピン、Actor への紐付け、担当とレビュー。 | Actor が後で移動しても取得時の位置を残したい場合にプロジェクト別の外部記録を使う。 |
| [QA Pro](https://www.fab.com/listings/d6c69198-dab1-457f-924b-3ed7d3314f22?lang=en) | パッケージ済みゲームで実行状況と一緒に不具合を報告。 | 共有前に内容を点検する運用ではローカルで整理して選択出力する。 |
| [BetaHub](https://github.com/betahub-io/unreal-plugin) と [JiraBugTracker-UE5](https://github.com/DanielKocan/JiraBugTracker-UE5) | ゲームから専用サービスへ、またはエディターから Jira へ報告。 | 外部クライアントが必要なら公開 JSON を利用する。ゲーム内のアカウントやアップロードは不要。 |

各製品は独立しています。上記製品のデータの直接取込み、双方向同期、自動連携は含みません。

## 配布前に確認すること

独自に作成したコード、ドキュメント、図案には [MIT](../../LICENSE) を適用します。中庭は利用者の UE に付属するリソースを参照し、コードで組み上げます。エンジンのライブラリ、オブジェクトコード、元アセット、既存ゲームの素材はリポジトリに含めません。エンジンのプラグインとその依存物は導入先で供給します。実演画像と動画には起動中のサンプルを使います。

一般公開の前に [Unreal Engine EULA](https://www.unrealengine.com/eula/unreal?lang=en-US) の現行版、特に第5条と第6条(d)を確認してください。Epic は Engine Tools を含む製品について配布経路を定めています。特にエディター連携部分について、各配布物の分類と利用可能な経路を確認し、該当する場合は指定された経路を使います。MIT 表示だけで Epic の制作物に関する権利は付与されません。権利、配布内容、名義、経路を管理者が確認するまで非公開で管理します。ここでは法的な適否を断定しません。
