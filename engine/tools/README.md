# Engine import audit
The cache contains 372 external names (369 strong, 3 weak) across the five local ARM32 libraries after subtracting exported names. This is a static candidate inventory: symbol versions, visibility and dependency load order still require validation. No game binary is distributed.
`bash tools/audit-imports.sh` uses the pinned android32 generator in check-only mode. It must report every missing strong symbol; no fabricated-success shims are allowed. The diagnostic NRO remains separate from the game engine and does not use this table.
