#!/usr/bin/env python3
"""Apply the bounded exception-slot policy to the pinned Switch SDK source."""
import argparse
from pathlib import Path

def apply(path):
    source=path.read_text()
    old='        "    cbz  w4, .Lrex_exc_cogida\\n"\n        "    b    .Lrex_exc_pide\\n"'
    new='        "    cbz  w4, .Lrex_exc_cogida\\n"\n        "    b    .Lrex_exc_siguiente\\n"'
    old_end='''        /*
         * All taken: go back to the first one and wait. A thread stalled here is far
         * less harmful than two writing to the same dump.
         */
        "    mov  w7, wzr\n"
        "    b    .Lrex_exc_pide\n"'''
    # The C++ assembly strings contain literal backslash-n sequences.
    old_end=old_end.replace('wzr\n"', 'wzr\\n"').replace('pide\n"', 'pide\\n"')
    new_end='        /* Exhausted all slots: fail through the existing fatal path rather than spin. */\n        "    b    .Lrex_exc_abort\\n"'
    if source.count(old)!=1 or source.count(old_end)!=1:
        raise ValueError("Unexpected SDK source; refuse to modify")
    path.write_text(source.replace(old,new).replace(old_end,new_end))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("sdk",type=Path)
    a=p.parse_args()
    apply(a.sdk/"src/core/exception_handler_switch.cpp")
