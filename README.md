# Silent Storm シリーズ 日本語化プロジェクト

ターン制の戦術 RPG「Silent Storm」と続編「Silent Storm: Sentinels」を日本語で遊べるようにする、非公式のファンメイド日本語化プロジェクトです。
開発元・販売元とは関係ありません。

- サイト（作品の紹介・入れ方）: https://higesho.github.io/silentstorm-ja/
- ダウンロード: [リリース](https://github.com/higesho/silentstorm-ja/releases)

## 作品一覧

| 作品 | 状態 | ダウンロード |
|---|---|---|
| [Silent Storm](https://higesho.github.io/silentstorm-ja/silentstorm/)（サイレントストーム） | 公開中 | [SilentStorm_JP.zip](https://github.com/higesho/silentstorm-ja/releases/tag/silentstorm-v1.0) |
| [Silent Storm: Sentinels](https://higesho.github.io/silentstorm-ja/sentinels/)（サイレントストーム：センチネル） | 公開中 | [SilentStormSentinels_JP.zip](https://github.com/higesho/silentstorm-ja/releases/tag/sentinels-v1.0) |

入れ方と外し方は、サイトをご覧ください。
パッチは、ゲームのファイルを書き換えません。配布物には原作のプログラムやデータは入っていません。

## ソース

`src/dll/` は、両作共用の日本語化 DLL（`winmm.dll`）のソースです。Visual Studio 2022 の `build.bat` でビルドします。プログラムの中の位置は固定値で持たず、起動のたびにパターンで探します。

`src/tools/` は、データの読み取り、フォントの切り出し、訳文の変換に使った Python のスクリプトです。

訳文（`text.tsv`、`movies.tsv`）とフォントは入っていないので、ビルドしただけの DLL では日本語になりません。

## ご意見・誤訳の報告

誤訳や不自然な訳に気づいたら、Issues で教えてください。

## クレジット・権利

- Silent Storm・Silent Storm: Sentinels は Nival Interactive の作品です。ゲームの画像・文章の権利は原作の権利者にあります。
- 文字の表示には BIZ UDPゴシック、絵の中の文字には Noto Sans Mono CJK JP（どちらも SIL Open Font License 1.1）を使っています。
- DLL は MinHook（BSD 2-Clause License）を使っています。
