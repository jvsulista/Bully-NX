#!/usr/bin/env python3
"""Pinned-runtime override: flush actual file even when the ring is empty."""
import pathlib,sys
src,dst=map(pathlib.Path,sys.argv[1:])
s=src.read_text()
a=s.index("void log_flush_ring(void) {")
b=s.index("void (*dcr_log_tap)",a)
chunk=s[a:b]
old="    sync_file();\n  }\n  mutexUnlock(&g_log_lock);"
new="  }\n  if (g_log_fp) sync_file();\n  mutexUnlock(&g_log_lock);"
if chunk.count(old)!=1:raise SystemExit("unexpected upstream log_flush_ring")
dst.write_text(s[:a]+chunk.replace(old,new)+s[b:])
