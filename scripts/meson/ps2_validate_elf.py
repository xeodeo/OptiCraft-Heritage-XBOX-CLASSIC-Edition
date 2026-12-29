#!/usr/bin/env python3
"""Post-link ELF layout report for PS2 builds (port of ps2_validate_elf.cmake).

Checks that the linked ELF has exactly one LOAD segment, the sections the
runtime maps directly from the disc image, no overlapping allocated sections,
and writes a size report used to watch the memory budget.
"""
import os
import re
import subprocess
import sys


def die(msg):
    sys.exit(msg)


def run(readelf, elf, report_file, label):
    if not os.path.exists(readelf):
        die("PS2 readelf was not found: " + readelf)
    if not os.path.exists(elf):
        die("PS2 ELF was not found: " + elf)

    proc = subprocess.run([readelf, "-lW", elf], capture_output=True, text=True)
    if proc.returncode != 0:
        die("readelf -lW failed for %s: %s" % (label, proc.stderr))

    load_lines = re.findall(r"[^\r\n]*LOAD[ \t]+0x[0-9A-Fa-f]+[^\r\n]*", proc.stdout)
    if len(load_lines) != 1:
        die("%s: expected exactly one LOAD segment, found %d" % (label, len(load_lines)))

    m = re.search(
        r"LOAD[ \t]+0x[0-9A-Fa-f]+[ \t]+0x[0-9A-Fa-f]+[ \t]+0x[0-9A-Fa-f]+[ \t]+"
        r"(0x[0-9A-Fa-f]+)[ \t]+(0x[0-9A-Fa-f]+)",
        load_lines[0],
    )
    if not m:
        die("%s: could not parse LOAD sizes: %s" % (label, load_lines[0]))
    load_file_bytes = int(m.group(1), 0)
    load_memory_bytes = int(m.group(2), 0)

    proc = subprocess.run([readelf, "-SW", elf], capture_output=True, text=True)
    if proc.returncode != 0:
        die("readelf -SW failed for %s: %s" % (label, proc.stderr))

    required = [".text", ".rodata", ".data", ".bss"]
    sizes = {"text": 0, "rodata": 0, "data": 0, "bss": 0,
             "eh_frame": 0, "gcc_except_table": 0}
    allocated = []
    for line in re.findall(r"\[[ ]*[0-9]+\][^\r\n]*", proc.stdout):
        sm = re.search(
            r"\[[ ]*[0-9]+\][ \t]+([^ \t]+)[ \t]+[^ \t]+[ \t]+([0-9A-Fa-f]+)[ \t]+"
            r"[0-9A-Fa-f]+[ \t]+([0-9A-Fa-f]+)[ \t]+[0-9A-Fa-f]+[ \t]+([^ \t]+)",
            line,
        )
        if not sm:
            continue
        name = sm.group(1)
        address = int(sm.group(2), 16)
        size = int(sm.group(3), 16)
        flags = sm.group(4)

        if name in required:
            required.remove(name)
        if name in sizes:
            sizes[name] = size
        if "A" in flags and size > 0:
            allocated.append((address, size, name))

    if required:
        die("%s: missing required ELF sections: %s" % (label, ", ".join(required)))

    allocated.sort()
    previous_end = 0
    previous_name = ""
    for address, size, name in allocated:
        if address < previous_end:
            die("%s: allocated section %s overlaps %s" % (label, name, previous_name))
        previous_end = address + size
        previous_name = name

    file_bytes = os.path.getsize(elf)
    report = (
        "label=%s\n"
        "file_bytes=%d\n"
        "load_file_bytes=%d\n"
        "load_memory_bytes=%d\n"
        "text_bytes=%d\n"
        "rodata_bytes=%d\n"
        "data_bytes=%d\n"
        "bss_bytes=%d\n"
        "eh_frame_bytes=%d\n"
        "gcc_except_table_bytes=%d\n"
        % (label, file_bytes, load_file_bytes, load_memory_bytes,
           sizes["text"], sizes["rodata"], sizes["data"], sizes["bss"],
           sizes["eh_frame"], sizes["gcc_except_table"])
    )
    with open(report_file, "w") as fh:
        fh.write(report)
    if not os.path.exists(report_file):
        die("%s: failed to write ELF report: %s" % (label, report_file))
    with open(report_file) as fh:
        if fh.read() != report:
            die("%s: ELF report was not written completely: %s" % (label, report_file))
    print("PS2 ELF %s: %d file bytes, %d LOAD bytes; report: %s\n%s"
          % (label, file_bytes, load_file_bytes, report_file, report))


def main():
    if len(sys.argv) < 5:
        die("usage: ps2_validate_elf.py <readelf> <elf> <report-file> <label>")
    run(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4])


if __name__ == "__main__":
    main()
