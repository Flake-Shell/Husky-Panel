# Building Instruction: Fedora
> ⚠️ **WARNING**: Fedora ships its own Qt build. Mixing Qt versions **will** cause ABI mismatches, which can corrupt your desktop session and potentially make your system unbootable into a graphical environment. Before installing dependency you will have run `sudo dnf upgrade --refresh` manually. YOU HAVE BEEN WARNED.

For example, some Fedora Workstation, e.g. FC43 ships with Qt 6.9, your devel package downloaded from the repo will be 6.10+, this will cause a ABI mismatch and DNF will NOT upgrade the rest of the Qt toolchain for you...

How to resolve it? Simply upgrade your system's softwares with `sudo dnf upgrade --refresh`.

## Install Dependencies
```bash
sudo dnf install qt6-qtbase qt6-qtdeclarative qt6-qtwayland layer-shell-qt libdbusmenu-lxqt kf6-kservice pulseaudio-libs gcc-c++ qt6-qtbase-devel qt6-qtbase-private-devel qt6-qtwayland-devel qt6-qtdeclarative-devel layer-shell-qt-devel libdbusmenu-lxqt-devel kf6-kservice-devel wayland-devel wayland-protocols-devel libxkbcommon-devel pulseaudio-libs-devel git libxcb-devel
```

Fedora does not package Bazel. Run `sudo ./scripts/install_bazelisk.sh` to install Bazelisk. It downloads the Bazel version needed by this project automatically.

## Build as RPM Package (Recommended)
If you prefer a proper system-managed installation, you can build and install an RPM package. Make sure you are **on the project root**.

First, install following packaging tools:
```bash
sudo dnf install rpmdevtools rpm-build
```

Then create the source tarball and build the RPM:
```bash
rpmdev-setuptree
APP_VERSION=1.0.0
tar czf ~/rpmbuild/SOURCES/husky-panel-${APP_VERSION}.tar.gz \
    --exclude='.git' --exclude='./bazel-*' \
    --transform "s,^\./,husky-panel-${APP_VERSION}/," .
cp fedora/husky-panel.spec ~/rpmbuild/SPECS/
rpmbuild -ba ~/rpmbuild/SPECS/husky-panel.spec
```

Then install the built package:
```bash
sudo dnf install ~/rpmbuild/RPMS/x86_64/husky-panel-*.rpm
```

## Build & Installation (Skipping Building The RPM Package)
### Build the Bar Itself

Make sure you are **on the project root**, then execute:
```bash
bazel build -c opt //:husky-panel
```

The result is `bazel-bin/src/husky-panel`. Bazel needs network access to download a few build rules on the first build.

The process could last for minutes...

### (Optional) Install to System

```bash
bazel run -c opt //:install -- --sudo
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
* Run the tests: `bazel test //...`
* Debug build: `bazel build -c dbg //:husky-panel`
* Generate `compile_commands.json` for clangd & co.: `./scripts/gen_compile_commands.py`

## Side Notes
> ⚠️ **Note**: This panel is NOT compatible with Mutter, hence there is no way to run this panel on GNOME. (On X11 session it may, but we do not officially support GNOME).

Some third-party libraries (abseil, gtest, material-color-utilities, qwindowkit) are always vendored and do NOT need to be installed separately.
