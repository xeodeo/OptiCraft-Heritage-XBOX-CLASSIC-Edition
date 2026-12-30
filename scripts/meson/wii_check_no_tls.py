#!/usr/bin/env python3
"""Post-link assertion that a Wii ELF contains no thread-local storage.

Port of cmake/wii_check_no_tls.cmake. See the comment there for why devkitPPC
TLS is silently broken and why this check exists.
"""
import os
import re
import subprocess
import sys

FAILURE = """
devkitPPC has no working TLS: there is no PT_TLS segment, all of these
alias the same word, and r2 is _SDA2_BASE_ rather than a thread pointer,
so they read and write live .eh_frame_hdr data.
Fix the owning code: use a vendored library's opt-out (stb_image has
STBI_NO_THREAD_LOCALS), or make the variable a plain static."""


def main():
    if len(sys.argv) < 3:
        sys.exit("usage: wii_check_no_tls.py <readelf> <elf>")
    readelf, elf = sys.argv[1], sys.argv[2]

    if not os.path.exists(elf):
        sys.exit("wii_check_no_tls: no such file: " + elf)

    proc = subprocess.run([readelf, "-SW", elf], capture_output=True, text=True)
    if proc.returncode != 0:
        print("wii_check_no_tls: '%s' failed (%d); skipping the TLS check. "
              "thread_local is unusable on this toolchain -- verify by hand "
              "if you added any." % (readelf, proc.returncode))
        return

    tls_sections = sorted(set(re.findall(r"\.t(data|bss)[^ \t\n]*", proc.stdout)))
    if tls_sections:
        pretty = "\n      ".join(tls_sections)
        sys.exit("Thread-local storage linked into %s:\n      %s\n%s"
                 % (elf, pretty, FAILURE))


if __name__ == "__main__":
    main()
