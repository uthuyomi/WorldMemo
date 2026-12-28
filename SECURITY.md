# Security and privacy / セキュリティとプライバシー

## Reporting a problem

The current candidate on `main` is the triage target. Earlier snapshots have no separate maintenance branch. No response deadline is guaranteed.

- **Keep sensitive details private.** If the repository offers **Security → Report a vulnerability**, use [GitHub’s private reporting flow](https://docs.github.com/en/code-security/security-advisories/guidance-on-reporting-and-writing-information-about-vulnerabilities/privately-reporting-a-security-vulnerability). If unavailable, contact the maintainer through an existing private project channel. If neither is available, request a private contact with a neutral message and withhold all technical details. No security inbox is implied.
- Include plugin revision, OS, UE patch, build target, impact and the smallest synthetic reproduction. Avoid real project files, database dumps, credentials, private screenshots and diagnostic archives. Coordinate a fix and a regression check before disclosure.
- After suspected exposure, stop sharing, revoke affected credentials at their provider, and preserve a private copy of the affected data and timeline. For interrupted writes stop all writers and see [Recovery](Docs/en/Data.md).

## Boundaries

Notes and captures are ordinary local files. They are **not encrypted**. Store them on access-controlled local storage. Other processes with access to that directory can read or modify them. Trash, the previous revision, backups, detached images and exported copies can retain old data. Check the actual export before sharing. A hidden overlay cannot guarantee that a HUD or username was absent.

Treat received files as untrusted. Prefer the [offline inspection procedure](Docs/en/Data.md) with a fresh destination. Never open someone else’s live SQLite database in the plugin. Keep engine image codecs up to date. Text, markup, URLs, issue markers and asset paths are data. Do not execute them or pass them to unrestricted agents. Review CSV as text before using spreadsheet software.

The UE modules require no tokens. [The optional issue tool](Docs/en/GitHub.md) uses an existing local GitHub CLI login only after an explicit post request and interactive confirmation. Keep CLI credentials out of the project, exports and game distribution. Never add a network fallback for a local save. Revisit requires local standalone authority. Leave it disabled in ordinary builds.

## 問題を報告する

確認対象は `main` の現行候補版です。古いスナップショットの個別保守ブランチはありません。回答期限は保証していません。

- **機密情報は非公開で扱います。** リポジトリの Security に Report a vulnerability がある場合は [GitHub の非公開報告機能](https://docs.github.com/en/code-security/security-advisories/guidance-on-reporting-and-writing-information-about-vulnerabilities/privately-reporting-a-security-vulnerability)を使ってください。利用できない場合は既存の非公開連絡手段で管理者に連絡します。連絡手段がなければ、技術的な内容を書かずに非公開窓口の案内だけを求めてください。
- プラグインの版、OS、UE パッチ、ビルド種別、影響、架空の最小再現例を添えます。実プロジェクト、DB、認証情報、私用画像、診断一式は送りません。公開前に修正と再発防止の確認を調整します。
- 漏えいの疑いがあれば共有を止め、関係する認証情報を発行元で失効させ、経緯と影響範囲を非公開で保全します。書込み中断時は全書込み元を止め、[復旧手順](Docs/ja/Data.md)を参照します。

## 保存と連携の範囲

メモと撮影画像は**暗号化されない**ローカルファイルです。アクセスを制限した場所に保存します。権限のある他のプロセスからも読取りや変更ができます。ごみ箱、直前の版、バックアップ、添付を外した画像、出力済みのコピーには古い情報が残ります。画面表示を消しても HUD や名前が写る場合があります。共有前には現物を確認します。

受領したデータは新しい場所で[検査](Docs/ja/Data.md)します。他者の SQLite ファイルをそのままプラグインで開かず、画像コーデックも更新してください。本文・URL・マークアップ・Issue 識別子・アセットパスはデータとして扱い、実行したり権限制限のないエージェントに渡したりしません。CSV は表計算アプリを開く前にテキストで確認します。

UE モジュールには認証情報が不要です。[任意の Issue 連携](Docs/ja/GitHub.md)だけが、明示的な投稿指定と対話確認後にローカルの GitHub CLI ログインを使います。認証情報はプロジェクト、出力、配布ゲームの外に保ちます。保存失敗を理由に情報を外部送信しません。現地移動には権限のあるローカルのスタンドアロン環境が必要です。通常のビルドでは無効のままにします。
