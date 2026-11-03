# ビルド手順

## 必要なもの

- CMake 3.22 以上、Ninja、C++20 対応コンパイラ
- JUCE 8.0.4 と Catch2 は CMake の FetchContent が自動取得します（ネットワーク接続が必要）

### macOS

```sh
xcode-select --install   # Xcode Command Line Tools
brew install cmake ninja
```

### Linux（Ubuntu 24.04）

```sh
sudo apt-get install -y ninja-build libasound2-dev libx11-dev libxrandr-dev libxinerama-dev \
  libxcursor-dev libxcomposite-dev libfreetype6-dev libfontconfig1-dev xvfb
```

## ビルド

macOS（ユニバーサルバイナリ, macOS 11 以降）:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build
```

Linux:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

JUCE なしでコアだけビルドしてテストする場合:

```sh
cmake -S . -B build-core -G Ninja -DPOTLAB_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Debug
cmake --build build-core && ctest --test-dir build-core --output-on-failure
```

## テスト

```sh
ctest --test-dir build --output-on-failure -LE perf   # 通常のテスト（性能ベンチマークを除く）
ctest --test-dir build -L perf                        # 性能ベンチマーク（Release ビルドのみ、実時間計測のため CI では非ブロッキング）
```

## インストール（macOS）

成果物は `build/plugin/GuitarPot_artefacts/Release/` 以下に出力されます。

macOS ではビルド時に自動でプラグインが `~/Library/Audio/Plug-Ins/` へコピーされます（`COPY_PLUGIN_AFTER_BUILD`）。
以下の手動コピーは、自動コピーが行われなかった場合の予備手段です。

```sh
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
cp -R "build/plugin/GuitarPot_artefacts/Release/VST3/GuitarPot.vst3" ~/Library/Audio/Plug-Ins/VST3/
cp -R "build/plugin/GuitarPot_artefacts/Release/AU/GuitarPot.component" ~/Library/Audio/Plug-Ins/Components/
```

## 検証

```sh
killall -9 AudioComponentRegistrar || true
auval -v aufx GtPt Syko
```

pluginval（strictness 10）:

```sh
pluginval --strictness-level 10 --validate "build/plugin/GuitarPot_artefacts/Release/VST3/GuitarPot.vst3"
```

## Studio Pro での確認

インストール後、Studio Pro のプラグイン一覧を再スキャンしてください。AU が見つからない場合は
`killall -9 AudioComponentRegistrar` を実行してから再スキャンします。
未署名のため、初回は Gatekeeper の警告が出ることがあります。
