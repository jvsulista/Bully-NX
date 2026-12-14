#!/usr/bin/env python3
"""Generate a port-only override of the pinned bionic I/O translation unit."""
import argparse
from pathlib import Path

def adapt(source):
    edits = [
        ('#include "bionic.h"', '#include "bionic.h"\n#include "bully_mode.h"'),
        ('int fd = open(real, flags_linux_to_newlib(lflags), mode ? mode : 0666);',
         'int fd = open(real, flags_linux_to_newlib(lflags), may_create ? (int)bully_creation_mode((uint32_t)mode) : 0);'),
        ('int b_mkdir(const char *path, b_mode_t mode) { PATH_OP((dcr_dircache_forget(), mkdir(real, 0777))); }',
         'int b_mkdir(const char *path, b_mode_t mode) { PATH_OP((dcr_dircache_forget(), mkdir(real, bully_creation_mode(mode)))); }')
    ]
    for old, new in edits:
        if source.count(old) != 1:
            raise ValueError("Pinned runtime changed: cannot apply creation-mask adapter")
        source = source.replace(old, new, 1)
    return source

if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    parser.add_argument("destination",type=Path)
    args=parser.parse_args()
    args.destination.write_text(adapt(args.source.read_text(encoding="utf-8")),encoding="utf-8")
