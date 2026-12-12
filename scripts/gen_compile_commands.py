#!/usr/bin/env python3
"""Writes compile_commands.json for clangd, clang-tidy and other tools.

Usage:
  ./scripts/gen_compile_commands.py [Bazel options, e.g. --config=vendored]

Run `bazel build //:husky-panel` with the same options once, so that generated
files exist. Run this script again after adding files or changing BUILD files.
"""

import json
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SOURCE_SUFFIXES = (".c", ".cc", ".cpp")


def bazel(*args):
  return subprocess.run(
    ["bazel", *args], cwd=ROOT, check=True, stdout=subprocess.PIPE, text=True,
  ).stdout


def main():
  options = sys.argv[1:]
  execution_root = bazel("info", *options, "execution_root").strip()
  actions = json.loads(bazel(
    "aquery", *options, "--output=jsonproto", "--ui_event_filters=-info",
    'mnemonic("CppCompile", deps(//src/...))',
  )).get("actions", [])

  commands = {}
  for action in actions:
    arguments = action["arguments"]
    if "-c" not in arguments:
      continue
    source = arguments[arguments.index("-c") + 1]
    if not source.endswith(SOURCE_SUFFIXES):
      continue

    # Point to the checkout instead of Bazel's symlink to it, or editors will
    # not find the entry for the file they have open.
    path = source
    if not source.startswith(("bazel-out/", "external/")):
      path = str(ROOT / source)
    commands[source] = {
      "directory": execution_root,
      "file": path,
      "arguments": [path if arg == source else arg for arg in arguments],
    }

  output = ROOT / "compile_commands.json"
  output.write_text(json.dumps(list(commands.values()), indent=2) + "\n")
  print(f"Wrote {len(commands)} entries to {output}")


if __name__ == "__main__":
  main()
