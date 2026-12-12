"""Generates headers that just include another one."""

def _forwarding_headers_impl(ctx):
    outputs = []
    for header in ctx.files.hdrs:
        directory = "private/" if header.basename.endswith("_p.h") else ""
        output = ctx.actions.declare_file(
            "{}/{}{}".format(ctx.attr.prefix, directory, header.basename),
        )
        ctx.actions.write(output, "#include \"{}\"\n".format(header.short_path))
        outputs.append(output)
    return [DefaultInfo(files = depset(outputs))]

forwarding_headers = rule(
    implementation = _forwarding_headers_impl,
    doc = """Builds a flat include directory for headers spread over a tree.

`foo.h` is forwarded as `<prefix>/foo.h`, and `foo_p.h`, following Qt's naming
of private headers, as `<prefix>/private/foo_p.h`.
""",
    attrs = {
        "hdrs": attr.label_list(allow_files = [".h"], mandatory = True),
        "prefix": attr.string(mandatory = True),
    },
)
