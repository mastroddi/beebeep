# Argon2 (vendored)

The reference implementation of Argon2, the winner of the Password Hashing
Competition (RFC 9106), as BeeBEEP builds it into `core` (the
`beebeep-argon2` target in `code/CMakeLists.txt`).

- Source: https://github.com/P-H-C/phc-winner-argon2, release `20190702`
  (`archive/refs/tags/20190702.tar.gz`, SHA-256
  `daf972a89577f8772602bf2eb38b6a3dd3d922bf5724d45e7f9589b5e830442c`).
- Files: `include/argon2.h` and, from `src/`, the portable implementation
  (`ref.c`, not the SSE `opt.c`) with what it needs; nothing else of the
  release, and **nothing changed** in what was copied.
- Built with `ARGON2_NO_THREADS`: the lanes are computed one after the
  other, the result is the same.
- License: CC0 1.0 or Apache License 2.0, at the user's option
  (`code/assets/licenses/Argon2.txt`).
- Checked against RFC 9106's Argon2id test vector and against OpenSSL's
  own `EVP_KDF` `ARGON2ID` on the same inputs.

An update replaces these files from a new release and repeats both checks.
