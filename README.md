# 鍵箱 (kagibako)

文字列とファイルを暗号化するツール。通信は行いません。

## 2つの版

| | 通常版 | flash(高速版) |
|---|---|---|
| 暗号 | バイト計算 + AES-256-GCM + XChaCha20-Poly1305 | AES-256-GCM |
| Argon2id | 512MiB・4回 | 64MiB・3回 |
| 文章の出力 | 16進数 | 16進数 |
| ファイルの出力 | 16進数テキスト(20MBまで) | バイナリ(500MBまで) |

flash は速い代わりに総当たりへの耐性が下がります。長いパスワードを使ってください。
2つの版のデータに互換性はありません。

## 使い方

`docs/` の `index.html` をブラウザで開きます。

### GitHub Pages で公開する

1. `main` ブランチを push する
2. リポジトリの Settings → Pages を開く
3. Source を「Deploy from a branch」、Branch を `main` と `/docs` にして Save

公開先: https://rimsky-yamatov.github.io/kagibako/

`src/` を変更したら `make html` を実行し、`docs/` もコミットしてください。

C版(libsodium と AES 対応CPUが必要):

    make
    ./kagibako e 入力 出力 [鍵ファイル]
    ./kagibako-flash d 入力 出力 [鍵ファイル]

## 注意

パスワードや鍵ファイルを失うと復元できません。第三者による監査は受けていません。
