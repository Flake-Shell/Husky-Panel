# 在基于Arch的发行版上构建HuskyPanel
## 安装依赖
```bash
sudo pacman -S qt6-base qt6-wayland qt6-declarative layer-shell-qt kservice libdbusmenu-lxqt libpulse bazel wayland wayland-protocols libxkbcommon git libxcb
```

## 构建软件包（推荐）

如果你希望通过包管理器来管理安装，请您使用 `makepkg`构建`.pkg.tar.zst` 包：

```bash
cd arch
makepkg -si
```

软件包会被`pacman`管理，可通过`sudo pacman -R husky-panel`干净卸载。

## 构建与安装（不通过软件包）
### 构建面板自身
请确保终端**处于项目根目录**，然后执行：
```bash
bazel build -c opt //:husky-panel
```

构建好的程序位于`bazel-bin/src/husky-panel`。首次构建时，Bazel需要联网下载少量构建规则。

此过程可能会持续数分钟...

### (可选) 安装到系统
```bash
bazel run -c opt //:install -- --sudo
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
* 运行测试：`bazel test //...`
* 调试构建：`bazel build -c dbg //:husky-panel`
* 为clangd等工具生成`compile_commands.json`：`./scripts/gen_compile_commands.py`

## 注释
> ⚠️ **注意**: 此面板与Mutter不兼容，也就是无法在GNOME上运行此面板（X11上也许可以，但我们并不支持GNOME，也不会维护与GNOME相关的问题）

一些第三方库，例如abseil, gtest, material-color-utilities, qwindowkit会默认集成，无需单独安装。
