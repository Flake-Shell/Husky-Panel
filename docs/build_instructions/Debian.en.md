# Building Instruction: Debian-Based Distros

> ⚠️ **Note**: For Debian, make sure that your Debian version is Trixie.

> ℹ️ **Note**: For GXDE users, we have tested on GXDE 25. Except some session options are missing on the default Desktop environment but the building shall be fine. You will have to use the command `QT_QPA_PLATFORMTHEME=QT_QUICK_CONTROLS_STYLE=Basic husky-panel` to launch the panel.

> ℹ️ **Note**: Seems that Debian does NOT ship the `libdbusmenu-lxqt` development packages. Luckily, we have already vendored it. Use the flag `--config=debian` while building.

## Install Dependencies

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

> ℹ️ **Note**: On Ubuntu 26.04 and Debian forky/sid (Qt ≥ 6.10), `qt6-wayland-dev-tools` no longer exists — `qtwaylandscanner` now ships in `qt6-base-dev-tools`. Drop `qt6-wayland-dev-tools` from the command above and install `qt6-base-dev-tools` instead.

Debian does not package Bazel. Run `sudo ./scripts/install_bazelisk.sh` to install Bazelisk. It downloads the Bazel version needed by this project automatically.

## Build & Installation
### Build the Bar Itself

Make sure you are **on the project root**, then execute:
```bash
bazel build -c opt --config=debian //:husky-panel
```

The result is `bazel-bin/src/husky-panel`. Bazel needs network access to download a few build rules on the first build.

The process could last for minutes...

### (Optional) Install to System

```bash
bazel run -c opt --config=debian //:install -- --sudo
```

It installs to `/usr/local` by default, use `--prefix <dir>` to change that. Do **NOT** use `sudo bazel`, the script only calls `sudo` for writing the files.

> **Note**: Currently HuskyPanel does NOT autostart itself after you login, you may want to add it to your desktop environment's autostart settings MANUALLY.

### (KWin Only) Install the Plugin
#### If You Have Installed the Bar With the Command Above
You may ignore this section. The plugin is installed along with the bar.

If you do **not** want the plugin, append `--no-kwin-plugin` while installing.

If the plugin does not work because it is the first time you install, simply restart your device.

#### If You Haven't Installed the Bar With the Command Above
You will need install the plugin manually. Please turn to the README in `plugins/kde/app-bridge`.

After installation, navigate to *KDE Settings*, search "*KWin*", and enable the script named "*Husky-Panel App Bridge*" in the *KWin Script* section. You may need to restart KWin or log out and back in.

For more details about the plugin, read the README in `plugins/kde/app-bridge`.

### Using the Vendored Libraries
`layer-shell-qt` and `libdbusmenu-lxqt` are provided by the system by default. If your distro does not ship them, or only an outdated version, link the vendored ones statically instead:
```bash
bazel build -c opt --config=vendored //:husky-panel
```

### Development
* Run the tests: `bazel test --config=debian //...`
* Debug build: `bazel build -c dbg --config=debian //:husky-panel`
* Generate `compile_commands.json` for clangd & co.: `./scripts/gen_compile_commands.py --config=debian`

## Side Notes
> ⚠️ **Note**: This panel is NOT compatible with Mutter, hence there is no way to run this panel on GNOME. (On X11 session it may, but we do not officially support GNOME).

Some third-party libraries (abseil, gtest, material-color-utilities, qwindowkit) are always vendored and do NOT need to be installed separately.
