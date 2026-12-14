# V0.20-dev: observed ARM ELF
Inspection: readelf -h -l -d libBully.so, extracted from the user's APK (not committed).
- APK ZIP CRC passes. ELF32 ARM EABI5 soft-float, ET_DYN.
- 10 program headers, five PT_LOAD entries (three extra), program header table at file offset 12025856.
- readelf reports PT_PHDR after PT_LOAD. The table remains within the file. This is not by itself proof of a runtime failure.
- Added sections .fastman92.code and .fastman92.got. Dynamic dependencies include libFastman92pluginLoader_ANDROID_ARM32.so and libImmEmulatorJ.so as well as Android system libraries (android, log, EGL, GLESv2, stdc++, m, c, dl).
- android32 source/so_util.c maps all PT_LOAD segments rather than assuming exactly two. Compatibility still requires tests of dynamic symbols, relocations, dependencies, constructors and execution.
- PT_LOAD address ranges: 0x0+0xb19c4c, 0xb203cc+0x327d64, 0xe50000+0x140, 0xe58000+0x68, 0xe60000+0x217d84.
- No binary modified. No authorization or signature checks replaced. Original unmodified APK recommended for comparison if available.

## CI
V0.10 host tests passed. ARM build failed before compilation when libnx32 could not create nx/lib and nx/release (Docker UID mismatch). V0.20 scopes write permission to disposable CI dependency tree and pins the exact downloaded image digest. Pending rerun.

## Resources
All five RAR volumes confirmed by archive metadata. Main OBB expected 1783419053 bytes, CRC32 d7dcc82c. Patch OBB expected 1163184843 bytes, CRC32 577b8fe2. These are header values, not independently verified checksums.
