#!/usr/bin/env python3
"""Select the PS2 EE linker script (port of the linkfile block in cmake/ps2.cmake).

Release builds link with --gc-sections, which can discard C++ exception metadata
unless the script KEEP()s it; in that case an exception-safe private copy of the
PS2SDK linkfile is generated. Prints the active linkfile path on stdout.
"""
import os
import sys

EXCEPTION_RULE = ".gcc_except_table ALIGN(128): { *(.gcc_except_table) }"
EXCEPTION_RULE_SAFE = """.gcc_except_table ALIGN(128): {
\t\tKEEP(*(.gcc_except_table))
\t\tKEEP(*(.gcc_except_table.*))
\t}
\t.eh_frame ALIGN(128): {
\t\tKEEP(*(.eh_frame))
\t\tKEEP(*(.eh_frame.*))
\t}"""


def main():
    if len(sys.argv) < 4:
        sys.exit("usage: ps2_linkfile.py <ps2sdk> <out-dir> <release 0|1>")
    ps2sdk, out_dir, release = sys.argv[1], sys.argv[2], sys.argv[3] == "1"

    sdk_linkfile = None
    for candidate in ("ee/startup/linkfile", "ee/startup/src/linkfile"):
        path = os.path.join(ps2sdk, candidate)
        if os.path.exists(path):
            sdk_linkfile = path
            break
    if sdk_linkfile is None:
        sys.exit("PS2 build: PS2SDK EE linkfile was not found under "
                 + os.path.join(ps2sdk, "ee/startup"))

    if not release:
        print(sdk_linkfile)
        return

    with open(sdk_linkfile) as fh:
        text = fh.read()

    if EXCEPTION_RULE in text:
        text = text.replace(EXCEPTION_RULE, EXCEPTION_RULE_SAFE)
        out = os.path.join(out_dir, "ps2_linkfile_gc.ld")
        os.makedirs(out_dir, exist_ok=True)
        with open(out, "w") as fh:
            fh.write(text)
        print("PS2 build: section GC uses exception-safe linker script " + out,
              file=sys.stderr)
        print(out)
        return

    if "KEEP(*(.gcc_except_table.*))" not in text or "KEEP(*(.eh_frame.*))" not in text:
        sys.exit("PS2 build: refusing --gc-sections because the PS2SDK linkfile "
                 "layout is unknown; C++ exception metadata cannot be preserved safely")
    print(sdk_linkfile)


if __name__ == "__main__":
    main()
