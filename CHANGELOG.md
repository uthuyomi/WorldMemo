# Changelog / 変更履歴

## 0.1.0-rc.1 · 2026-12-28

Candidate for validation. The plugin descriptor and sample report version 0.1.0. The release label identifies the candidate. The local database upgrades from internal version 1 to 2 with a map and position index for pins. The JSON format remains at version 1.

### Included

- A Runtime module for local spatial records. One shortcut captures the viewpoint and optional screenshot before typing. Pause, input restoration, themes, language, categories, keys and storage are configurable.
- A paged notebook in game and in the Editor. Filter, edit, undo, trash, restore, select, export and compare multiple images. Projected markers, a direction guide, perspective viewport focus and opt-in standalone revisits share the same records.
- SQLiteCore storage, optimistic revision checks and image fallback. UTF-8 version 1 JSON, Markdown, CSV, ZIP, a [schema](Schema/worldmemo-v1.schema.json), offline intake, migration and recovery utilities. Optional GitHub Issues via an external interactive tool.
- A [read-only Win64 installation check](Tools/check_install.py) for source layout, project enablement, Editor manifests and matching DLLs. Diagnostic codes are available in JSON.
- A source-only test courtyard, C++ and Blueprint checks, rendered workflows, measurement harness, bilingual guides and [instructions for agents](AGENTS.md).

### Fixes during validation

- Protect Japanese IME composition from premature shortcuts in body and filter fields.
- Drain background jobs before engine teardown. Give a pending save a text-only fallback when image encoding cannot finish before the last tick. A packaged regression checks the process exit status and reads the final commit independently.

### Before upgrading or sharing

Close writers and copy the whole project-specific store. Keep original field notes, images, timestamps and the migration offset. A duplicate ID is skipped. Inspect the newer record before importing from another branch. Interrupted writes with a nonempty journal require [offline recovery into a new directory](Docs/en/Data.md). Read the [tested matrix and limitations](Docs/en/Verification.md) and [distribution notes](Docs/en/Design.md). Cross-team sync, automatic posting and world-state restoration are outside this release.

### 日本語

動作確認用の候補版です。プラグイン記述子とサンプルは 0.1.0 を示し、リリース名で候補版を区別します。内部 DB 版1から版2へ更新し、表示地点に基づくマーカー用索引を追加します。JSON 形式は v1 のままです。

- Runtime モジュールで視点、対象、任意の画像を入力前に記録します。一時停止、入力復帰、配色、日英表示、カテゴリ、キー、保存先を調整できます。
- ゲームとエディターの一覧で検索、編集、直前の変更の復元、ごみ箱、選択出力、画像比較を行えます。マーカー、方向案内、透視ビューでの確認、許可制の現地再訪に同じ記録を使います。
- SQLiteCore で保存し、版の競合を検出します。画像を保存できない場合は本文だけで再試行します。UTF-8 の v1 JSON、Markdown、CSV、ZIP、[スキーマ](Schema/worldmemo-v1.schema.json)、受入検査、移行、復旧、任意の GitHub Issues 連携を用意しました。
- [Win64 の導入検査](Tools/check_install.py)でソース配置、有効化、Editor の BuildId と DLL を確認できます。診断コードは JSON で取得できます。
- ソースで生成する中庭、C++ と Blueprint のテスト、画面操作と計測用のサンプル、日英ガイド、[エージェント向け規約](AGENTS.md)を収録します。

検証中の修正として、本文と検索欄の日本語変換中にキー操作がメモの取消や保存に届かないようにしました。終了時には非同期処理を回収し、画像待ちの保存は本文を優先します。最終フレームで保存するパッケージ試験と終了後のファイル検査も追加しました。

更新前には書込みを止めて保存フォルダ全体を退避します。移行元の本文・画像・日時と使用した時差を残してください。同じ ID は無視されます。異なるブランチの内容は新旧を確認してから取り込んでください。中断後に空でないジャーナルがあれば[別の場所に復旧](Docs/ja/Data.md)します。[検証範囲と制限](Docs/ja/Verification.md)、[配布上の注意](Docs/ja/Design.md)も確認してください。チーム間同期、自動投稿、当時のワールド状態の復元は含みません。
