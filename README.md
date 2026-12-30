# 7-Zip on GitHub
7-Zip website: [7-zip.org](https://7-zip.org)

## 7-Zip 中文桌面版 · Windows / Linux

[Desktop](Desktop/) 是这个分支的独立桌面前端，使用本仓库编译的 `7zz`，不替换系统的 `7z`，不替换已有的默认打开方式。它不是 7-Zip 官方 Windows 文件管理器。原有 Windows、macOS 和命令行构建见 [DOC/readme.txt](DOC/readme.txt)。

**[下载最新桌面版](https://github.com/holylong/7zip/releases/latest)** · 用发布页的 `SHA256SUMS.txt` 核对下载文件。Windows 可用 PowerShell 的 `Get-FileHash 文件名 -Algorithm SHA256`。

![7-Zip 中文桌面版 26.06 的 Windows 压缩界面，左侧为文件拖放区，右侧可设置压缩格式、级别、保存位置和密码](DOC/desktop-windows.png)

### Windows 10 / 11 x64

- **安装版**：退出正在运行的桌面版，运行 `7zip-desktop-26.06-r2-windows-x64-setup.exe`，可以直接覆盖旧版。仅安装到当前用户的 `%LOCALAPPDATA%\Programs\7zip-desktop`，创建开始菜单快捷方式。可分别勾选「资源管理器右键菜单」和「压缩包图标和打开方式」。在「设置 → 应用」中卸载。
- **右键菜单**：在资源管理器中选中一个本地压缩包。Windows 11 请点「显示更多选项」或按 **Shift+F10**（本版注册的是经典菜单，不在新版首层）。可直接点 **7-Zip：解压到同名文件夹**，或在 **7-Zip 桌面版** 子菜单中选择解压、测试、压缩。普通文件和目录提供压缩操作。菜单不要求 7-Zip 是默认程序。批量操作请将多个项目一起拖入窗口。
- **文件图标**：安装版为 7z、ZIP、RAR 等格式注册图标和「打开方式」，只自动关联没有默认程序的格式。已有默认程序时，点击安装完成页的「打开 Windows 默认应用设置」，按扩展名（如 `.zip`）选择「7-Zip 桌面版」，也可右键 →「打开方式」→「选择其他应用」→「始终」。双击将打开解压页，不会立即解压。如果资源管理器仍显示旧图标或菜单，请重新打开窗口，必要时注销后重新登录。
- **便携版**：将 `7zip-desktop-26.06-windows-x64-portable.zip` 完整解压到新文件夹，运行 `7zip-desktop.exe`。不要单独移动 EXE；无需另装 Qt，不注册图标、文件关联或右键菜单。
- 二进制文件未做代码签名。请从本仓库发布页下载并核对校验值。`Qt-6.8.3-sources.zip` 是依赖源码，运行时无需下载。

### Ubuntu 24.04 amd64 / Nautilus 4

在项目根目录执行 `sudo apt install ./dist/7zip-desktop_26.06-1_amd64.deb`，或用系统软件安装器打开相应架构的 `.deb`。从应用菜单搜索 **7-Zip 桌面版**。如果已在运行「文件」，请在复制、移动等操作结束后执行 `nautilus -q` 并重新打开文件管理器，或注销后重新登录。卸载：`sudo apt remove 7zip-desktop`，随后重启文件管理器。

- 右键单选或多选本地文件、目录 → **7-Zip** → **添加到压缩包…** 或 **快速压缩为 7z**。全选常见压缩包时还可直接解压到各自的同名文件夹、选择位置或测试完整性。其他文件管理器可用「打开方式」或拖放。

### 桌面版通用操作

- 拖入文件和目录建立列表。空的压缩页收到常见压缩包时自动进入解压页，可手动切换。`Ctrl+O` 添加文件，`Delete` 从列表移除，`Ctrl+1/2/3` 切换操作，`Ctrl+Enter` 开始任务。
- 压缩默认保存到首个输入旁；同名结果会加 ` (2)`、` (3)` 等后缀。多选压缩时，同名输入请先重命名。解压时每个压缩包单独建目录；遇到错误或取消时保留之前已完成的目录，清理当前临时结果。测试不解压到磁盘。`.tar.gz` 等嵌套格式一次处理一层。
- 7z 支持中文密码并加密文件名；ZIP 使用 AES-256，创建时仅接受最多 99 个可打印 ASCII 字符；TAR 仅打包。密码经标准输入交给引擎，不进入命令行和任务记录。任务记录仅存于当前窗口，保留最近 20 个完成项。所有操作都在本机执行。

### 从源码构建 Windows 包

使用 Qt 6.8.3 桌面版 `mingw_64`（含 Qt Base、SVG、中文翻译）、配套的 MinGW 13.1 x64、CMake、Ninja、Python 3.10+ 和 NSIS 3.09+。将 MinGW、Qt 和 NSIS 的可执行目录放在 `PATH` 前面。在仓库根目录的 PowerShell 中运行：

```powershell
cmake -S Desktop -B build/win -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build/win --parallel 4
ctest --test-dir build/win --output-on-failure
python Desktop/windows/package.py
```

可直接运行 `build/win/bin/7zip-desktop.exe`。打包脚本从 Qt 官方归档下载并校验三个模块的源码（缓存在 `build/win/notices/`），将许可声明、运行库与程序一起打包，写入 `dist/`。发布时请同时提供对应的项目源码、Qt 源码和校验文件。Windows 与 Ubuntu 构建任务见 [desktop.yml](.github/workflows/desktop.yml)。

### 从源码构建 `.deb`

```sh
sudo apt install build-essential cmake pkg-config dpkg-dev desktop-file-utils \
  qt6-base-dev libqt6svg6 qt6-qpa-plugins qt6-translations-l10n fonts-noto-cjk \
  libglib2.0-dev libnautilus-extension-dev
sh Desktop/package.sh
```

脚本不需要 root。它会编译 `CPP/7zip/Bundles/Alone2`、Qt 6 界面及 Nautilus 扩展，运行 Qt 和菜单测试，再将安装包、SHA-256 校验文件与界面截图写入 `dist/`。版本取自 `C/7zVersion.h`，依赖按构建机生成。对外分发时请同时提供对应版本的源码与许可证，遵守 [LGPL、BSD 及 unRAR 限制](DOC/License.txt)。

不安装也可以运行 `./build/bin/7zip-desktop`。仅试用 GUI、无需 Nautilus 开发包时：

```sh
cmake -S Desktop -B build/gui -DWITH_NAUTILUS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/gui --parallel 4
ctest --test-dir build/gui --output-on-failure
./build/gui/bin/7zip-desktop
```

命令行入口：`7zip-desktop [--compress | --extract | --test] [--quick] -- 路径…`。`--quick` 直接开始任务，仍显示进度和结果。若不指定操作，将根据文件名选择压缩或解压。
