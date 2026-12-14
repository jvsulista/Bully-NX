# Local input verification
Both RAR members read completely through libarchive using all five volumes. CRC32 calculated on decompressed data matched expected archive CRC and exact lengths.
| File | Bytes | CRC32 | SHA-256 |
| --- | ---: | --- | --- |
| main.11.com.rockstargames.bully.obb | 1783419053 | d7dcc82c | 2f2575b7b6a0f45469cef25557860d207250e35efa172f237e0c929d38cd3961 |
| patch.11.com.rockstargames.bully.obb | 1163184843 | 577b8fe2 | aeeeba7fba8772a45e5fe2afb4b0e0f989b6bea476c3d5828ca06f218cf2b62d |

No game assets committed. This confirms integrity against the supplied archives, not authenticity or entitlement. The directory entry at the end of the archive was not a data file. The Switch-side verifier uses the runtime's miniz CRC API; host test uses zlib.
