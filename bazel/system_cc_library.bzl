"""Rules backing the targets of the generated @system_deps repository."""

load("@rules_cc//cc/common:cc_common.bzl", "cc_common")
load("@rules_cc//cc/common:cc_info.bzl", "CcInfo")

def _system_cc_library_impl(ctx):
    root = ctx.label.workspace_root
    compilation_context = cc_common.create_compilation_context(
        headers = depset(ctx.files.hdrs),
        system_includes = depset(
            ctx.attr.system_includes +
            [root + "/" + path for path in ctx.attr.repo_includes],
        ),
        defines = depset(ctx.attr.defines),
    )
    linking_context = cc_common.create_linking_context(
        linker_inputs = depset([cc_common.create_linker_input(
            owner = ctx.label,
            user_link_flags = depset(ctx.attr.linkopts),
        )]),
    )
    return [
        DefaultInfo(),
        cc_common.merge_cc_infos(
            direct_cc_infos = [CcInfo(
                compilation_context = compilation_context,
                linking_context = linking_context,
            )],
            cc_infos = [dep[CcInfo] for dep in ctx.attr.deps],
        ),
    ]

system_cc_library = rule(
    implementation = _system_cc_library_impl,
    doc = "A library installed on the host, outside of Bazel's control.",
    attrs = {
        "defines": attr.string_list(),
        "deps": attr.label_list(providers = [CcInfo]),
        "hdrs": attr.label_list(allow_files = True),
        "linkopts": attr.string_list(),
        "repo_includes": attr.string_list(
            doc = "Include directories relative to this repository.",
        ),
        "system_includes": attr.string_list(
            doc = "Absolute include directories. They must be below one of " +
                  "the compiler's built-in include directories.",
        ),
    },
    provides = [CcInfo],
)

def _missing_system_dep_impl(ctx):
    fail("\n\n{}\n".format(ctx.attr.message))

missing_system_dep = rule(
    implementation = _missing_system_dep_impl,
    doc = "Fails with a readable message, but only if something needs it.",
    attrs = {"message": attr.string(mandatory = True)},
    provides = [CcInfo],
)
