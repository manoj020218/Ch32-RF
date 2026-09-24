# Nonvolatile storage

The last two 64-byte CH32V003 flash pages are excluded from the maximum
firmware image size and used as an A/B journal:

| Slot | Address | Size |
|---|---:|---:|
| A | `0x08003F80` | 64 bytes |
| B | `0x08003FC0` | 64 bytes |

Each record contains a magic value, schema version, monotonic sequence,
selected pulse index, up to 10 full 24-bit remote codes, reserved words, and a
CRC-32. At boot, both slots are validated and the newer valid sequence is used.
If neither is valid, safe defaults are loaded without triggering the relay.

An update erases and programs only the inactive page, verifies it byte-for-byte
and by CRC, then adopts it as active. If power fails during erase or program,
the previous page remains valid. Duplicate learning and unchanged settings do
not write flash.

Storage schema changes must increment `STORAGE_SCHEMA_VERSION`. The current
version deliberately rejects incompatible records rather than interpreting
them incorrectly.
