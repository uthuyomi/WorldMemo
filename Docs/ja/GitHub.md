# GitHub Issues 連携（任意）

[English](../en/GitHub.md) · [データ管理](Data.md) · [セキュリティ](../../SECURITY.md)

Unreal 側のプラグインに GitHub の認証情報や HTTP クライアントはありません。アカウントなしで使えます。手動で報告するときは、一覧の **Markdown コピー** で下書きを作り、本文と送信先を確認してから貼り付けます。コピーした Markdown にはメタデータも含まれます。専用ツールでは送る項目を絞っています。

## 通信なしで下書きを確認する

1. メモを保存します。Markdown または notes.json から32文字の ID を確認し、「保存先をコピー」でデータベースを見つけます。同じ保存先を使うゲームとエディターを閉じ、[バックアップ](Data.md#復旧) を取ります。
2. 信頼できるローカルの保存先、Python 3.10 以降、リポジトリの Tools を使います。他人から渡された SQLite ファイルには実行しないでください。プレビューはデータベースを読み取り専用で開き、版を確認して、宛先、ラベル、タイトル案、本文の全体を表示します。プレビューには GitHub CLI も通信も不要です。
3. 本文、ビルド名、座標、アセットパス、画像のファイル名を確認します。ターミナルの履歴が他の人に見えることにも注意してください。担当者、追加のメタデータ、画像本体、ログは送信しません。自由入力した機密情報を自動で完全に検出する機能はありません。

## Issue を1件作る

実際に投稿するときだけ [GitHub CLI](https://cli.github.com/) が必要です。[ブラウザでの認証と資格情報ストア](https://cli.github.com/manual/gh_auth_login) を使って GitHub.com にログインします。安全な資格情報マネージャーが利用できることを確認し、平文保存は避けてください。トークンを WorldMemo、設定、コマンド引数、報告書、ゲームのビルド、コミットに入れないでください。ツールは子プロセスからトークンの上書き環境変数とデバッグログ設定を取り除き、認証応答を表示しません。宛先は GitHub.com に限定します。

最初のコマンドで下書きを確認します。複数のラベルは `--label` を繰り返します。投稿すると決めた場合だけ2番目を使います。再表示される送信内容を確認し、対話端末で確認文字列を正確に入力します。一致しないときはキャンセルします。AI エージェントが本人の代わりに確認を入力してはいけません。

```powershell
$db = Read-Host "Path to worldmemo.sqlite"
$id = Read-Host "32-character note id"
$repo = Read-Host "owner/repository"
python Tools/issue.py $db $id --repo $repo --label bug
# 内容を確認し、投稿する場合のみ
python Tools/issue.py $db $id --repo $repo --label bug --send
```

ツールは [gh api](https://cli.github.com/manual/gh_api) から [Issue 作成の公式 REST API](https://docs.github.com/en/rest/issues/issues#create-an-issue) を呼びます。ログイン中のアカウントが対象リポジトリを利用でき、必要な権限を持っていることを確認してください。権限によっては指定したラベルが反映されない場合があります。[REST の認証](https://docs.github.com/en/rest/authentication/authenticating-to-the-rest-api) も参照してください。成功時は URL と指定リポジトリの一致を確かめ、issueUrl に保存して版番号を進めます。一覧を更新してから編集を再開します。同じメモを再送しようとすると保存した URL を返します。

## 結果が不明なときと二重投稿の防止

送信前に worldmemo_issues テーブルへ ID を記録し、確認の後でもう一度版番号と試行状況を照合します。途中で内容が変わったら中止します。タイムアウト、異常終了、API エラーが起きた場合は結果を保留にし、自動再送はしません。応答だけ失われて Issue が作られている可能性があるためです。

- 宛先リポジトリの最近の Issue を開き、タイトルや内容と、**Markdown の編集画面** にある `<!-- worldmemo:<id> -->` を確認します。非表示のコメントは検索で見つからないことがあります。
- 作成済みなら、実際の URL を `$url` に設定し、`python Tools/issue.py $db $id --repo $repo --recover $url` でリンクを保存します。ツールは形式と宛先を確認します。Issue の内容が一致するかは本人が確認してください。
- 作成されていないことを確認できた場合に限り、同じ宛先と必要なラベルを指定して `--send --retry` を付けます。RETRY で始まる新しい確認が必要です。別の保存先、手作業での投稿、古いバックアップとは自動照合しません。
- キャンセル時は送信しません。CLI がない場合やオフライン、権限エラーでもゲームの基本機能は使えます。必要に応じて Markdown から手動で作成します。

## 画像の添付

Issue 作成 API の公開項目にローカルの画像ファイルを直接渡す欄はありません。ツールは画像参照の文字列だけを送ります。添付する場合は内容、公開範囲、容量、リポジトリの方針を確認して、[GitHub 公式の Web 編集画面](https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/attaching-files) でドラッグ、貼り付け、ファイル選択を使います。非公開の添付 API は使用しません。ローカルのファイル名だけでは他の人は画像を表示できません。
