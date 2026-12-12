# FreeBSD (EXPERIMENTAL)

> ⚠️ The Bazel build has NOT been tested on FreeBSD yet.

- FreeBSD 14.0+
- KDE Plasma 6 桌面环境
- Qt 6.5+
- Wayland 会话（推荐）或 EWMH 兼容的 X11 窗口管理器

```sh
sudo pkg install \
    bash \
    bazel \
    pkgconf \
    wayland \
    wayland-protocols \
    libxkbcommon \
    libxcb \
    qt6-base \
    qt6-declarative \
    qt6-wayland \
    kf6-kservice \
    layer-shell-qt6 \
    libdbusmenu-lxqt
```

### (If use system lib)
```sh
git clone <repo-url>
cd husky-panel
bazel build -c opt //:husky-panel
```

### (If use vendored)
```sh
bazel build -c opt --config=vendored //:husky-panel
```

### Install

```sh
bazel run -c opt //:install -- --sudo
```
