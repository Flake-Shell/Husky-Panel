# 在基于Debian的发行版上构建HuskyPanel

> ⚠️ **注意**: 对于Debian，确保你正在使用基于Trixie的发行版。

> ℹ️ **注意**: 对于GXDE用户，我们使用了GXDE25测试了构建。一些会话选项在默认桌面上不可用，但是编译应该没问题。您需要使用`QT_QPA_PLATFORMTHEME=QT_QUICK_CONTROLS_STYLE=Basic husky-panel`指令来启动面板。

> ℹ️ **注意**: 似乎Debian仓库没有`libdbusmenu-lxqt`的devel包。幸运的是我们集成了这个库，在编译时启用`--config=debian` 这个flag即可。

## 安装依赖
```bash
sudo apt install build-essential \
    libwayland-dev wayland-protocols libwayland-bin libxkbcommon-dev pkg-config \
    qt6-base-dev qt6-base-private-dev \
    qt6-declarative-dev qt6-declarative-private-dev \
    qt6-wayland-dev qt6-wayland-private-dev qt6-wayland-dev-tools \
    libkf6service-dev \
    liblayershellqtinterface-dev \
    libglib2.0-dev libpulse-dev libxcb1-dev
```

> ℹ️ **注意**：在 Ubuntu 26.04 和 Debian forky/sid（Qt ≥ 6.10）上已没有 `qt6-wayland-dev-tools` 这个包，`qtwaylandscanner` 已并入 `qt6-base-dev-tools`。请从上面的命令中去掉 `qt6-wayland-dev-tools`，改装 `qt6-base-dev-tools`。

Debian的仓库没有提供Bazel，请运行`sudo ./scripts/install_bazelisk.sh`安装Bazelisk。它会自动下载本项目所需的Bazel版本。

## 构建与安装
### 构建面板自身
请确保终端**处于项目根目录**，然后执行：
```bash
bazel build -c opt --config=debian //:husky-panel
```

构建好的程序位于`bazel-bin/src/husky-panel`。首次构建时，Bazel需要联网下载少量构建规则。

此过程可能会持续数分钟...

### (可选) 安装到系统
```bash
bazel run -c opt --config=debian //:install -- --sudo
```
默认安装到`/usr/local`，可通过`--prefix <目录>`修改。请**不要**使用`sudo bazel`，脚本仅在写入文件时才会调用`sudo`。

> ⚠️ **注意**：当前HuskyPanel**不会**自动启动。要在登录时自动拉起HuskyPanel，请在您的桌面环境中手动为HuskyPanel配置自动启动。

#### (仅限KWin/Plasma) 安装KWin脚本
##### 如果你使用上述命令安装了面板
KWin app-bridge 脚本插件会随面板一起自动安装。

如果你**不需要**此插件，可以在安装时追加 `--no-kwin-plugin`。

##### 如果你没有使用上述命令安装面板
您需要手动安装插件，请参阅 `plugins/kde/app-bridge` 中的 README。

安装完成后，打开*KDE 设置*，搜索「*KWin*」，在*KWin 脚本*栏中启用名为「*Husky-Panel App Bridge*」的脚本。你可能需要重启 KWin 或重新登录。

有关此插件的更多信息，请参阅 `plugins/kde/app-bridge` 中的 README。

### 使用集成的第三方库
默认情况下，`layer-shell-qt`与`libdbusmenu-lxqt`由系统提供。如果系统没有提供，或者版本过旧，可以改为静态链接集成的版本：
```bash
bazel build -c opt --config=vendored //:husky-panel
```

### 开发
* 运行测试：`bazel test --config=debian //...`
* 调试构建：`bazel build -c dbg --config=debian //:husky-panel`
* 为clangd等工具生成`compile_commands.json`：`./scripts/gen_compile_commands.py --config=debian`

## 注释
> ⚠️ **注意**: 此面板与Mutter不兼容，也就是无法在GNOME上运行此面板（X11上也许可以，但我们并不支持GNOME，也不会维护与GNOME相关的问题）

一些第三方库，例如abseil, gtest, material-color-utilities, qwindowkit会默认集成，无需单独安装。
