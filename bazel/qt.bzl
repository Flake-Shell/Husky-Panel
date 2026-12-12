"""Rules and macros for building Qt 6 code.

`qt_cc_library` is what most packages want: a `cc_library` that also runs moc
on its headers, like CMake's AUTOMOC does.
"""

load("@rules_cc//cc:cc_binary.bzl", "cc_binary")
load("@rules_cc//cc:cc_library.bzl", "cc_library")
load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("@rules_cc//cc/common:cc_common.bzl", "cc_common")
load("@rules_cc//cc/common:cc_info.bzl", "CcInfo")
load("@system_deps//:features.bzl", "QT_NO_DIRECT_EXTERN_ACCESS")

_QT_COPTS = ["-mno-direct-extern-access"] if QT_NO_DIRECT_EXTERN_ACCESS else []

_QT_DEFINES = select({
    "//bazel:opt": ["QT_NO_DEBUG"],
    "//conditions:default": [],
})

def _tool(name, default):
    return {name: attr.label(
        default = default,
        allow_single_file = True,
        cfg = "exec",
    )}

def _generated_cc_info(ctx, headers, include):
    """Exposes generated files through an include directory."""
    return CcInfo(compilation_context = cc_common.create_compilation_context(
        headers = depset(headers),
        includes = depset(["/".join([part for part in [
            ctx.bin_dir.path,
            ctx.label.workspace_root,
            ctx.label.package,
            include,
        ] if part])]),
    ))

# ---------- moc ----------

def _qt_moc_impl(ctx):
    deps = cc_common.merge_cc_infos(
        cc_infos = [dep[CcInfo] for dep in ctx.attr.deps],
    ).compilation_context

    outputs = []
    for header in ctx.files.hdrs:
        stem = header.basename[:-len(header.extension) - 1]
        output = ctx.actions.declare_file(
            "_moc/{}/moc_{}.cpp".format(ctx.label.name, stem),
        )
        outputs.append(output)

        args = ctx.actions.args()
        args.add("--no-notes")
        args.add_all(deps.defines, format_each = "-D%s")
        args.add_all(ctx.attr.local_defines, format_each = "-D%s")
        args.add_all(deps.quote_includes, format_each = "-I%s")
        args.add_all(deps.includes, format_each = "-I%s")
        args.add_all(deps.system_includes, format_each = "-I%s")

        # Include the header relative to the workspace root instead of relative
        # to the output, which would not survive sandboxing.
        args.add(header.short_path, format = "-f%s")
        args.add(header)
        args.add("-o", output)

        ctx.actions.run(
            executable = ctx.file._moc,
            arguments = [args],
            inputs = depset(ctx.files.hdrs, transitive = [deps.headers]),
            outputs = [output],
            mnemonic = "QtMoc",
            progress_message = "Running moc on %{input}",
        )

    return [
        DefaultInfo(files = depset(outputs)),
        _generated_cc_info(ctx, outputs, "_moc/" + ctx.label.name),
    ]

qt_moc = rule(
    implementation = _qt_moc_impl,
    doc = """Generates moc_<header>.cpp for every header.

Headers without Q_OBJECT & co. are fine, moc writes an empty file for them. The
outputs can either be compiled (list the target in `srcs`), or be included by
another source file (list the target in `implementation_deps`).
""",
    attrs = {
        "deps": attr.label_list(providers = [CcInfo]),
        "hdrs": attr.label_list(allow_files = [".h"], mandatory = True),
        "local_defines": attr.string_list(),
    } | _tool("_moc", "@system_deps//:tools/moc"),
)

# ---------- rcc ----------

def _qt_rcc_impl(ctx):
    output = ctx.actions.declare_file("qrc_{}.cpp".format(ctx.attr.resource_name))
    args = ctx.actions.args()

    # Version 1 does not record the timestamps of the files, which would break
    # reproducibility. QML's disk cache uses that of the executable instead.
    args.add("--format-version", "1")
    args.add("--name", ctx.attr.resource_name)
    args.add("--output", output)
    args.add(ctx.file.qrc)
    ctx.actions.run(
        executable = ctx.file._rcc,
        arguments = [args],
        inputs = [ctx.file.qrc] + ctx.files.data,
        outputs = [output],
        mnemonic = "QtRcc",
        progress_message = "Compiling Qt resources %{input}",
    )
    return [DefaultInfo(files = depset([output]))]

_qt_rcc = rule(
    implementation = _qt_rcc_impl,
    attrs = {
        "data": attr.label_list(allow_files = True),
        "qrc": attr.label(allow_single_file = [".qrc"], mandatory = True),
        "resource_name": attr.string(mandatory = True),
    } | _tool("_rcc", "@system_deps//:tools/rcc"),
)

def qt_resource_library(name, qrc, data, tags = [], **kwargs):
    """Embeds the files listed in a .qrc file.

    Args:
      name: Name of the target, also used for Q_INIT_RESOURCE().
      qrc: The .qrc file.
      data: The files referenced by the .qrc file.
      tags: Tags of all generated targets.
      **kwargs: Passed to the underlying cc_library.
    """
    _qt_rcc(
        name = name + "_rcc",
        data = data,
        qrc = qrc,
        resource_name = name,
        tags = tags,
    )
    cc_library(
        name = name,
        srcs = [name + "_rcc"],
        copts = _QT_COPTS,
        deps = ["@system_deps//:qt_core"],
        # Resources register themselves from a static initializer, which the
        # linker drops unless the whole archive is linked.
        alwayslink = True,
        tags = tags,
        **kwargs
    )

# ---------- Wayland protocols ----------

def _qt_wayland_client_protocol_impl(ctx):
    xml = ctx.file.protocol
    stem = xml.basename[:-len(".xml")]
    directory = "_wayland/" + ctx.label.name

    def declare(pattern):
        return ctx.actions.declare_file(directory + "/" + pattern.format(stem))

    c_header = declare("wayland-{}-client-protocol.h")
    c_code = declare("wayland-{}-protocol.c")
    qt_header = declare("qwayland-{}.h")
    qt_code = declare("qwayland-{}.cpp")

    for mode, output in {
        "client-header": c_header,
        ctx.attr.code_type: c_code,
    }.items():
        ctx.actions.run(
            executable = ctx.file._wayland_scanner,
            arguments = ["--include-core-only", mode, xml.path, output.path],
            inputs = [xml],
            outputs = [output],
            mnemonic = "WaylandScanner",
        )

    for mode, output in {
        "client-code": qt_code,
        "client-header": qt_header,
    }.items():
        # qtwaylandscanner can only write to stdout.
        ctx.actions.run_shell(
            command = '"$1" "$2" "$3" > "$4"',
            arguments = [
                ctx.file._qtwaylandscanner.path,
                mode,
                xml.path,
                output.path,
            ],
            inputs = [xml],
            tools = [ctx.file._qtwaylandscanner],
            outputs = [output],
            mnemonic = "QtWaylandScanner",
        )

    return [
        DefaultInfo(files = depset([c_code, qt_code])),
        _generated_cc_info(ctx, [c_header, qt_header], directory),
    ]

_qt_wayland_client_protocol = rule(
    implementation = _qt_wayland_client_protocol_impl,
    attrs = {
        "code_type": attr.string(values = ["private-code", "public-code"]),
        "protocol": attr.label(allow_single_file = [".xml"], mandatory = True),
    } | _tool(
        "_qtwaylandscanner",
        "@system_deps//:tools/qtwaylandscanner",
    ) | _tool(
        "_wayland_scanner",
        "@system_deps//:tools/wayland-scanner",
    ),
)

def qt_wayland_client_library(name, protocol, code_type = "private-code", tags = [], **kwargs):
    """Generates client bindings for a Wayland protocol, both C and Qt flavors.

    Args:
      name: Name of the target.
      protocol: The .xml file describing the protocol.
      code_type: wayland-scanner's mode, "private-code" or "public-code".
      tags: Tags of all generated targets.
      **kwargs: Passed to the underlying cc_library.
    """
    _qt_wayland_client_protocol(
        name = name + "_scanner",
        code_type = code_type,
        protocol = protocol,
        tags = tags,
    )
    cc_library(
        name = name,
        srcs = [name + "_scanner"],
        copts = _QT_COPTS,
        deps = [
            name + "_scanner",
            "@system_deps//:qt_wayland_client",
            "@system_deps//:wayland_client",
        ],
        tags = tags,
        **kwargs
    )

# ---------- D-Bus ----------

def _qt_dbus_adaptor_impl(ctx):
    header = ctx.actions.declare_file(ctx.attr.basename + ".h")
    source = ctx.actions.declare_file(ctx.attr.basename + ".cpp")
    args = ctx.actions.args()
    args.add("-a", header.path[:-len(".h")])
    args.add("-i", ctx.file.parent_header.short_path)
    args.add("-l", ctx.attr.parent_class)
    args.add(ctx.file.interface)
    ctx.actions.run(
        executable = ctx.file._qdbusxml2cpp,
        arguments = [args],
        inputs = [ctx.file.interface],
        outputs = [header, source],
        mnemonic = "QtDBusXml2Cpp",
    )
    return [
        DefaultInfo(files = depset([header, source])),
        OutputGroupInfo(hdrs = [header], srcs = [source]),
    ]

qt_dbus_adaptor = rule(
    implementation = _qt_dbus_adaptor_impl,
    doc = "Generates a D-Bus adaptor class, split into output groups.",
    attrs = {
        "basename": attr.string(mandatory = True),
        "interface": attr.label(allow_single_file = [".xml"], mandatory = True),
        "parent_class": attr.string(mandatory = True),
        "parent_header": attr.label(allow_single_file = [".h"], mandatory = True),
    } | _tool("_qdbusxml2cpp", "@system_deps//:tools/qdbusxml2cpp"),
)

# ---------- C++ ----------

def qt_cc_library(
        name,
        srcs = [],
        hdrs = [],
        textual_moc_hdrs = [],
        copts = [],
        local_defines = [],
        deps = [],
        implementation_deps = [],
        tags = [],
        **kwargs):
    """A cc_library for Qt code. Runs moc on all of its headers.

    Args:
      name: Name of the target.
      srcs: Source files.
      hdrs: Headers. moc_<header>.cpp gets generated and compiled for each.
      textual_moc_hdrs: Headers whose moc_<header>.cpp is included by one of
        the `srcs`, hence must not be compiled on its own.
      copts: Additional compiler options.
      local_defines: Preprocessor definitions, also visible to moc.
      deps: Dependencies.
      implementation_deps: Dependencies not exposed to dependents.
      tags: Tags of all generated targets.
      **kwargs: Passed to cc_library.
    """
    moc_srcs = []
    if hdrs:
        qt_moc(
            name = name + "_moc",
            hdrs = hdrs,
            local_defines = local_defines,
            deps = deps + implementation_deps,
            tags = tags,
        )
        moc_srcs = [name + "_moc"]

    moc_deps = []
    if textual_moc_hdrs:
        qt_moc(
            name = name + "_textual_moc",
            hdrs = textual_moc_hdrs,
            local_defines = local_defines,
            deps = deps + implementation_deps,
            tags = tags,
        )
        moc_deps = [name + "_textual_moc"]

    cc_library(
        name = name,
        srcs = srcs + moc_srcs,
        hdrs = hdrs + textual_moc_hdrs,
        copts = _QT_COPTS + copts,
        implementation_deps = implementation_deps + moc_deps,
        local_defines = _QT_DEFINES + local_defines,
        deps = deps,
        tags = tags,
        **kwargs
    )

def qt_cc_binary(name, copts = [], local_defines = [], **kwargs):
    """A cc_binary with the compiler options Qt needs."""
    cc_binary(
        name = name,
        copts = _QT_COPTS + copts,
        local_defines = _QT_DEFINES + local_defines,
        **kwargs
    )

def qt_cc_test(name, copts = [], local_defines = [], **kwargs):
    """A cc_test with the compiler options Qt needs."""
    cc_test(
        name = name,
        copts = _QT_COPTS + copts,
        local_defines = _QT_DEFINES + local_defines,
        **kwargs
    )
