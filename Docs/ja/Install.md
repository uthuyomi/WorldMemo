# インストールと最初のメモ

[English](../en/Install.md) · [操作ガイド](Guide.md) · [対応状況](Verification.md)

## 導入方法を選ぶ

- **サンプルから試す**　リポジトリをクローンするかソース一式を展開します。直下の WorldMemoLab.uproject はプラグインを有効化済みです。中庭はプレイ開始時に生成するため、開始前の Entry マップは空です。オフライン検証用に、サンプルでは UE の HTTP 通信を無効化して Null HTTP を使います。プラグインは導入先の通信設定を変更しません。
- **既存のC++プロジェクトへ導入する**　エディターを閉じ、`Plugins/WorldMemo` フォルダーごとコピーします。`プロジェクト/Plugins/WorldMemo/WorldMemo.uplugin` になることを確認してください。サンプルの Config と Source はコピーしません。エンジン側との二重インストールを避けます。
- **Blueprint専用プロジェクトへ導入する**　エンジンとビルドIDが一致する信頼できるWin64エディター用ビルドがあれば、プラグイン一式を同じ位置に置きます。ソースしかない場合や版が異なる場合は、C++ビルド環境を入れ、プロジェクトのコピーで「ツール → 新規C++クラス」から空のクラスを追加してください。これでソースプラグインをビルドできるようになります。ゲームロジックは引き続きBlueprintで作れます。ネイティブプラグイン入りのパッケージ作成にも対応ツールチェーンが必要です。

最初は **UE 5.6.1** を使用します。WindowsではVisual Studio 2022の「C++によるゲーム開発」、MSVC x64、Windows SDK、.NET Framework SDKを用意します。UnrealBuildToolが指定するバージョンを優先し、別バージョンのDLLは流用しません。[Epicのセットアップガイド](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine)

## 既存プロジェクトで有効にする

**ソースからの場合は、Editor ターゲットをビルドする前に有効化します。** エディターを閉じ、バックアップした .uproject の既存の `Plugins` 配列に次の1項目を追加します。WorldMemo の行がすでにあれば、その Enabled を true にします。Plugins 配列がなければ作成し、他の項目は残してください。ビルド済みのプラグインなら「編集 → プラグイン」で有効化して再起動する方法もあります。

```json
{ "Name": "WorldMemo", "Enabled": true }
```

UE 付属の SQLiteCore を使用します。C++ から直接呼び出すモジュールでは Build.cs に `WorldMemoRuntime` を追加します。[API の詳細](API.md)

### 起動前に配置を検査する（任意）

Python 3.10 以降があれば [check_install.py](../../Tools/check_install.py) で Win64 の標準的な配置を検査できます。ファイルを読み取るだけで、変更、通信、ビルドは行いません。`UE_ROOT` に Engine の親フォルダーを指定してください。サンプルではリポジトリのルート、単体 ZIP では展開して配置した `Plugins/WorldMemo` で PowerShell を開きます。検査する .uproject のフルパスを引用符なしで入力します。

```powershell
$project = Read-Host "Path to .uproject"
python .\Tools\check_install.py $project --mode source --lang ja
```

- **ビルド前**　`source` は有効化、フォルダーの二重化、両方の Build.cs、ゲームモジュール宣言、SQLiteCore を確認します。
- **Editor ビルド後または Blueprint 専用**　上の `source` を `editor` に変更します。エンジン側とプラグイン側の UnrealEditor.modules の BuildId と、Win64 Development Editor の DLL 2個を照合します。
- **診断の範囲**　`ERROR` なら配置や設定を確認し、解消後に再検査します。`WARN` はエンジンの版を要確認です。標準 JSON の記述、標準 DLL 名と一般的な配置を想定しており、カスタムターゲットや独自の依存関係は対象外です。OK の場合も UE で保存と再起動を試します。

## Windowsでサンプルをビルドする

Engine フォルダーの親を環境変数 `UE_ROOT` に設定し、展開先のルートでPowerShellを開いてください。別のプロジェクトでは対象名とuprojectを読み替えます。ビルド先だけでなく、一時ファイル、シェーダーキャッシュ、パッケージ作成用の空き容量も確保します。

```powershell
$project = (Resolve-Path .\WorldMemoLab.uproject).Path
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" WorldMemoLabEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE) { throw "Editor build failed" }
& "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor.exe" $project
```

## 最初の1件を記録する

1. Standalone Gameまたはプレイを開始し、ゲーム画面をクリックします。サンプルではマウスで視点を変え、WASDで移動し、E/Qで上昇・下降します。
2. 中央の彫刻を見て **F8** を押します。PIEのイジェクトと競合する場合は「プロジェクト設定 → プラグイン → WorldMemo」で別のキーに変えるか、Blueprintから呼び出します。
3. 気になった点を書きます。Enterで改行、**Ctrl+Enter** で保存、**Esc** で取消です。撮影に失敗しても本文を残せます。
4. **F7** を押し、検索語を入れてEnterで絞り込みます。マップ、位置、画像を確認し、対応状況を変えて保存します。「保存先をコピー」でデータの場所が分かります。
5. 一度終了し、同じプロジェクトで再起動してF7を開きます。エディターでは「ツール → WorldMemo」を使います。プレイ中から開いていたタブは「更新」を押してください。

## 困ったときと削除方法

| 症状 | 確認すること |
|---|---|
| プラグインが見つからない | フォルダーの二重化、エンジン側の別コピー、対象バージョン、SQLiteCoreの有効化 |
| モジュールが見つからない | エディターを閉じ、対象のEditorターゲットを再ビルドします。ビルドIDは手で変更しません。メモリが少ない場合は `-MaxParallelActions=1 -NoPCH` も試せます。 |
| キーが効かない | ゲーム画面にフォーカスを戻し、修飾キーを離します。デバッグキーや既存UIと競合する場合はEnhanced Inputから呼びます。 |
| 保存できない | 書込み権限、プロジェクトキー、容量、他画面での同時編集を確認します。ジャーナルファイルは消しません。 |
| 日本語が欠ける | パッケージの日本語国際化データと、使用許諾のあるフォールバックフォントを確認します。IMEの変換挙動はOSに依存します。 |
| パッケージ版にデータがない | 実行形態でSavedの場所が変わります。同じプロジェクトキーで移行するか、共通の書き込み可能な保存先を指定します。 |
| 移動ボタンがない | Shipping以外のスタンドアロンで Allow Travel が有効な場合に表示します。サンプルでは有効です。 |

削除前にDBと画像を両方退避します。呼び出し元のBlueprintノードやC++依存を外し、プラグインを無効化してエディターを閉じ、再ビルドしてください。サンプル自体はプラグインに依存します。プラグインを外しても保存データは残ります。[復旧方法](Data.md)
