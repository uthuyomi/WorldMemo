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
| 新規 C++ プロジェクト | 成功 | 付属サンプルで Editor と Game を別々にビルド。プレイ開始時に生成する中庭で実行しました。 |
| ホスト固有の C++ モジュールがないプロジェクト | 成功 | 一致する Editor バイナリを導入。プラグインと検査用モジュールを有効化し、標準のコントローラーで記録、検索、再現、復帰を確認しました。 |
| Blueprint | 成功 | 公開された関数、構造体、イベントを検査。テスト用の K2 グラフを生成、コンパイルし、イベントからインポート処理を実行しました。 |
| PIE と Editor | 成功 | プレイ中に実際の Slate へ文字入力し、保存。Editor パネルから透視ビューポートを移し、記録位置と照合しました。 |
| Standalone と永続化 | 成功 | 画面描画を有効にした別プロセスで記録と再起動を実施。本文、座標、対象、版、画像、削除、取消、復元、絞込み、位置案内とマーカーの選択を検査しました。 |
| 入力・撮影 | 成功 | キーと日英の文字イベントを Slate に送信。入力抑制、元のポーズ、カーソル、重複した移動抑制の復帰を確認。PNG、縮小 JPEG、UI を含む追加撮影、比較、拡大、添付解除、撮影失敗時の本文保存を試しました。 |
| 視点・移動 | 成功 | プレイヤー視点、オフセットしたカメラ（67°）、Pawn なし、過去視点からの再記録を検査。視点復帰、接地移動、足場のない高所の拒否を確認しました。 |
| World Partition | 成功 | UE 付属の Open World テンプレートでストリーミングが有効な状態を確認。通常の再現後、元の Pawn を残して水平距離約1.1 km 先のカメラを再現しました。切替前に表示されていなかった5レベルが表示され、遠方の地形に視線判定が命中しました。視点を戻すと追加分は消え、表示数は元の44に戻りました。 |
| 大規模な既存プロジェクト | 成功 | 非公開の作業コピーで既存 Pawn とコントローラーを維持し、競合するキーを変更。旧メモ9件・画像9点を移行し、再取込で9件の重複を検出。9視点を再現し、開始地点を含む10件を新規保存。4形式を出力し、画像と ZIP 内容を照合しました。 |
| 保存と交換 | 成功 | 日本語、改行、長距離座標、タグと検索、更新競合、復元、別プロジェクト、容量上限、不正パスと未知の版、バックアップ、再取込を検査。端末外に送信せず SQLite と JSON・Markdown・CSV・ZIP を独立に照合しました。 |
| DB の版移行 | 成功 | テスト専用版1の DB に版2の位置索引を追加。異なるキーで更新を行わないこと、遠くから記録した近い対象、球状範囲、削除、復元、解決済みの非表示を検査しました。 |
| 保存中断 | 失敗後に対処 | SQLiteCore で中断直後の自動復旧が失敗しました。未解決のジャーナルを検出したら書込みを停止し、[別の場所で復旧](Data.md)する方式に変更しました。強制終了させた SQLite 書込みのコピーを復旧し、UE で読み直しました。中断前と復旧後の6件（ごみ箱を含む）、画像3点、位置・メディアの索引も照合しました。 |
| オフライン利用 | 成功（アプリ内） | サンプルで UE の HTTP を無効、Null HTTP を有効、Standalone で NetDriver なしと実行時に確認。この状態で保存から出力まで実行しました。OS 全体の通信遮断テストではありません。 |
| 無効化 | 成功 | ホスト側にハード参照のないプロジェクトでプラグインを無効化して再起動。マウントされず、メモ DB は生成されませんでした。 |
| GitHub Issues | 成功（模擬送信） | プレビュー、取消、送信先と変更検査、ラベル、URL、重複、応答喪失、再試行、疑似トークンの除外を検査。実際の Issue は作成していません。 |
| サブレベル | 成功 | 通常マップに動的に宣言した離れたインスタンスをアンロードし、再訪で読み込みと表示が完了してから視点が切り替わることを確認。元のカメラに戻すと読み込み・表示フラグが元に戻り、再びアンロードされました。ホストに登録されていないレベルと別マップは拒否されました。 |
| Win64 Development | 成功 | Cook、Stage、Pak、Archive 後の実行ファイルで保存と再起動を検証。1280×720 の英語ライト・日本語ダーク、960×540 の日本語ライトで各67項目が成功しました。各回で7画面、SQLite、PNG と JPEG、4出力形式を別プログラムで照合しました。 |

### 未検証と既知の制限

- OS の日本語 IME 変換候補の操作、各入力機器、実機ごとの DPI とマルチモニター、長時間のプレイ、VR、分割画面は未検証です。自動入力では確定した日本語文字を送ります。画面上の入力と文字列の保存を確認できます。
- 第三者製カメラ、SpringArm の衝突補正、低速ストレージを使った遠方セルの初回ロード、複雑な Level Instance、データレイヤー、個別のストリーミング管理、実ネットワーク上の権限拒否は追加検証が必要です。World Partition の確認をすべての構成に拡張しないでください。
- 地形、建築、植生、コリジョンなどの観察は実ワールドの独立コピーで行いました。既存の入力経路すべてと同時使用した際の挙動、NPC の行動、夜間の見え方、本番への置換は未検証です。ワールド固有の配布データは含みません。
- UE の起動時に別プラットフォーム用アイコンの読込み警告がありました。テスト実行前に `LogAutomationTest: Error: Condition failed` が6行出ました。WorldMemo を無効化した別ホストの起動時にも同じ6行を確認しました。発生源は未特定です。UE Automation は NullRHI と描画ありの各実行で7件が成功し、各テストの警告・エラー、未実行は0件でした。 テストの判定は Automation の個別結果、スクリーンショット、保存ファイルの検査を使用しました。
- 高解像度画像の GPU 読出し、Blueprint の同期 API などは待ち時間を伴います。同じ保存先への複数プロセスからの同時書込みは避けてください。停電を伴うストレージ障害や全ファイルシステムでの回復成功は保証できません。


## 実測結果

計測準備中です。

### 計測方法

[サンプルの計測コード](../../Source/WorldMemoLab/FieldLabBench.inl) と [集計コード](../../Tools/measurements.py) を使用しました。入力は座標と日英テキストを持つ、画像なしの合成メモです。新しい保存先で100件、1,000件、10,000件まで順に増やします。各件数で同じテストメモを1回追加・19回更新し、1回ごとに先頭32件を取得して「広場」で全件に一致する検索を行います。各操作の所要時間は20回の平均です。登録済み件数と戻り値も検査します。

- **保存**は SQLite 書込みの確定までです。スクリーンショットの GPU 読出しやエンコードは含みません。**一覧**は先頭ページの問合せとレコードの復元までです。**画面表示**は一覧を開いてから検索が終わり、パネルが初めて描画されたことを検出するまでです。フレームの待ち時間を含みます。
- **待機**は有効なプラグインで画面とマーカーを閉じた状態です。**一覧表示中**と**マーカー表示中**は片方だけ有効にします。各状態で最初の45フレームを除外し、続く600フレームを記録します。マーカーの既定上限は32件で、表示範囲・画角・重なりにより実際に表示される数は変動します。
- **CPU** は UE の `FPlatformTime::GetCPUTime().CPUTimePct` によるプロセス全体の CPU 利用率、**Game** はゲームスレッド、**GPU** は `RHIGetGPUFrameCycles` の有効値の平均時間です。GPU 欄の単位はミリ秒です。**RSS** と **Private** は各状態の測定終了時のプロセス全体の物理メモリとプライベートメモリです。専有 VRAM やプラグイン単独の割当量は測定していません。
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
& $editor $project @common -nullrhi "-ExecCmds=Automation RunTests WorldMemo;Quit" `
    "-TestExit=Automation Test Queue Empty" "-ReportExportPath=$report"
if ($LASTEXITCODE) { throw "UE automation" }
$index = Get-Content -Raw -Encoding utf8 "$report\index.json" | ConvertFrom-Json
$index.tests | Format-Table fullTestPath,state
if ($index.failed -or $index.notRun -or $index.succeeded -lt 7) { throw "Incomplete test group" }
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
```

#### 4 · Benchmark

```powershell
$folders = @()
foreach ($repeat in 1..3) {
    $id = [guid]::NewGuid().ToString("N")
    $params = $common + $render + @("-WorldMemoLab=bench","-WorldMemoRun=$id",
        ('"-UserDir='+$userRoot+'"'),'"-ExecCmds=t.MaxFPS 0,r.GPUStatsEnabled 1"')
    $run = Start-Process -FilePath $game -ArgumentList $params -Wait -PassThru -WindowStyle Hidden
    if ($run.ExitCode) { throw "Benchmark failed" }
    $folders += "$lab\$id\bench"
}
python Tools/measurements.py @folders --csv "$dest\measurements"
if ($LASTEXITCODE) { throw "Missing counter or incomplete run" }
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
