# Nazoteki-wine

同一个 Windows 程序，为什么在 Windows 上正常，在 Wine / Proton 下行为不同？

这个仓库用一个**完全自造的 mini demo**复现这个差异，并给出可复现的修复方法。
不包含任何游戏文件或第三方补丁。

## 一句话问题

> Wine 的 loader 对已知系统 DLL 名字默认用 **builtin**，而 Windows 优先搜索
> **exe 所在目录**。所以在 Windows 上有效的代理 DLL，在 Wine 下会被静默忽略。

## 目录结构

```
src/hello.c            # 32 位 exe，调用 version.dll
src/proxy_version.c    # 假 version.dll：转发所有导出 + 打印日志
tools/pe_imports.py    # 查看/改名 PE 导入表（纯 stdlib）
Makefile
```

## 编译

需要 MinGW-w64（32 位）：

```bash
# macOS
brew install mingw-w64
# Debian / Ubuntu
sudo apt install mingw-w64
# Windows：用 MSYS2，并把 CC 改成 gcc
```

```bash
make          # -> build/hello.exe, build/version.dll
```

## 手动运行

demo 会同时输出到 **stdout** 和 **demo.log**（工作目录下）。
从终端启动的 Wine/Proton 可能丢 guest stdout，控制台空白时请看 `demo.log`。

> **需要把下面的命令改成你自己的 Wine 路径。**
> 示例里的 `WINE`、`STEAM_COMPAT_*`、`CX_ROOT` / `CX_BOTTLE` 都要按实际情况修改。

### Windows（参考行为）

把 `build/hello.exe` 和 `build/version.dll` 放进同一个文件夹，直接运行 exe。
不需要任何环境变量。

### macOS + CrossOver

```bash
export CX_ROOT="/Applications/CrossOver.app/Contents/SharedSupport/CrossOver"  # 按需修改
export CX_BOTTLE=win10                                                        # 按需修改
export WINE="$CX_ROOT/bin/wine"
```

注意：用 `bin/wine`，不要用 `CrossOver-Hosted Application/` 里的包装脚本
（那个要求存在名为 `default` 的 bottle）。

### Linux + Proton 或 Wine

```bash
# 原生 wine
export WINE=wine                       # 按需修改

# 或者 Proton
export WINE="$HOME/.local/share/Steam/compatibilitytools.d/GE-Proton10-17/proton"  # 按需修改
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$HOME/.local/share/Steam"
export STEAM_COMPAT_DATA_PATH="$HOME/.local/share/Steam/steamapps/compatdata/<appid>"  # 按需修改
export WINEDEBUG=-all
```

Proton 用 `run` 子命令：

```bash
"$WINE" run hello.exe
```

原生 wine 直接执行：

```bash
"$WINE" hello.exe
```

## 场景 A：代理放在 exe 旁边，未修复

```bash
mkdir -p /tmp/nzdemo && cd /tmp/nzdemo
cp <repo>/build/hello.exe .
cp <repo>/build/version.dll .
rm -f demo.log
"$WINE" run hello.exe        # 原生 wine 去掉 run
cat demo.log
```

**Windows** 上的预期输出：

```
[proxy] === DLL_PROCESS_ATTACH: proxy loaded ===
[app] calling into version.dll...
[proxy] GetFileVersionInfoSizeW
[app] GetFileVersionInfoSizeW -> 1724
[proxy] GetFileVersionInfoW
[app] loaded version block (1724 bytes)
[app] done
```

**Wine / CrossOver** 上的预期输出：

```
[app] calling into version.dll...
[app] GetFileVersionInfoSizeW -> 1724
[app] loaded version block (1724 bytes)
[app] done
```

没有 `[proxy]` 行，说明 Wine 用的是内置 `version.dll`，我们的文件被忽略了。

## 场景 B：改掉导入表名字

```bash
python3 <repo>/tools/pe_imports.py rename hello.exe VERSION.dll VERHOOK.dll
mv version.dll VERHOOK.dll
rm -f demo.log
"$WINE" run hello.exe        # 原生 wine 去掉 run
cat demo.log
```

这次三个平台都会加载代理：

```
[proxy] === DLL_PROCESS_ATTACH: proxy loaded ===
[app] calling into version.dll...
[proxy] GetFileVersionInfoSizeW
[app] GetFileVersionInfoSizeW -> 1724
[proxy] GetFileVersionInfoW
[app] loaded version block (1724 bytes)
[app] done
```

## 已验证平台

| 平台 | 场景 A | 场景 B |
|---|---|---|
| **Windows 11（原生）** | 出现 `[proxy]` 行 | 出现 `[proxy]` 行 |
| macOS + CrossOver 26 | 无 `[proxy]` 行 | 出现 `[proxy]` 行 |
| SteamOS 3.9.5 + GE-Proton10-17 | 无 `[proxy]` 行 | 出现 `[proxy]` 行 |

三个平台用的是同一份二进制（macOS 上 `i686-w64-mingw32-gcc` 编译一次），
唯一的差别是加载器。

## 修复原理

只改 PE 导入表里的 **DLL 名字字符串**，原地替换、长度不变，所以不会造成 RVA 或偏移移位：

```
"VERSION.dll"  ->  "VERHOOK.dll"     (11 字节 -> 11 字节)
```

导入的**函数名一个都没改**，所以所有调用点照常工作；改变的是这些调用被解析到哪个 DLL。
因为 `VERHOOK.dll` 不是已知系统 DLL 名字，Wine 会走普通搜索顺序，在 exe 旁边找到它。

## 进阶：undocumented 导出

真实 Windows 的 `version.dll` 导出了 `GetFileVersionInfoByHandle`，Wine 没有。
依赖它的代理必须**优雅降级**（返回 FALSE），而不是 `ExitProcess`。demo 里的代理就是这么写的。

## 免责声明

仅用于 Wine 兼容性研究与教学。请仅对自己合法拥有的软件使用这些方法。

## 许可证

CC0 1.0 Universal（公有领域贡献）。见 [LICENSE](LICENSE)。
