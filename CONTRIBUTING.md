# Contributing to WorldMemo

[English](#start-small) · [日本語](#開発に参加する) · [Agent handbook](AGENTS.md) · [Security](SECURITY.md)

## Start small

Open a draft change against `main` with one reproducible workflow. In a private checkout, follow the maintainer’s review process. Either English or Japanese is welcome. For a bug, try the same action in WorldMemoLab and state what differed in the host. Describe any unusual input routes, custom controllers, streamed maps or world origins. Use examples that are safe to publish.

1. Follow the [install guide](Docs/en/Install.md). Work on a branch with a copy of your project. Set a unique storage key or use a fresh lab run ID. Close other writers. Inspect `git status --short` before and after testing.
2. Keep public structs and Blueprint names stable. Move engine-specific code into a narrow adapter. The game module must compile without Editor. New integration code must leave local features usable with no network, login or paid service.
3. Add one positive and one failure test. Changes to the exchange format need a schema, example, validator, migration path and an older-data fixture. Check rollback, duplicates, malformed data and partial media. For travel or input work also check teardown and denied operations.
4. Run `python -m unittest discover -s Tests -v` and `git diff --check`. Run the relevant [engine and package checks](Docs/en/Verification.md) and report skipped tests. A benchmark needs counts, configuration, scene, hardware, warm-up, phase durations and raw sanitized results.
5. Update both READMEs, the affected EN/JA guides and [change log](CHANGELOG.md) as appropriate. Keep UI text concise in both languages. For layout changes include real sample screenshots in both themes and test at a narrow width.
6. Review staged files with `git diff --cached --stat`. Leave out engine files, generated binaries, private levels, dumps, user paths, secrets and raw session exports. Submit only code, text and art you may license under [MIT](LICENSE). State the origin of every new dependency.

A reviewer should be able to repeat the result without a proprietary project. Include how an existing user can revert your change and how older exports behave. See the [architecture and distribution notes](Docs/en/Design.md) before preparing a release.

## Prepare a source candidate

From a clean, reviewed checkout, run `python Tools/package_source.py ../release-test --version 0.1.0-rc.1`. Use an unused destination. This command reads only tracked blobs from the current commit and creates a standalone plugin ZIP, a full sample ZIP and SHA256SUMS.txt. It rejects unexpected file types, links and generated directories and reads back every member. It cannot check image contents or ownership. Review screenshots, video, logs, names and distribution rights separately. Extract both packages into fresh directories and build them with the documented toolchain before signing off. The command never publishes.

## 開発に参加する

日本語でも英語でも参加できます。変更はひとつの再現手順に絞り、`main` に対してレビューを依頼してください。非公開環境では管理者のレビュー手順に従ってください。不具合は WorldMemoLab でも試し、本来のプロジェクトとの違いを書きます。独自の入力処理やコントローラ、ストリーミング、原点移動など、再現に必要な条件だけを公開できる形で添えます。

1. [導入ガイド](Docs/ja/Install.md)に従い、作業ブランチとプロジェクトのコピーを用意します。別の保存キーか未使用のテスト ID を使い、他の書込み元を止めます。作業前後に `git status --short` を確認します。
2. 公開構造体や Blueprint 名との互換性を守ります。UE のバージョン差を扱う箇所を限定し、Editor がなくてもゲームをビルドできるようにします。基本機能はネットワーク、ログイン、有料サービスなしで使える状態を保ちます。
3. 成功例と失敗例を加えます。交換形式を変えるときはスキーマ、例、検証、移行方法、旧形式のテストデータを揃え、復旧・重複・不正入力・画像欠損を確認します。移動や入力では終了処理と拒否された場合も確認します。
4. `python -m unittest discover -s Tests -v` と `git diff --check` を実行します。[UE とパッケージの検証](Docs/ja/Verification.md)から関連項目を試し、未実施項目も報告します。性能改善では件数、構成、シーン、機材、準備時間、測定区間と匿名化した実測値を添えます。
5. 関連する日英 README、ガイド、[変更履歴](CHANGELOG.md)を更新します。UI の文言は両言語で簡潔にします。レイアウトを変更したら狭い画面でも試し、両テーマのサンプル実画面を添えます。
6. `git diff --cached --stat` で対象を再確認します。エンジン、バイナリ、非公開レベル、ダンプ、個人パス、秘密情報、実運用の出力は除外します。[MIT](LICENSE) で提供可能なものだけを含め、追加依存の出典を明記してください。

レビュー担当者が非公開プロジェクトを使わずに追試できるようにします。変更を戻す方法と古い出力への影響も添えます。リリース前に[設計と配布の注意](Docs/ja/Design.md)を確認してください。

## ソース配布候補を作成する

確認済みで変更が残っていない作業ツリーから `python Tools/package_source.py ../release-test --version 0.1.0-rc.1` を実行します。出力先は未使用のフォルダにしてください。現在のコミットで管理された内容だけを読み、プラグイン単体 ZIP、サンプルを含む一式 ZIP、SHA256SUMS.txt を作ります。想定外の拡張子、リンク、生成物用フォルダを拒否し、全ファイルを読み戻して照合します。画像や動画の内容、ログ、名義、権利は別途確認します。両方を新しい場所に展開して記載どおりにビルドしてください。このコマンドによる公開処理はありません。
