# Nazoteki-wine

**English** | [日本語](README.ja.md) | [简体中文](README.zh-CN.md)

Why does the same Windows program behave differently on Windows and on Wine / Proton?

This repo reproduces that gap with a **self-contained mini demo** and shows a
reproducible fix. It contains no game files and no third-party patches.

## The problem in one sentence

> Wine's loader prefers its **builtin** DLL for known system DLL names, while
> Windows searches the **exe's own directory** first. A proxy DLL that works on
> Windows is silently ignored under Wine.

## Layout

```
src/hello.c            # 32-bit EXE that calls into version.dll
src/proxy_version.c    # fake version.dll: forwards every export + logs
tools/pe_imports.py    # list / rename PE import DLL names (pure stdlib)
Makefile
```

## Build

MinGW-w64 (32-bit) is required:

```bash
# macOS
brew install mingw-w64
# Debian / Ubuntu
sudo apt install mingw-w64
# Windows: use MSYS2 and set CC=gcc
```

```bash
make          # -> build/hello.exe, build/version.dll
```

## Run it manually

The demo writes to **stdout** and to **demo.log** in the working directory.
Wine/Proton started from a terminal can drop guest stdout, so read `demo.log`
if the console stays empty.

> **You must point the commands at your own Wine binary.**
> The paths below are examples; adjust `WINE`, `STEAM_COMPAT_*` or
> `CX_ROOT` / `CX_BOTTLE` to match your installation.

### Windows (reference behaviour)

Copy `build/hello.exe` and `build/version.dll` into one folder and run the exe
from there. No extra environment needed.

### macOS with CrossOver

```bash
export CX_ROOT="/Applications/CrossOver.app/Contents/SharedSupport/CrossOver"  # EDIT
export CX_BOTTLE=win10                                                        # EDIT
export WINE="$CX_ROOT/bin/wine"
```

Note: use `bin/wine`, not the wrapper inside `CrossOver-Hosted Application/`
(that one requires a bottle named `default`).

### Linux with Proton or Wine

```bash
# plain wine
export WINE=wine                       # EDIT

# or a Proton build
export WINE="$HOME/.local/share/Steam/compatibilitytools.d/GE-Proton10-17/proton"  # EDIT
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$HOME/.local/share/Steam"
export STEAM_COMPAT_DATA_PATH="$HOME/.local/share/Steam/steamapps/compatdata/<appid>"  # EDIT
export WINEDEBUG=-all
```

For Proton, run the exe with `run`:

```bash
"$WINE" run hello.exe
```

For plain wine, run it directly:

```bash
"$WINE" hello.exe
```

## Scenario A: proxy next to the exe, not fixed

```bash
mkdir -p /tmp/nzdemo && cd /tmp/nzdemo
cp <repo>/build/hello.exe .
cp <repo>/build/version.dll .
rm -f demo.log
"$WINE" run hello.exe        # drop "run" for plain wine
cat demo.log
```

Expected on **Windows**:

```
[proxy] === DLL_PROCESS_ATTACH: proxy loaded ===
[app] calling into version.dll...
[proxy] GetFileVersionInfoSizeW
[app] GetFileVersionInfoSizeW -> 1724
[proxy] GetFileVersionInfoW
[app] loaded version block (1724 bytes)
[app] done
```

Expected on **Wine / CrossOver**:

```
[app] calling into version.dll...
[app] GetFileVersionInfoSizeW -> 1724
[app] loaded version block (1724 bytes)
[app] done
```

No `[proxy]` lines: Wine loaded its builtin `version.dll` and ignored ours.

## Scenario B: import renamed

```bash
python3 <repo>/tools/pe_imports.py rename hello.exe VERSION.dll VERHOOK.dll
mv version.dll VERHOOK.dll
rm -f demo.log
"$WINE" run hello.exe        # drop "run" for plain wine
cat demo.log
```

Now the proxy is loaded on every platform:

```
[proxy] === DLL_PROCESS_ATTACH: proxy loaded ===
[app] calling into version.dll...
[proxy] GetFileVersionInfoSizeW
[app] GetFileVersionInfoSizeW -> 1724
[proxy] GetFileVersionInfoW
[app] loaded version block (1724 bytes)
[app] done
```

## Verified

| platform | scenario A | scenario B |
|---|---|---|
| **Windows 11 (native)** | `[proxy]` lines appear | `[proxy]` lines appear |
| macOS + CrossOver 26 | no `[proxy]` lines | `[proxy]` lines appear |
| SteamOS 3.9.5 + GE-Proton10-17 | no `[proxy]` lines | `[proxy]` lines appear |

All three run the exact same `hello.exe` / `version.dll`, built once on macOS
with `i686-w64-mingw32-gcc`. The only difference is the loader.

## How the fix works

Only the **DLL name string** inside the PE import table is changed, in place
and at the same length, so no RVA or offset shifts:

```
"VERSION.dll"  ->  "VERHOOK.dll"     (11 bytes -> 11 bytes)
```

The imported **function names are unchanged**, so every call site still works;
the loader simply resolves them against our proxy. Because `VERHOOK.dll` is not
a known system DLL name, Wine falls back to the normal search order and finds
it next to the exe.

## Advanced: undocumented exports

The real Windows `version.dll` exports `GetFileVersionInfoByHandle`, Wine does
not. A proxy that depends on it must **degrade gracefully** (return FALSE)
instead of calling `ExitProcess`. The demo proxy implements exactly that.

## Legal

For Wine compatibility research and teaching only. Use it only with software
you are legally allowed to modify.

## License

CC0 1.0 Universal (public domain dedication). See [LICENSE](LICENSE).
