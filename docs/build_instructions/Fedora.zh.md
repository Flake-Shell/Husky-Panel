# 在Fedora上构建HuskyPanel
> ⚠️ **严重警告**：Fedora 自带其构建的 Qt。混用不同版本的 Qt **会**导致 ABI 不匹配，可能损坏你的桌面会话，严重时甚至无法进入图形界面。**在安装任何依赖前，您应该手动执行一遍`sudo dnf upgrade --refresh`以升级所有软件包，您已经被警告过了。**

举个例子，一些Fedora Workstation，如FC43的出厂Qt版本是6.9, 你需要装devel包，从仓库上下载的版本往往是6.10+，但是DNF不会自动帮你更新剩下的旧Qt工具链，所以ABI不匹配了...

怎么解决呢？只需要手动执行一遍`sudo dnf upgrade --refresh`以升级所有软件包即可。

## 安装依赖
```bash
sudo dnf install qt6-qtbase qt6-qtdeclarative qt6-qtwayland layer-shell-qt libdbusmenu-lxqt kf6-kservice pulseaudio-libs gcc-c++ qt6-qtbase-devel qt6-qtbase-private-devel qt6-qtwayland-devel qt6-qtdeclarative-devel layer-shell-qt-devel libdbusmenu-lxqt-devel kf6-kservice-devel wayland-devel wayland-protocols-devel libxkbcommon-devel pulseaudio-libs-devel git libxcb-devel

## 构建 RPM 软件包（推荐）

如果您希望通过包管理器来管理安装，可以构建并安装 RPM 包。请确保终端**处于项目根目录**。

首先安装打包工具：
```bash
sudo dnf install rpmdevtools rpm-build
```

Fedora的仓库没有提供Bazel，请运行`sudo ./scripts/install_bazelisk.sh`安装Bazelisk。它会自动下载本项目所需的Bazel版本。

创建源码压缩包并构建 RPM：
```bash
rpmdev-setuptree
APP_VERSION=1.0.0
tar czf ~/rpmbuild/SOURCES/husky-panel-${APP_VERSION}.tar.gz \
    --exclude='.git' --exclude='./bazel-*' \
    --transform "s,^\./,husky-panel-${APP_VERSION}/," .
cp fedora/husky-panel.spec ~/rpmbuild/SPECS/
rpmbuild -ba ~/rpmbuild/SPECS/husky-panel.spec
```

安装构建好的软件包：
```bash
sudo dnf install ~/rpmbuild/RPMS/x86_64/husky-panel-*.rpm
```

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
