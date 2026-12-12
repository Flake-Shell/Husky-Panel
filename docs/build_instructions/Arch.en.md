# Building Instruction: Arch
## Install Dependencies

**Runtime dependencies:**
```bash
sudo pacman -S qt6-base qt6-wayland qt6-declarative layer-shell-qt kservice libdbusmenu-lxqt libpulse bazel wayland wayland-protocols libxkbcommon git libxcb
```

## Build as Arch Package (Recommended)
If you prefer a proper system-managed installation, you can build and install a `.pkg.tar.zst` package using `makepkg`:

```bash
cd arch
makepkg -si
```

The package will be managed by `pacman`, so it can be removed cleanly with `sudo pacman -R husky-panel`.

## Build & Installation (Skipping Building The `.pkg.tar.zst` Package)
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
