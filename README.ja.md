# WorldMemo

[English](README.md) · [導入手順](Docs/ja/Install.md) · [操作ガイド](Docs/ja/Guide.md) · [Blueprint と C++](Docs/ja/API.md) · [検証結果](Docs/ja/Verification.md)

WorldMemo は、Unreal Engine のゲーム内を歩きながら、気づいたことをその場に残せるオープンソースの点検ツールです。

問題を見つけたら **F8** を押し、一言書いて **Ctrl+Enter** で保存します。座標、カメラの向き、注視対象、取得できた場合はスクリーンショットも記録します。後で **F7** を開いて整理し、現地に戻れます。基本機能はローカルで動作し、サーバー、アカウント、AI サービスは不要です。

![サンプルの中庭で開いたクイックメモ](Docs/media/quick-ja.png)

[41秒のゲーム内実演動画](Docs/media/worldmemo.mp4) · [サンプルデータ](Examples/notes.json) · [データ仕様](Docs/ja/Data.md)

## 最初の1件を保存する

最初の対応対象は **Windows x64 版 Unreal Engine 5.6.1** です。現在はリリース候補です。[検証済みの環境と制限](Docs/ja/Verification.md) を確認し、プロジェクトのバックアップを取ったうえで開発用ビルドから試してください。

### 付属のサンプルを試す

1. リポジトリをクローンするか、全ソースを含む ZIP を展開します。[UE の C++ 開発環境](Docs/ja/Install.md) を用意し、環境変数 `UE_ROOT` にエンジンのインストール先を設定します。
2. リポジトリ直下で PowerShell を開き、エディター用ビルドを作成して起動します。

```powershell
$project = (Resolve-Path .\WorldMemoLab.uproject).Path
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" WorldMemoLabEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE) { throw "Build failed" }
& "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor.exe" $project
```

3. **プレイ → スタンドアロンゲーム** を開始し、ゲーム画面をクリックします。プレイ開始時に彫刻のある中庭を生成します。マウスと WASD で移動し、柱に視線を向けて **F8** を押します。本文を入力して **Ctrl+Enter** で保存します。
4. **F7** で一覧から選択し、本文、位置、画像を確認します。ゲームを再起動して同じメモを開きます。エディターでは同じマップを開いて **ツール → WorldMemo** を選択します。

### 自分のプロジェクトに入れる

1. エディターを閉じ、[Plugins/WorldMemo](Plugins/WorldMemo) フォルダだけをプロジェクトの `Plugins/WorldMemo` にコピーします。その直下に WorldMemo.uplugin があることを確認します。
2. **ソースから導入する場合**は、バックアップした `.uproject` の `Plugins` 配列で `{ "Name": "WorldMemo", "Enabled": true }` を有効にしてから、対象プロジェクトの Editor ターゲットをビルドします。UE 同梱の SQLiteCore を使用します。
3. **ビルド済みの場合**は、使用中の UE と一致するものを配置し、**編集 → プラグイン** で WorldMemo を有効化して再起動します。Blueprint 専用の導入、[配置検査ツール](Tools/check_install.py)、必要な開発環境は [導入ガイド](Docs/ja/Install.md) を参照してください。GameMode、Pawn、PlayerController、HUD、レベルはそのまま使えます。
4. **プロジェクト設定 → プラグイン → WorldMemo** を確認します。PIE のイジェクトと F8 が競合する場合は空きキーに変更するか、[Blueprint の入力](Docs/ja/API.md) を使います。現地移動はサンプルで有効にしています。自分のプロジェクトで使うには設定で許可します。

## 点検と共有

![サンプル内のメモ一覧と対応状況、撮影画像](Docs/media/notebook-ja.png)

| やりたいこと | 操作 |
|---|---|
| その場で記録する | F8 で開き、本文を入力して Ctrl+Enter で保存。Enter で改行、Esc で取消。 |
| 点検結果を整理する | F7 でマップ、タグ、対応状況、カテゴリを絞り込み、編集して保存。 |
| 記録地点を探す | F6 でマーカーを表示。F5 で画面中央に最も近いものを開き、「案内」で方向と距離を確認。 |
| 修正結果を確認する | 同じマップで視点を再現するか、エディターで現地を表示。もう1枚撮影して比較。 |
| 選択したメモを共有する | 行にチェックを入れ、JSON、Markdown、CSV、画像付き ZIP を出力。 |

標準の保存先は `Saved/WorldMemo/<プロジェクト識別子>/` です。「保存先をコピー」で実際の位置が分かります。データベースと画像を一緒にバックアップしてください。共有前には画像の写り込み、パス、本文、ビルド情報、メタデータを確認します。[GitHub Issues 連携](Docs/ja/GitHub.md) は任意の別ツールです。投稿には対話的な確認が必要です。プラグインに自動送信機能はありません。

## ドキュメント

| 内容 | 日本語 | English |
|---|---|---|
| 導入・クイックスタート | [導入](Docs/ja/Install.md) | [Install](Docs/en/Install.md) |
| キー・設定・実用例 | [操作](Docs/ja/Guide.md) | [Field guide](Docs/en/Guide.md) |
| Blueprint・C++・UI 拡張 | [API](Docs/ja/API.md) | [API](Docs/en/API.md) |
| スキーマ・移行・復旧 | [データ](Docs/ja/Data.md) | [Data](Docs/en/Data.md) |
| 任意の GitHub Issues 連携 | [GitHub](Docs/ja/GitHub.md) | [GitHub](Docs/en/GitHub.md) |
| AI エージェントへの引継ぎ | [エージェント](Docs/ja/Agents.md) | [Agents](Docs/en/Agents.md) |
| 構成・類似ツールとの比較 | [設計](Docs/ja/Design.md) | [Design](Docs/en/Design.md) |
| 対応環境・検証・性能 | [検証](Docs/ja/Verification.md) | [Verification](Docs/en/Verification.md) |

Shipping ビルドでは既定で無効です。Shipping およびネットワークプレイではカメラ再現と Pawn 移動を使えません。メモはマップファイルから独立して保存します。チーム間の同期や、過去のワールド状態の復元は行いません。

[開発への参加](CONTRIBUTING.md) · [エージェント向け作業規約](AGENTS.md) · [セキュリティ](SECURITY.md) · [変更履歴](CHANGELOG.md) · [MIT ライセンス](LICENSE)

本プロジェクト独自の制作物には MIT ライセンスを適用します。Unreal Engine と付属のアセットは [Epic の利用条件](https://www.unrealengine.com/eula/unreal?lang=en-US) に従います。サンプルはエンジン内のリソースを実行時に参照します。エンジン本体や他作品のゲーム素材は配布物に含めません。
