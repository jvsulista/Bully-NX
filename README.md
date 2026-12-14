# Bully-NX — V0.10-dev
Experimental interoperability port for Nintendo Switch 1. No game files are distributed. Use your own legitimately obtained files. Authorization and purchase checks are not replaced or bypassed.

## Current status
APK confirmed ARMv7; Android engine execution, JNI adaptation and NRO linking are not implemented yet. The first CI runs host tests and compiles upstream runtime objects (not a playable NRO).

## Prepare input
Run Python 3.10+:
```
python tools/preflight.py --apk "/path/to/Bully.apk" --rar-dir "/path/to/volumes" --report report.json
```
Extract the five-volume archive locally with an authorized RAR extractor, then:
```
python tools/preflight.py --apk "/path/to/Bully.apk" --obb-dir "/path/to/obb" --report report.json
```
This is a read-only scanner. It checks APK CRC, ELF headers/segments, detects missing RAR volumes, hashes OBBs and checks CRC for ZIP-format OBBs. RAR presence does not establish RAR integrity. Reports stay local.

## Runtime
Run `bash tools/fetch-runtime.sh` to fetch locked upstream source, and `bash tools/check-runtime.sh` to compile runtime objects using Docker on Linux x86_64. No proprietary binaries required. The Docker image digest is recorded at build time; the first build still needs to establish a known-good pinned image.

ARM32 NRO execution requires a compatible loader (sphaira/hbl32); AArch64 NROs cannot directly execute AArch32 ELF files. Do not run unverified APK modifications.

## Credits
android32, libnx32 and mesa32 by aks796; vita2hos by xerpi; libnx by Switchbrew contributors; Mesa/devkitPro and upstream loader authors. Preserve all upstream licenses.
