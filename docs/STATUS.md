# Evidence and gates
- APK received: 152 ZIP entries, CRC pass; ARMv7 ELF machine 40 for all five shared libraries.
- Engine libBully.so: 14,287,252 bytes; CLEO, Fastman92 loader and limit adjuster, ImmEmulatorJ are additional libraries. Signature authenticity not verified.
- All five RAR volumes present; OBB CRC not yet verified.
- Runtime source pinned. Build check pending; upstream object compile is not an engine boot.
- Next: validate full OBBs, investigate ELF anomaly and map actual JNI/native imports to upstream ABI, implement port_config/port_load/port_run with fail-closed error handling.
- Do not patch licensing, authorization, purchase checks, signatures, or fabricate success.
- No NRO or FPS claims until a build and real hardware test.
