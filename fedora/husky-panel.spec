%global app_name    husky-panel
%global app_version 1.0.5

# Bazel compiles in a sandbox, so rpmbuild cannot collect the sources for the
# debugsource package and would fail on it being empty.
%undefine _debugsource_packages

Name:           %{app_name}
Version:        %{app_version}
Release:        3%{?dist}
Summary:        A monolithic bar for Linux desktop
License:        GPL-3.0-only
URL:            https://github.com/Flake-Shell/Husky-Panel

Source0:        %{app_name}-%{app_version}.tar.gz

BuildRequires:  gcc-c++
BuildRequires:  pkgconfig(wayland-client)
BuildRequires:  pkgconfig(wayland-protocols)
BuildRequires:  pkgconfig(xkbcommon)
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtbase-private-devel
BuildRequires:  qt6-qtwayland-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  layer-shell-qt-devel
BuildRequires:  libdbusmenu-lxqt-devel
BuildRequires:  kf6-kservice-devel
BuildRequires:  pkgconfig(libpulse)
BuildRequires:  pkgconfig(gio-2.0)
BuildRequires:  pkgconfig(xcb)
# Bazel is needed as well, but not packaged by Fedora. Install Bazelisk with
# scripts/install_bazelisk.sh.

Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Requires:       qt6-qtwayland
Requires:       layer-shell-qt
Requires:       libdbusmenu-lxqt
Requires:       kf6-kservice
Requires:       pulseaudio-libs
Requires:       glib2

%description
HuskyPanel is a shell bar panel for Linux Wayland sessions, built with Qt 6 and
QWidget to deliver a Material Design 3 styled UI. Currently targeting KDE
Plasma 6 / KWin.

%prep
%autosetup -n %{app_name}-%{app_version}

%build
%set_build_flags
./scripts/package_build.sh

%install
./scripts/install.sh --destdir %{buildroot} --prefix %{_prefix}

%files
%license COPYING
%doc README.md CHANGELOG
%{_bindir}/husky-panel
%{_datadir}/kwin/scripts/marcus-app-bridge/

%changelog
* Sun Dec 20 2026 CharOfString <root@charofstring.cc> - 1.0.5-3
- Build FreeBSD packages against the Qt versions in quarterly and latest.

* Sun Dec 20 2026 CharOfString <root@charofstring.cc> - 1.0.5-2
- Add FreeBSD 15 amd64 packaging and CI.

* Wed Dec 16 2026 CharOfString <root@charofstring.cc> - 1.0.5-1
- Follow the seed color and scheme variant of flake-personalization-manager over D-Bus.
- Refresh the panel colors smoothly when the seed color or variant changes.
- Keep the system highlight color as the fallback when flake-personalization-manager is not available.

* Sat Dec 12 2026 CharOfString <root@charofstring.cc> - 1.0.4-1
- Fixed the issue of freezing when BlueZ does not exist.
- Hide battery icon if battery is not available.
- Enhanced status bar UI.
- Added D-Bus for accent color changing.

* Sat Dec 12 2026 CharOfString <root@charofstring.cc> - 1.0.3-2
- Auto creates release.

* Sat Dec 12 2026 CharOfString <root@charofstring.cc> - 1.0.3-1
- Migrated build system to Bazel.
- Added support for Ubuntu 26.04.

* Tue Apr 21 2026 MarcusPy827 - 1.0.1-1
- Fixed the issue that caused crash by module `Chameleon` is NOT found on some GXDE installations.
- Added *Post Installation Manual for Running Husky Panel on GXDE*
- Fixed keyboard focus issue on XOrg sessions.
- Fixed the alignment issue of the day of the week and date on calendar.
- Fixed the menu height overflow problem.

* Fri Apr 17 2026 MarcusPy827 - 1.0.0-1
- Implemented a battery manager
- Added a "About System" page in the config panel
- Fixed minor mistake on network manager flyout
- Fixed focus/keyboard issue on XOrg session
- Fixed App Indicator issue on some XOrg sessions
- Implemented a network manager
- Implemented a bluetooth control panel
- Fixed main window translation missing issue
- Implemented a volume control panel
- Added an exit panel button
- Added Xorg session support
- Fixed the month format issue under EN_US translation in calendar
- Added a config panel with backend for reading/writing config
- Implemented tray icon fold feature
- Added missing translations to the session options
- Added more QML animations to the side menu bar
- Redo the ripple and clip effects of AppIndicator
- Added wlroots WM support for AppIndicator

* Wed Apr 1 2026 MarcusPy827 - 0.9.4-1
- Re-implemented all elements w/ QML.
- Made a brand new calendar flyout.
- Enhanced AppDrawer style.
- Added tons of animations to the status bar, application drawer, and calendar.

* Tue Mar 10 2026 MarcusPy827 - 0.9.3-1
- Initial RPM packaging
