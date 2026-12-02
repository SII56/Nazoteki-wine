# Nazoteki-wine

[English](README.md) | **日本語** | [简体中文](README.zh-CN.md)

同じ Windows プログラムが、Windows では動くのに Wine / Proton では挙動が違う——
その理由を**完全に自前の mini demo**で再現し、再現可能な修正方法を示します。
ゲームのファイルや第三者のパッチは一切含みません。

## 問題を一行で

> Wine のローダーは既知のシステム DLL 名に対して **builtin** を優先します。
> 一方 Windows は **exe と同じディレクトリ**を先に検索します。
> そのため Windows で有効なプロキシ DLL が、Wine では黙って無視されます。

## 構成

```
src/hello.c            # version.dll を呼ぶ 32bit exe
src/proxy_version.c    # 偽の version.dll（全エクスポートを転送 + ログ出力）
tools/pe_imports.py    # PE インポート名の一覧・改名（標準ライブラリのみ）
Makefile
```

## ビルド

MinGW-w64（32bit）が必要です：

```bash
# macOS
brew install mingw-w64
# Debian / Ubuntu
sudo apt install mingw-w64
# Windows: MSYS2 を使い、CC=gcc に変更
```

```bash
make          # -> build/hello.exe, build/version.dll
```

## 手動で実行

demo は **stdout** と、作業ディレクトリの **demo.log** の両方に出力します。
ターミナルから起動した Wine/Proton はゲストの stdout を落とすことがあるので、
コンソールが空の場合は `demo.log` を見てください。

> **以下のコマンドは、ご自身の Wine のパスに書き換えてください。**
> `WINE`、`STEAM_COMPAT_*`、`CX_ROOT` / `CX_BOTTLE` はあくまで例です。

### Windows（リファレンス動作）

`build/hello.exe` と `build/version.dll` を同じフォルダに置き、exe を実行するだけです。
環境変数は不要です。

### macOS + CrossOver

```bash
export CX_ROOT="/Applications/CrossOver.app/Contents/SharedSupport/CrossOver"  # 適宜変更
export CX_BOTTLE=win10                                                        # 適宜変更
export WINE="$CX_ROOT/bin/wine"
```

注意：`CrossOver-Hosted Application/` 内のラッパーではなく `bin/wine` を使ってください
（ラッパーは `default` という名前の bottle を要求します）。

### Linux + Proton / Wine

```bash
# 素の wine
export WINE=wine                       # 適宜変更

# または Proton
export WINE="$HOME/.local/share/Steam/compatibilitytools.d/GE-Proton10-17/proton"  # 適宜変更
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$HOME/.local/share/Steam"
export STEAM_COMPAT_DATA_PATH="$HOME/.local/share/Steam/steamapps/compatdata/<appid>"  # 適宜変更
export WINEDEBUG=-all
```

Proton の場合は `run` を付けます：

```bash
"$WINE" run hello.exe
```

素の wine なら直接実行：

```bash
"$WINE" hello.exe
```

## シナリオ A：プロキシを exe の隣に置く（未修正）

```bash
mkdir -p /tmp/nzdemo && cd /tmp/nzdemo
cp <repo>/build/hello.exe .
cp <repo>/build/version.dll .
rm -f demo.log
"$WINE" run hello.exe        # 素の wine なら run を外す
cat demo.log
```

**Windows** での期待値：

```
[proxy] === DLL_PROCESS_ATTACH: proxy loaded ===
[app] calling into version.dll...
[proxy] GetFileVersionInfoSizeW
[app] GetFileVersionInfoSizeW -> 1724
[proxy] GetFileVersionInfoW
[app] loaded version block (1724 bytes)
[app] done
```

**Wine / CrossOver** での期待値：

```
[app] calling into version.dll...
[app] GetFileVersionInfoSizeW -> 1724
[app] loaded version block (1724 bytes)
[app] done
```

`[proxy]` 行がありません。Wine が内蔵の `version.dll` を使い、こちらのファイルを無視したためです。

## シナリオ B：インポート名を変更

```bash
python3 <repo>/tools/pe_imports.py rename hello.exe VERSION.dll VERHOOK.dll
mv version.dll VERHOOK.dll
rm -f demo.log
"$WINE" run hello.exe        # 素の wine なら run を外す
cat demo.log
```

これで全プラットフォームでプロキシが読み込まれます：

```
[proxy] === DLL_PROCESS_ATTACH: proxy loaded ===
[app] calling into version.dll...
[proxy] GetFileVersionInfoSizeW
[app] GetFileVersionInfoSizeW -> 1724
[proxy] GetFileVersionInfoW
[app] loaded version block (1724 bytes)
[app] done
```

## 検証済み環境

| プラットフォーム | シナリオ A | シナリオ B |
|---|---|---|
| **Windows 11（ネイティブ）** | `[proxy]` 行あり | `[proxy]` 行あり |
| macOS + CrossOver 26 | `[proxy]` 行なし | `[proxy]` 行あり |
| SteamOS 3.9.5 + GE-Proton10-17 | `[proxy]` 行なし | `[proxy]` 行あり |

3 プラットフォームすべて、macOS 上で `i686-w64-mingw32-gcc` で一度ビルドした
同一のバイナリを使用しています。違いはローダーだけです。

## 修正の仕組み

PE インポートテーブル内の **DLL 名の文字列だけ**を、同じ長さのまま書き換えます。
RVA やオフセットのずれは発生しません：

```
"VERSION.dll"  ->  "VERHOOK.dll"     (11 バイト -> 11 バイト)
```

インポートされる**関数名は変わらない**ため、すべての呼び出しはそのまま動作し、
解決先の DLL だけが変わります。`VERHOOK.dll` は既知のシステム DLL 名ではないので、
Wine は通常の検索順序に従い、exe の隣から読み込みます。

## 応用：undocumented エクスポート

本物の Windows の `version.dll` は `GetFileVersionInfoByHandle` をエクスポートしていますが、
Wine にはありません。これに依存するプロキシは `ExitProcess` ではなく、
**安全に失敗する**（FALSE を返す）必要があります。demo のプロキシはその実装例です。

## 免責事項

Wine の互換性調査と教育目的のみ。法的に改変が許されるソフトウェアにのみ使用してください。

## ライセンス

CC0 1.0 Universal（パブリックドメイン献呈）。[LICENSE](LICENSE) を参照してください。
