# Aquarium Espresso C3

![Aquarium Espresso C3](screenshot.jpg)

熱帯魚の水草水槽を眺めるアプリ `Aquarium_Espresso` の ESP32-C3 版です。
S3版は様々な方にお好みのデバイスに移殖して楽しんでいただけたようです。
C3版は、ESP32-C3 + ST7789 (320x240 横向き) で動作します。
S3版から個体数を半分に減らしたり画面効果を廃止するなど、かなり削った感はありますが、違和感なく動かせているのではないかと思います。

## 内容

- 背景は水槽写真7枚から起動ごとにランダムで1枚
- 魚は起動ごとにランダムで出現
- シークレットあり

## 魚の種類

グッピー

ネオンテトラ

シルバーハチェット

ミドリフグ

セイルフィンモーリー

プラティ

ストライプドパンチャックス

ノソブランキウス

ブラックテトラ

トランスルーセントグラスキャットフィッシュ

コリドラス

クラウンローチ

ヤマトヌマエビ

## シリアルコマンド(115200bps)

| コマンド | 内容 |
|-|-|
| `SET <1-5> <種類>` | 枠に入る魚を指定(例: `SET 1 GPY`)。次の起動から有効 |
| `SET ALL <種類1> … <種類5>` | 5枠をまとめて指定。`RND` で抽選に戻す |
| `SHOW` | 現在の指定を表示 |
| `RESET` / `CLEAR` | 指定をすべて抽選に戻す |
| `HELP` | 種類のコード一覧 |
| `REBOOT` | 再起動 |

指定は本体(NVS)に保存されます。

## 配線 (ESP32-C3)

|ST7789|ESP32-C3|
|-|-|
|SCLK|D4 (GPIO6)|
|MOSI|D5 (GPIO7)|
|DC|D2 (GPIO4)|
|CS|D3 (GPIO5)|
|RST|3V3 直結 (使うなら `PIN_TFT_RST` をそのGPIOに)|
|BLK|なし (このLCDはバックライト常時ON)|

ピンはビルドオプション(`-DPIN_TFT_SCLK=...` 等)で変更できます。
GPIO9(BOOTボタン)とGPIO18/19(USB)は避けてください。

## ビルド / 書き込み

Arduino IDE での設定:

- ボード: **ESP32-C3 Devkit**
- PartitionScheme: **Huge APP (3MB)**
- ライブラリ: **LovyanGFX**

XIAO ESP32-C3やSupermini系でも動作します。適宜ボードを合わせてください。

コマンドライン(arduino-cli)の場合:

```
arduino-cli compile -b "esp32:esp32:XIAO_ESP32C3:CDCOnBoot=default,PartitionScheme=huge_app" Aquarium_Espresso_C3
```

## ライセンス

本プロジェクトの著作権は、もちもちまん（X : @MochimochimanEX）にあります。

MITライセンスとしますので、自由に使ってくださって結構です。

同梱の画像は、GrokやGeminiを使用してAI生成したものです。
