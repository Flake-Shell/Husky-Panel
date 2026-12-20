"""Discovers system libraries and Qt host tools.

Generates the @system_deps repository. A dependency that cannot be found never
breaks the repository itself: it becomes a `missing_system_dep` target, which
only fails once something in the build graph really depends on it.
"""

# Headers below these are reachable without being declared as inputs, because
# the autoconfigured GCC/Clang toolchain lists them as built-in directories.
def _builtin_include_dirs(rctx):
    if rctx.os.name.startswith(("linux", "freebsd")):
        return ["/usr/include", "/usr/local/include"]
    return ["/usr/include"]

# Target name -> pkg-config package.
_PKG_CONFIG_LIBS = {
    "dbusmenu_lxqt": "dbusmenu-lxqt",
    "gio": "gio-2.0",
    "pulse": "libpulse",
    "qt_core": "Qt6Core",
    "qt_dbus": "Qt6DBus",
    "qt_gui": "Qt6Gui",
    "qt_quick": "Qt6Quick",
    "qt_quick_controls2": "Qt6QuickControls2",
    "qt_wayland_client": "Qt6WaylandClient",
    "qt_widgets": "Qt6Widgets",
    "wayland_client": "wayland-client",
    "xcb": "xcb",
    "xkbcommon": "xkbcommon",
}

# Target name -> (dependencies, modules whose private headers are exposed).
# The first module is mandatory; which of the others exist depends on the Qt
# version.
_QT_PRIVATE_LIBS = {
    "qt_core_private": ([":qt_core"], ["QtCore"]),
    "qt_gui_private": ([":qt_gui", ":qt_core_private"], ["QtGui"]),
    "qt_quick_private": ([":qt_quick", ":qt_gui_private"], [
        "QtQuick",
        "QtQml",
        "QtQmlMeta",
        "QtQmlModels",
        "QtQmlWorkerScript",
    ]),
    "qt_wayland_client_private": ([":qt_wayland_client", ":qt_gui_private"], [
        "QtWaylandClient",
        "QtWaylandGlobal",
    ]),
}

_QT_TOOLS = [
    "moc",
    "qdbusxml2cpp",
    "qtwaylandscanner",
    "rcc",
]

_WAYLAND_PROTOCOLS = {
    "xdg-activation-v1.xml": "staging/xdg-activation/xdg-activation-v1.xml",
    "xdg-shell.xml": "stable/xdg-shell/xdg-shell.xml",
}

def _missing(name, message):
    return "missing_system_dep(\n    name = {},\n    message = {},\n)\n".format(
        repr(name),
        repr(message),
    )

def _query(rctx, args):
    """Runs pkg-config. Returns its trimmed output, or None on failure."""
    pkg_config = rctx.getenv("PKG_CONFIG") or "pkg-config"
    if not pkg_config.startswith("/"):
        pkg_config = rctx.which(pkg_config)
    if not pkg_config:
        fail("pkg-config was not found. Please install it, or set PKG_CONFIG.")
    result = rctx.execute([pkg_config] + args)
    return result.stdout.strip() if result.return_code == 0 else None

def _library(rctx, name, includes, version, defines = [], linkopts = [], deps = []):
    builtin_dirs = _builtin_include_dirs(rctx)
    system_includes = []
    repo_includes = []
    for include in includes:
        if not rctx.path(include).exists:
            continue
        # FreeBSD's pkgconf treats LOCALBASE as a system path, but the built-in
        # Clang driver does not search there by default.
        if include == "/usr/local/include" and rctx.os.name.startswith("freebsd"):
            system_includes.append(include)
        elif include in builtin_dirs:
            continue
        elif any([include.startswith(d + "/") for d in builtin_dirs]):
            system_includes.append(include)
        else:
            # Bazel rejects other absolute paths, so bring them in as inputs.
            link = "include/{}/{}".format(name, len(repo_includes))
            rctx.symlink(include, link)
            repo_includes.append(link)

    # System headers are not tracked by Bazel. Having the version on the command
    # line makes sure that upgrading a library rebuilds whatever is using it.
    stamp = "HUSKY_SYSTEM_{}={}".format(name.upper(), version)

    return """\
system_cc_library(
    name = {name},
    hdrs = {hdrs},
    defines = {defines},
    linkopts = {linkopts},
    repo_includes = {repo_includes},
    system_includes = {system_includes},
    deps = {deps},
)
""".format(
        name = repr(name),
        hdrs = "glob([{}])".format(", ".join(
            [repr(d + "/**") for d in repo_includes],
        )) if repo_includes else "[]",
        defines = repr(defines + [stamp]),
        linkopts = repr(linkopts),
        repo_includes = repr(repo_includes),
        system_includes = repr(system_includes),
        deps = repr(deps),
    )

def _pkg_config_library(rctx, name, package):
    version = _query(rctx, ["--modversion", package])
    freebsd = rctx.os.name.startswith("freebsd")
    flags = _query(rctx, (["--keep-system-cflags"] if freebsd else []) + ["--cflags", package])
    libs = _query(rctx, (["--keep-system-libs"] if freebsd else []) + ["--libs", package])
    if version == None or flags == None or libs == None:
        return _missing(name, (
            "pkg-config cannot find '{}'. Please install its development " +
            "package, see docs/build_instructions."
        ).format(package))

    includes = []
    defines = []
    for flag in flags.split(" "):
        if flag.startswith("-I"):
            # mkspecs only holds qplatformdefs.h, an internal header of Qt.
            if "/mkspecs/" not in flag:
                includes.append(flag[2:])
        elif flag.startswith("-D"):
            defines.append(flag[2:])

    return _library(
        rctx,
        name,
        includes = includes,
        version = version,
        defines = defines,
        linkopts = [flag for flag in libs.split(" ") if flag],
    )

def _cmake_package_version(rctx, libdir, package):
    """Reads the version of a library that ships CMake files but no .pc file."""
    path = rctx.path("{0}/cmake/{1}/{1}ConfigVersion.cmake".format(libdir, package))
    if not path.exists:
        return None
    for line in rctx.read(path).split("\n"):
        if line.strip().startswith("set(PACKAGE_VERSION "):
            return line.split("PACKAGE_VERSION", 1)[1].strip(" \"')")
    return None

def _qt_private_library(rctx, name, deps, modules, includedir, version):
    includes = []
    for module in modules:
        private = "{}/{}/{}".format(includedir, module, version)
        if rctx.path(private).exists:
            includes += [
                "{}/{}".format(includedir, module),
                private,
                "{}/{}".format(private, module),
            ]
        elif module == modules[0]:
            return _missing(name, (
                "The private headers of {} {} were not found in {}. Please " +
                "install the matching private development package."
            ).format(module, version, private))
    return _library(rctx, name, includes, version, deps = deps)

def _qt_tools(rctx):
    dirs = [
        _query(rctx, ["--variable=" + variable, "Qt6Core"])
        for variable in ["libexecdir", "bindir"]
    ]
    for qmake in ["qmake6", "qmake-qt6"]:
        qmake = rctx.which(qmake)
        if qmake:
            for variable in ["QT_HOST_LIBEXECS", "QT_HOST_BINS"]:
                result = rctx.execute([qmake, "-query", variable])
                dirs.append(result.stdout.strip() if result.return_code == 0 else None)

    build = []
    for tool in _QT_TOOLS:
        for directory in dirs:
            path = rctx.path(directory + "/" + tool) if directory else None
            if path and path.exists:
                rctx.symlink(path, "tools/" + tool)
                build.append("exports_files([{}])\n".format(repr("tools/" + tool)))
                break
        if not build or repr("tools/" + tool) not in build[-1]:
            build.append(_missing("tools/" + tool, (
                "The Qt 6 tool '{}' was not found. Please install the Qt 6 " +
                "development tools."
            ).format(tool)))
    return build

def _wayland_tools(rctx):
    build = []

    scanner = _query(rctx, ["--variable=wayland_scanner", "wayland-scanner"])
    scanner = rctx.path(scanner) if scanner else rctx.which("wayland-scanner")
    if scanner and scanner.exists:
        rctx.symlink(scanner, "tools/wayland-scanner")
        build.append("exports_files([\"tools/wayland-scanner\"])\n")
    else:
        build.append(_missing("tools/wayland-scanner", "wayland-scanner was not found."))

    datadir = _query(rctx, ["--variable=pkgdatadir", "wayland-protocols"])
    for name, path in _WAYLAND_PROTOCOLS.items():
        name = "protocols/" + name
        if datadir and rctx.path(datadir + "/" + path).exists:
            rctx.symlink(datadir + "/" + path, name)
            build.append("exports_files([{}])\n".format(repr(name)))
        else:
            build.append(_missing(name, (
                "'{}' was not found. Please install wayland-protocols."
            ).format(path)))
    return build

def _cmake_package(rctx, libdirs, package):
    for libdir in libdirs:
        version = _cmake_package_version(rctx, libdir, package)
        if version:
            return libdir, version
    return libdirs[0], None

def _kde_libraries(rctx, libdirs, include_root):
    """LayerShellQt and KService do not provide pkg-config files."""
    build = []

    libdir, version = _cmake_package(rctx, libdirs, "KF6Service")
    include = include_root + "/KF6/KService"
    if version and rctx.path(include).exists:
        build.append(_library(
            rctx,
            "kf6_service",
            includes = [include],
            version = version,
            linkopts = ["-L" + libdir, "-lKF6Service"],
            deps = [":qt_core"],
        ))
    else:
        build.append(_missing(
            "kf6_service",
            "KF6 KService was not found in {}.".format(libdir),
        ))

    # LayerShellQt must be the Qt 6 build (>= 6). Some distros (e.g. openKylin)
    # still ship the Plasma 5 / Qt 5 build under the same package name; linking
    # it pulls Qt5Core/Qt5Gui into the process and segfaults on startup.
    libdir, version = _cmake_package(rctx, libdirs, "LayerShellQt")
    found = version != None and int(version.split(".")[0]) >= 6
    if found:
        build.append(_library(
            rctx,
            "layer_shell_qt",
            includes = [include_root],
            version = version,
            linkopts = ["-L" + libdir, "-lLayerShellQtInterface"],
            deps = [":qt_gui"],
        ))
    else:
        build.append(_missing("layer_shell_qt", (
            "No Qt 6 build of LayerShellQt (>= 6) was found in {} (found: " +
            "{}). Install it, or use the bundled one with --config=vendored."
        ).format(libdir, version)))
    return build, found

def _system_deps_repo_impl(rctx):
    build = [
        "load(\"@husky_panel//bazel:system_cc_library.bzl\", " +
        "\"missing_system_dep\", \"system_cc_library\")\n",
        "package(default_visibility = [\"//visibility:public\"])\n",
    ]

    for name, package in _PKG_CONFIG_LIBS.items():
        build.append(_pkg_config_library(rctx, name, package))

    qt_version = _query(rctx, ["--modversion", "Qt6Core"])
    if not qt_version:
        fail("pkg-config cannot find Qt6Core. Please install the Qt 6 " +
             "development packages, see docs/build_instructions.")
    qt_includedir = _query(rctx, ["--variable=includedir", "Qt6Core"])
    qt_libdir = _query(rctx, ["--variable=libdir", "Qt6Core"])
    qt_prefix = _query(rctx, ["--variable=prefix", "Qt6Core"])

    for name, (deps, modules) in _QT_PRIVATE_LIBS.items():
        build.append(_qt_private_library(
            rctx,
            name,
            deps,
            modules,
            qt_includedir,
            qt_version,
        ))

    build += _qt_tools(rctx)
    build += _wayland_tools(rctx)
    kde, has_layer_shell_qt = _kde_libraries(rctx, [qt_libdir, qt_prefix + "/lib"], qt_prefix + "/include")
    build += kde

    # Qt built with this feature requires -mno-direct-extern-access from
    # everything linking to it.
    mkspecs = _query(rctx, ["--variable=mkspecsdir", "Qt6Platform"])
    qconfig = rctx.path(mkspecs + "/qconfig.pri") if mkspecs else None
    no_direct_extern_access = bool(
        qconfig and qconfig.exists and
        "no_direct_extern_access" in rctx.read(qconfig),
    )

    rctx.file("features.bzl", """\
HAS_LAYER_SHELL_QT = {}
QT_NO_DIRECT_EXTERN_ACCESS = {}
""".format(has_layer_shell_qt, no_direct_extern_access))
    rctx.file("BUILD.bazel", "\n".join(build))

_system_deps_repo = repository_rule(
    implementation = _system_deps_repo_impl,
    configure = True,
    # Look again whenever the Bazel server starts, as packages may have changed.
    local = True,
    environ = ["PATH", "PKG_CONFIG_PATH", "PKG_CONFIG_LIBDIR"],
)

def _system_deps_impl(mctx):
    _system_deps_repo(name = "system_deps")
    return mctx.extension_metadata(reproducible = True)

system_deps = module_extension(implementation = _system_deps_impl)
