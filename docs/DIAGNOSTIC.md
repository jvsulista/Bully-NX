# V0.30-dev
V0.20 CI run 49204134456 passed (host tests and runtime compilation).
V0.30 links a diagnostic NRO using the pinned runtime, not the Bully engine.
After the new CI passes, copy Bully-NX-Diagnostic.nro to /switch/Bully-NX/ and start with a compatible ARM32 hbl32 loader. Do not install as a title. To probe inputs, copy your own APK as game.apk and the two original OBBs into that directory. The diagnostic reads the APK engine's ELF program headers, checks OBB sizes, tests JNI strings and A-button input, and writes diagnostic.log. No engine constructors, no license bypass, no game starts. Full OBB CRC check remains on the PC. On-device execution and hardware FPS remain untested.
