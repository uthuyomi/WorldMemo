# 対応環境・検証記録・性能

[English](../en/Verification.md) · [導入](Install.md) · [使い方](Guide.md) · [バックアップ](Data.md)

初回候補版 0.1.0-rc.1 の検証記録です。結果は記載した機材・ビルド・操作の範囲に限ります。テストマップでの成功と、導入先のすべてのゲーム機能との互換性は分けて判断してください。

## エンジンとプラットフォーム

最初の対応対象は **Windows x64 の UE 5.6.1** です。2026年12月28日の調査時点では、Epic が同月10日に [Unreal Engine 5.9](https://www.unrealengine.com/news/unreal-engine-5-9-is-now-available) を発表しています。表のリンク先は各版のリリースノートです。ビルドを実施したのは「実機確認」の行です。

| UE 系列 | 状況 | 移植時に確かめる点 |
|---|---|---|
| [5.0](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5.0-release-notes?application_version=5.0) · [5.1](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5.1-release-notes?application_version=5.1) | 未検証 | サンプルで指定した Unreal5_6 のインクルード順と V5 のビルド既定値を各版に合わせます。大規模座標、入力プロセッサ、画像、ストリーミングソースを確認し、従来入力と Enhanced Input を別々に試します。 |
| [5.2](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5.2-release-notes?application_version=5.2) · [5.3](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5.3-release-notes?application_version=5.3) | 未検証 | ターゲット設定、Level Instance の名前、PIE の接頭辞、エディターの読込み範囲の寿命、一時テクスチャ生成の引数を調べ、大規模座標と日本語を往復させます。 |
| [5.4](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-4-release-notes?application_version=5.4) · [5.5](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-5-release-notes?application_version=5.5) | 未検証 | ランタイムハッシュの種類、セルの有効化、通常のサブレベルと原点移動を確認します。SQLiteCore の SQL 機能、Slate、画像 API も照合します。 |
| [5.6](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-6-release-notes?application_version=5.6) | **5.6.1 実機確認** | 確認項目は下表を参照してください。他のパッチは再ビルドし、異なる BuildId のバイナリを流用しません。 |
| [5.7](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-7-release-notes?application_version=5.7) · [5.8](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-8-release-notes?application_version=5.8) | 未検証 | 対応する MSVC・SDK と推奨インクルード順で両ターゲットを再ビルドします。UBT 診断、撮影デリゲート、エディターの範囲読込み、Cook 後の言語データ、起動条件を再確認します。 |
| [5.9](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes?application_version=5.9) | 未検証 | クリーンビルドから開始し、廃止・変更された Editor API、ストリーミングソースの管理、Slate のフォーカス、パッケージでの DB と画像書込みを点検します。互換性試験を再実施します。 |

ターゲット設定を変える前に [Epic の移行ガイド](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-migration-guide?application_version=5.9)を確認します。EngineAssociation やモジュールのマニフェストの変更だけでは互換性を判断できません。Linux と macOS への移植では、書込み可能なローカル領域、ファイル名の大文字小文字、パス、代替フォント、IME、macOS の Command+Enter、依存プラグイン、画像の展開、GPU の読出し、描画方式ごとのカウンターを確認します。**両 OS とも今回は実行していません。**

## 実機での確認結果

Windows 11 Pro x64（ビルド 26300）、Core i5-12400、メモリ16 GB、GeForce GTX 1660 6 GB、D3D11、Win64。UE 5.6.1 の CL は 44394996 です。MSVC 14.44.35229 と Windows SDK 10.0.26100.0 を使用しました。UE 推奨の 14.38.33130 とは異なるため、UBT が警告を出しました。

| 試験 | 判定 | 観測内容と範囲 |
|---|---|---|
| 新規 C++ プロジェクト | 成功 | 付属サンプルで Editor と Game を別々にビルド。プレイ開始時に生成する中庭で実行しました。別の場所で全ソースの ZIP を展開し、Unity ビルドを無効にした Editor ターゲットもビルドしました。 |
| ホスト固有の C++ モジュールがないプロジェクト | 成功 | Win64 Editor 用の検証 ZIP を展開し、配置検査と BuildId 照合を実施。プラグインと検査用モジュールを有効化し、標準のコントローラーで記録、検索、画像、入力抑制と復帰を確認しました。 |
| Blueprint | 成功 | 公開された関数、構造体、イベントを検査。テスト用の K2 グラフを生成、コンパイルし、イベントから取込、別の日本語メモの新規保存と更新を実行。タグ、メタデータ、版番号2、古い版の上書き拒否まで確認しました。 |
| PIE と Editor | 成功 | プレイ中に実際の Slate へ文字入力し、保存。Editor パネルから透視ビューポートを移し、記録位置と照合しました。 |
| Standalone と永続化 | 成功 | 1920×1080 の日本語表示で、画面描画を有効にした別プロセスを起動し、記録と再起動の67項目が成功。本文、座標、対象、版、画像、削除、取消、復元、絞込み、位置案内とマーカーの選択を検査しました。 |
| 入力・撮影 | 成功 | キーと日英の文字イベントを Slate に送信。入力抑制、元のポーズ、カーソル、重複した移動抑制の復帰を確認。PNG、縮小 JPEG、UI を含む追加撮影、比較、拡大、添付解除、撮影失敗時の本文保存を試しました。 |
| 視点・移動 | 成功 | プレイヤー視点、オフセットしたカメラ（67°）、Pawn なし、過去視点からの再記録を検査。視点復帰、接地移動、足場のない高所の拒否を確認しました。 |
| World Partition | 成功 | UE 付属の Open World テンプレートでストリーミングが有効な状態を確認。通常の再現後、元の Pawn を残して水平距離約1.1 km 先のカメラを再現しました。切替前に表示されていなかった5レベルが表示され、遠方の地形に視線判定が命中しました。視点を戻すと追加分は消え、表示数は元の44に戻りました。 |
| 大規模な既存プロジェクト | 成功 | 非公開の作業コピーで既存 Pawn とコントローラーを維持し、競合するキーを変更。旧メモ9件・画像9点を移行し、再取込で9件の重複を検出。9視点を再現し、開始地点を含む10件と追加2件を保存。旧メモと合わせた21件で再取込時の重複検出、バックアップ、4形式の出力を確認し、21画像の一致も検証しました。 |
| 保存と交換 | 成功 | 日本語、改行、長距離座標、タグと検索、更新競合、復元、別プロジェクト、容量上限、不正パスと未知の版、バックアップ、再取込を検査。端末外に送信せず SQLite と JSON・Markdown・CSV・ZIP を独立に照合しました。 |
| DB の版移行 | 成功 | テスト専用版1の DB に版2の位置索引を追加。異なるキーで更新を行わないこと、遠くから記録した近い対象、球状範囲、削除、復元、解決済みの非表示を検査しました。 |
| 保存中断 | 失敗後に対処 | SQLiteCore で中断直後の自動復旧が失敗しました。未解決のジャーナルを検出したら書込みを停止し、[別の場所で復旧](Data.md)する方式に変更しました。強制終了させた SQLite 書込みのコピーを復旧し、UE で読み直しました。中断前と復旧後の6件（ごみ箱を含む）、画像3点、位置・メディアの索引も照合しました。 |
| オフライン利用 | 成功（アプリ内） | サンプルで UE の HTTP を無効、Null HTTP を有効、Standalone で NetDriver なしと実行時に確認。この状態で保存から出力まで実行しました。OS 全体の通信遮断テストではありません。 |
| 無効化 | 成功 | ホスト側にハード参照のないプロジェクトでプラグインを無効化して再起動。マウントされず、メモ DB は生成されませんでした。 |
| GitHub Issues | 成功（模擬送信） | プレビュー、取消、送信先と変更検査、ラベル、URL、重複、応答喪失、再試行、疑似トークンの除外を検査。Development で作った DB のコピーを使い、gh と認証環境変数のない状態で、CLI から日本語1件と画像参照2件をプレビュー。DB の SHA-256 は不変でした。実際の Issue は作成していません。 |
| ページをまたぐ一括出力 | 成功 | 独立した標準ホストで 1920×1080 と 1280×720 の各条件に35件を作成。ゲーム内の一覧で先頭32件と次ページの1件を選択し、33件だけを出力しました。Ctrl+F で「瑠璃」に絞ると選択が解除され、表示中の1件だけを出力できました。外部の読取処理で DB 全35件の保持、出力された ID・内容と JSON・Markdown・CSV・ZIP の一致を確認しました。 |
| 既存メニューとの併用 | 成功（入力と状態） | 描画を切った独立コピーで38項目を確認。既存キーを残し、ゲームの地図上で一覧、ヘルプ上でクイックメモを API から開きました。Esc で元のメニューに戻り、元のキーで閉じてメモを再度呼び出しました。カーソルと入力抑制が戻り、取消後に意図しない記録はありませんでした。 |
| サブレベル | 成功 | 通常マップに動的に宣言した離れたインスタンスをアンロードし、再訪で読み込みと表示が完了してから視点が切り替わることを確認。元のカメラに戻すと読み込み・表示フラグが元に戻り、再びアンロードされました。ホストに登録されていないレベルと別マップは拒否されました。 |
| Win64 Development | 成功 | Cook、Stage、Pak、Archive 後の実行ファイルで保存と再起動を検証。1280×720 の英語ライト・日本語ダーク、960×540 の日本語ライトで各67項目が成功しました。各回で7画面、SQLite、PNG と JPEG、4出力形式を別プログラムで照合しました。 |
| Win64 Shipping | 成功 | 実行ファイルから既定設定を検査。機能が無効で、DB、クイック入力、一覧、マーカーが使用できないことを確認しました。明示的に記録を許可した配布形態は未検証です。 |
| 日本語の変換中 | 成功（Slate） | 本文欄の IME コンテキストで「はしら」から「柱」への置換・確定を実行。検索欄でも変換中のキーを検査。Enter、Esc、Ctrl+Enter で意図せず改行・検索・閉じる・保存が起きず、確定後に通常操作に戻りました。 |
| 終了時の保存 | 失敗後に修正 | マーカー照会中に終了すると、最終ログの後で非同期処理の解放に失敗する場合がありました。終了前に実行中の仕事を待ち、画面への通知を止め、未完了の画像を待つ保存では本文を優先するよう変更。パッケージで撮影を切り、保存とマーカー照会を同じフレームで開始して終了しました。3回とも終了コード0で、日本語本文・版・索引をプロセス終了後に照合しました。 |
| 配置検査・補助ツール | 成功 | 単体テストで配置の不備、異なる BuildId、異常な入力、ZIP、旧メモ変換、復旧、AI 向け抽出、Issue の確認手順を検査。JSON Schema を含め **55件** が成功しました。日英の計測表も元の CSV から照合します。 |

### 未検証と既知の制限

- OS の日本語 IME 変換候補の操作、各入力機器、実機ごとの DPI とマルチモニター、長時間のプレイ、VR、分割画面は未検証です。確定文字は Slate の文字イベントから保存まで、自動変換試験は Slate の IME コンテキスト内で確認しています。
- 第三者製カメラ、SpringArm の衝突補正、低速ストレージを使った遠方セルの初回ロード、複雑な Level Instance、データレイヤー、個別のストリーミング管理、実ネットワーク上の権限拒否は追加検証が必要です。World Partition の確認をすべての構成に拡張しないでください。
- 地形、建築、植生、コリジョンの観察に加え、既存キャラクターで入口と階段を往復し、同じ視点で日中と21時の描画を比較しました。会話の開始候補地点では接地、距離、向き、遮蔽を検査しました。全入力経路との併用、NPC の行動、対話、照明の切替時刻、本番への置換は未検証です。ワールド固有の配布データは含みません。
- UE の起動時に別プラットフォーム用アイコンの読込み警告がありました。日本語環境で起動時に出た `LogAutomationTest: Error: Condition failed` は、WorldMemo を無効化した別ホストでも同じ6行を確認しました。`-LogCmds="LogAutomationTest VeryVerbose"` で追跡すると、UE 側の起動時テスト `FStructuredLogFormatTest`（Core::Logging::StructuredLogFormat）で発生していました。全ソース ZIP の別ビルドに `-culture=en` を付けた NullRHI 試験では、この起動時テストも成功し、6行のエラーは出ませんでした。書式比較に失敗した具体的な値は未特定です。WorldMemo の UE Automation は NullRHI と描画ありの各実行で9件が成功し、各テストの警告・エラー、未実行は0件でした。 テストの判定は Automation の個別結果、スクリーンショット、保存ファイルの検査を使用しました。
- 高解像度画像の GPU 読出し、Blueprint の同期 API などは待ち時間を伴います。同じ保存先への複数プロセスからの同時書込みは避けてください。停電を伴うストレージ障害や全ファイルシステムでの回復成功は保証できません。


## 実測結果

画像なしの合成メモを使い、Windows の Development パッケージを D3D11・1280×720 でオフスクリーン描画しました。垂直同期を無効にし、フレームレートの上限を解除しました。独立した3回の測定で合計16,200フレームを採用しました。以下は各指標の中央値です。再計算には [フレーム集計](../measurements/frames.csv) と [操作集計](../measurements/operations.csv) を使用できます。

### 保存と検索（ms）

| 件数 | 保存 | 一覧の先頭32件 | 全件一致検索 | 画面表示 |
|---:|---:|---:|---:|---:|
| 100 | 5.81 | 1.67 | 1.52 | 56.31 |
| 1,000 | 5.43 | 1.56 | 3.13 | 21.33 |
| 10,000 | 5.94 | 2.57 | 60.01 | 24.96 |

### 描画とプロセス負荷

| 件数 | 状態 | CPU % | Game ms | GPU ms | RSS MiB | Private MiB | 平均 ms | P95 ms | 差 ms |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 待機 | 22.5 | 1.84 | 3.22 | 463.7 | 753.4 | 4.64 | 6.30 | — |
| 100 | 一覧表示中 | 25.1 | 2.95 | 3.38 | 494.4 | 788.9 | 5.00 | 6.60 | +0.19 |
| 100 | マーカー表示中 | 22.1 | 2.24 | 3.42 | 495.6 | 790.1 | 5.20 | 7.17 | +0.61 |
| 1,000 | 待機 | 23.1 | 1.89 | 3.25 | 485.9 | 780.5 | 4.82 | 6.31 | — |
| 1,000 | 一覧表示中 | 24.0 | 3.10 | 3.48 | 487.4 | 782.0 | 5.30 | 8.89 | +0.48 |
| 1,000 | マーカー表示中 | 23.0 | 2.07 | 3.23 | 487.8 | 782.4 | 4.75 | 6.69 | -0.07 |
| 10,000 | 待機 | 22.7 | 1.97 | 3.28 | 486.2 | 780.8 | 5.08 | 7.12 | — |
| 10,000 | 一覧表示中 | 22.9 | 3.86 | 3.84 | 487.5 | 782.0 | 6.36 | 8.77 | -0.06 |
| 10,000 | マーカー表示中 | 23.2 | 2.16 | 3.18 | 487.6 | 782.1 | 5.04 | 6.55 | -0.18 |

1万件の各回の保存平均は 5.73–7.34 ms、一覧の初回描画は 24.15–92.23 ms でした。1万件で一覧を開いた後の中央値は、プロセス全体の CPU 使用率 22.9%、物理メモリ 487.5 MiB、GPU 時間 3.84 ms です。待機時と比べたフレーム時間の差の中央値は、一覧で -0.06 ms、マーカーで -0.18 ms でした。別の UE 作業が並行していたため、差をそのままプラグインの負荷とみなすことはできません。

差は、各回で待機時からの増減を求めてから中央値を取ります。1万件での一覧表示の差は、順に −0.0580、−0.3178、+1.2735 ms でした。表の平均時間の列では、一覧と待機の中央値を別々に求めるため、列の値を引いた結果は「差」と一致しない場合があります。各回で最初に開く100件の一覧にも 49.12–184.13 ms のばらつきがあり、表示時間を件数だけで予測することはできません。

測定ごとの[並行作業の記録](../measurements/activity.csv)には、約1.5秒おきに調べた別の UE エディターとビルド関連プロセスの数を残しました。ゲーム起動直前から終了までに1つ以上を検出した標本は、順に **29/30、41/43、30/32** です。エディターは UnrealEditor と UnrealEditor-Cmd、ビルドはコンパイラ、リンカー、ShaderCompileWorker、UnrealPak を数えました。起動と終了も含む標本の割合です。CPU や GPU を占有した時間は表していません。

### Windows での GPU 利用率（別試験）

別の Development 実行で上限を60 fps に設定し、同じ解像度・D3D11 で各状態を600フレームずつ計測しました。[Windows のカウンター](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.diagnostics/get-counter?view=powershell-7.5)を約1秒おきに読み、各区間でゲームプロセスに対応する 3D エンジンの最大利用率と、同じプロセスの専用 GPU メモリ使用量の合計を求めました。下表は採用区間の平均で、端の100 ms と状態の境界をまたぐ区間を除いています。フレーム平均は UE 側で600フレーム分を測った値です。

[Windows 側の集計](../measurements/gpu.csv) はサンプルゲーム全体が対象です。[GPU エンジンごとの利用率とメモリの集計方法](https://devblogs.microsoft.com/directx/gpus-in-the-task-manager/)を踏まえ、PC 全体の負荷やプラグイン単独の占有量には換算していません。上の上限なしの計測とは条件が異なります。

| 件数 | 状態 | 区間数 | GPU 3D % | 専用 MiB | 平均フレーム ms |
|---:|---|---:|---:|---:|---:|
| 100 | 待機 | 9 | 22.3 | 380.2 | 16.67 |
| 100 | 一覧表示中 | 9 | 22.1 | 385.3 | 16.67 |
| 100 | マーカー表示中 | 9 | 20.5 | 385.3 | 16.67 |
| 1,000 | 待機 | 9 | 20.8 | 385.3 | 16.67 |
| 1,000 | 一覧表示中 | 9 | 21.3 | 385.3 | 16.68 |
| 1,000 | マーカー表示中 | 8 | 21.2 | 385.3 | 16.67 |
| 10,000 | 待機 | 9 | 20.6 | 385.3 | 16.67 |
| 10,000 | 一覧表示中 | 8 | 21.4 | 385.3 | 16.70 |
| 10,000 | マーカー表示中 | 8 | 22.0 | 385.3 | 16.68 |

### ほかの UE 処理が動いていた場合

比較用に、終了処理の修正前に別の UE プロセスが動いていた時間帯に完走した3回も残しました。1万件での中央値は保存12.05 ms、先頭32件3.35 ms、全文検索72.77 ms、一覧の最初の描画34.28 ms でした。1,000件の一覧が一度だけ **2,083.83 ms** かかったほか、1万件での保存平均が **59.60 ms** の回もあります。[各回の操作](../measurements/contention/operations.csv) と [フレーム値](../measurements/contention/frames.csv) を参照してください。最初の描画を待つ時間と、画面が開いた後のフレームタイムは別に測定しています。

別の予備試験では大きなワールドの描画やビルドも重なり、1万件での保存平均が215.81 ms に達しました。バックグラウンドの負荷は同じ条件で制御していないため、特定の処理だけを原因と断定できません。実運用では画像の圧縮、同時ビルド、ストレージ、メモリ余力も含めて評価してください。

終了判定を改善した計測スクリプトを、別の UE ゲームが描画中の状態でも実行しました。[2回目の GPU 測定](../measurements/contention/gpu.csv) は全9条件で各9区間を採用。1万件の一覧表示中は3D利用率15.2%、専用メモリ385.1 MiB、フレーム平均17.23 ms でした。利用率の低下だけを速度の向上と解釈しないでください。この例では1回目よりフレーム間隔が長くなりました。

### 計測方法

[サンプルの計測コード](../../Source/WorldMemoLab/FieldLabBench.inl) と [集計コード](../../Tools/measurements.py) を使用しました。入力は座標と日英テキストを持つ、画像なしの合成メモです。新しい保存先で100件、1,000件、10,000件まで順に増やします。各件数で同じテストメモを1回追加・19回更新し、1回ごとに先頭32件を取得して「広場」で全件に一致する検索を行います。各操作の所要時間は20回の平均です。登録済み件数と戻り値も検査します。

- **保存**は SQLite 書込みの確定までです。スクリーンショットの GPU 読出しやエンコードは含みません。**一覧**は先頭ページの問合せとレコードの復元までです。**画面表示**は一覧を開いてから検索が終わり、パネルが初めて描画されたことを検出するまでです。フレームの待ち時間を含みます。
- **待機**は有効なプラグインで画面とマーカーを閉じた状態です。**一覧表示中**と**マーカー表示中**は片方だけ有効にします。各状態で最初の45フレームを除外し、続く600フレームを記録します。マーカーの既定上限は32件で、表示範囲・画角・重なりにより実際に表示される数は変動します。
- **CPU** は UE の `FPlatformTime::GetCPUTime().CPUTimePct` によるプロセス全体の CPU 利用率（論理プロセッサ12個で正規化）、**Game** はゲームスレッド、**GPU** は `RHIGetGPUFrameCycles` の有効値の平均時間です。GPU 欄の単位はミリ秒です。**RSS** と **Private** は各状態の測定終了時のプロセス全体の物理メモリとプライベートメモリです。この上限なしの実行では、GPU 専用メモリとプラグイン単独の割当量は測定していません。
- **平均**はサンプルの Tick 間隔、**P95** はその95パーセンタイルです。**差**は同一実行・同じ件数の待機時平均からの差です。各実行で平均と P95、差を求め、表には各指標それぞれの中央値を示します。サンプリングの変動で小さな負の値になることがあります。実際のゲーム、巨大な画像、ストリーミング、別 GPU での性能は別途計測が必要です。


## 再現手順

[導入ガイド](Install.md) に従って UE_ROOT を設定し、書込み可能なサンプルのルートで PowerShell を開きます。各節は前の節で定義した変数を使います。初回はシェーダーの準備とビルドに時間がかかります。通常の開発環境でのコマンド例です。検証機では空き容量のある別ドライブにエンジンと作業コピーを分け、ユーザー領域とキャッシュも指定しました。UBT と AutomationTool をバンドルされた .NET から起動し、コンパイラの並列度を1に制限しました。実機の出力パスをコピーする必要はありません。

まず Python 3.10 以降で次を実行します。任意で `jsonschema` を入れると、JSON Schema の検査も実行できます。外部サービスへの接続や実際の認証情報は不要です。

```powershell
python -m unittest discover -s Tests -v
if ($LASTEXITCODE) { throw "Offline tests" }
```

`record` は日英の入力、入力制御、撮影、確認、編集、削除と復元、視点、出力を実行します。`reopen` は同じ ID で起動し、保存済みのデータを読み直します。両実行の間で保存先を変えないでください。別の検証では新しい ID を作ります。これらは付属ゲームだけのテスト引数です。

**プロセスの終了コードだけで成功を判定しないでください。** 復旧が必要な DB で読み込みを止めたときに、Windows では終了コードが 0 でも結果に `FAIL open` と `recovery-required` が残りました。必ず各節の最後のファイル検査まで実行します。

#### 1 · Editor

```powershell
$project = (Resolve-Path .\WorldMemoLab.uproject).Path
$editor = "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$build = "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat"
& $build WorldMemoLabEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE) { throw "Editor build" }
$trial = [guid]::NewGuid().ToString("N")
$report = Join-Path $PWD "Saved\Automation\Report-$trial"
$common = @("-unattended","-nop4","-nosound","-NoLiveCoding","-nosplash","-NoAnalytics")
& $editor $project @common -nullrhi -culture=en "-ExecCmds=Automation RunTests WorldMemo;Quit" `
    "-TestExit=Automation Test Queue Empty" "-ReportExportPath=$report"
if ($LASTEXITCODE) { throw "UE automation" }
$index = Get-Content -Raw -Encoding utf8 "$report\index.json" | ConvertFrom-Json
$index.tests | Format-Table fullTestPath,state
if ($index.failed -or $index.notRun -or $index.succeededWithWarnings -or $index.succeeded -lt 9) { throw "Incomplete test group" }
```

#### 2 · Standalone Game

```powershell
$render = @("-RenderOffscreen","-dx11","-windowed","-ResX=1280","-ResY=720","-ForceRes","-NoVSync")
$lab = Join-Path $PWD "Saved\Automation\Lab"
foreach ($action in "record","reopen") {
    & $editor $project -game @common @render "-WorldMemoLab=$action" "-WorldMemoRun=$trial" -JapaneseNotes
    if ($LASTEXITCODE) { throw "Lab $action failed" }
}
python Tests/check_lab.py "$lab\$trial"
if ($LASTEXITCODE) { throw "Saved files" }
```

#### 3 · Development

```powershell
& $build WorldMemoLab Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE) { throw "Game build" }
$uat = "$env:UE_ROOT\Engine\Build\BatchFiles\RunUAT.bat"
$dest = Join-Path $PWD "Artifacts\$trial"
& $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Development `
    -build -cook -stage -pak -archive "-archivedirectory=$dest" -nodebuginfo -unattended
if ($LASTEXITCODE) { throw "BuildCookRun" }
$game = "$dest\Windows\WorldMemoLab\Binaries\Win64\WorldMemoLab.exe"
$packageId = [guid]::NewGuid().ToString("N")
foreach ($action in "record","reopen") {
    $userRoot = Join-Path $dest "TestUser"
    $gameArgs = $common + $render + @("-WorldMemoLab=$action","-WorldMemoRun=$packageId","-JapaneseNotes",('"-UserDir='+$userRoot+'"'))
    $run = Start-Process -FilePath $game -ArgumentList $gameArgs -Wait -PassThru -WindowStyle Hidden
    if ($run.ExitCode) { throw "Cooked $action failed" }
}
$lab = Join-Path $userRoot "Saved\Automation\Lab"
python Tests/check_lab.py "$lab\$packageId"
if ($LASTEXITCODE) { throw "Cooked files" }

$exitId = [guid]::NewGuid().ToString("N")
$last = $common + $render + @("-WorldMemoLab=shutdown","-WorldMemoRun=$exitId",('"-UserDir='+$userRoot+'"'))
$run = Start-Process -FilePath $game -ArgumentList $last -Wait -PassThru -WindowStyle Hidden
if ($run.ExitCode) { throw "Game failed on shutdown" }
python Tests/check_lab.py "$lab\$exitId" --shutdown
if ($LASTEXITCODE) { throw "Final commit" }
```

#### 4 · Benchmark

```powershell
$folders = @()
foreach ($repeat in 1..3) {
    $id = [guid]::NewGuid().ToString("N")
    $params = $common + $render + @("-WorldMemoLab=bench","-WorldMemoRun=$id",
        ('"-UserDir='+$userRoot+'"'),'"-ExecCmds=t.MaxFPS 0"')
    $run = Start-Process -FilePath $game -ArgumentList $params -Wait -PassThru -WindowStyle Hidden
    if ($run.ExitCode) { throw "Benchmark failed" }
    $folders += "$lab\$id\bench"
}
python Tools/measurements.py @folders --csv "$dest\measurements"
if ($LASTEXITCODE) { throw "Missing counter or incomplete run" }
```

Windows で GPU 3D 使用率を追加計測する場合は次を実行します。[計測スクリプト](../../Tools/Measure-Gpu.ps1)が上限60 fps の別プロセスを起動し、新しい保存先の gpu.csv に結果を出力します。英語表記の GPU Engine、GPU Process Memory、System Up Time カウンターが必要です。最後の項目はゲーム終了で専用カウンターが消えたときの終了判定に使い、値は残しません。利用できない場合や1条件5区間未満なら失敗として扱います。

```powershell
.\Tools\Measure-Gpu.ps1 -Game $game -UserRoot $dest
```

停止試験には直前の Development 版テスト用データを使用します。すべての書込み処理を終了してください。次の操作はそのコピーに対する SQLite 書込みを子プロセスで中断し、さらに別の場所に復旧します。実際のゲーム用保存先は指定しません。

#### 5 · SQLite

```powershell
$interrupted = (python Tests/recovery.py $lab $packageId) -replace '^.*-WorldMemoRun=', ''
if ($LASTEXITCODE -or $interrupted -notmatch '^[0-9a-f]{32}$') { throw "Interruption" }
$source = Get-ChildItem "$lab\$interrupted\data" -Directory
if (@($source).Count -ne 1) { throw "Unexpected test data" }
$recovered = [guid]::NewGuid().ToString("N")
python Tools/recover.py $source.FullName "$lab\$recovered\data"
if ($LASTEXITCODE) { throw "Recovery" }
$check = $common + $render + @("-WorldMemoLab=reopen","-WorldMemoRun=$recovered",('"-UserDir='+$userRoot+'"'))
$run = Start-Process -FilePath $game -ArgumentList $check -Wait -PassThru -WindowStyle Hidden
if ($run.ExitCode) { throw "Recovered game" }
python Tests/check_lab.py "$lab\$recovered" --recovered-from "$lab\$packageId"
if ($LASTEXITCODE) { throw "Recovered files differ" }
```

Shipping の確認はサンプル専用の無効化試験です。機能の有効化やテスト用 DB の作成は行いません。

#### 6 · Shipping

```powershell
$ship = Join-Path $dest "Ship"
& $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Shipping `
    -build -cook -stage -pak -archive "-archivedirectory=$ship" -nodebuginfo -unattended
if ($LASTEXITCODE) { throw "Build Shipping" }
$id = [guid]::NewGuid().ToString("N")
$binary = "$ship\Windows\WorldMemoLab\Binaries\Win64\WorldMemoLab-Win64-Shipping.exe"
$shipUser = Join-Path $ship "TestUser"
$params = $common + $render + @("-WorldMemoLab=shipping","-WorldMemoRun=$id",('"-UserDir='+$shipUser+'"'))
$proc = Start-Process -FilePath $binary -ArgumentList $params -Wait -PassThru -WindowStyle Hidden
$record = "$shipUser\Saved\Automation\Lab\$id\shipping\result.txt"
if ($proc.ExitCode -or (Get-Content -Encoding utf8 -Raw $record).Trim() -ne "PASS Shipping defaults") {
    throw "Check Shipping defaults"
}
```
