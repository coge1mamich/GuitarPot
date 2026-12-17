# GuitarPot

DI 録音済みのギター信号に対して、ピックアップの共振・ボリュームポット・トーンポット・配線・トーンコンデンサー・ケーブルによる音の変化を、
回路レベルのモデルで後がけ再現するプラグイン（VST3 / AU / Standalone）です。

パッシブ回路の絶対伝達関数をフィルターとして適用するため、
ポットを絞った音や、配線・パーツ・ケーブルを替えた音を録音後に試せます。

## 使い方

- DI 録音したトラックの**チェーンの先頭**（アンプシミュより前）に挿してください。
- デフォルト設定（Volume 10 / Tone 10）でも、選択中ギターのピックアップ共振・ポット・ケーブルの負荷による自然な高域特性がかかります（全バイパス時にフラットになります）。
- A/B 比較、周波数特性グラフ、ファクトリープリセット、Undo / Redo・操作履歴を備えています。
- ボリュームとトーンのつまみは、**ダブルクリックでプルアップ（バイパス）** できます。プルアップ中はポット（およびトーン回路）が回路から完全に切り離されてピックアップへの負荷がなくなり、つまみの位置は保たれます。もう一度ダブルクリックで戻り、Cmd（Ctrl）+ クリックまたは Option（Alt）+ ダブルクリックで初期値に戻ります。DAW のオートメーションにも対応しています。

- **Circuit color**（歯車画面 → Settings → Global）で、コンデンサの種類やピックアップ、トーンの絞り、トレブルブリードに連動する軽い非線形の質感（Off / Subtle / Vintage）を加えられます。ゼロレイテンシで CPU 負荷は小さく、Off にすると完全に線形です。

## インストール（macOS）

[Releases](https://github.com/coge1mamich/GuitarPot/releases) から zip をダウンロードし、中身を次の場所へコピーします。

- AU: `~/Library/Audio/Plug-Ins/Components/GuitarPot.component`
- VST3: `~/Library/Audio/Plug-Ins/VST3/GuitarPot.vst3`

**このプラグインは Apple の署名・公証を受けていません。** ダウンロードしたままだと macOS にブロックされ、DAW で読み込めないことがあります。その場合は、ターミナルで次を実行してからコピーするか、コピー後に実行して DAW を再起動してください。

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/GuitarPot.component
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/GuitarPot.vst3
```

AU は DAW の再スキャンが必要な場合があります。macOS 11 以降（Apple Silicon / Intel）に対応しています。

## ビルド

[docs/BUILDING.md](docs/BUILDING.md) を参照してください。動作確認の手順は [docs/TESTING-CHECKLIST.md](docs/TESTING-CHECKLIST.md) にあります。

## ライセンス

Copyright (C) 2026 Kotaro Yoshie
GPLv3（[LICENSE](LICENSE)）。JUCE は GPL 版を使用しています。

## 免責

本プロジェクトは特定のギターメーカーとは無関係です。
