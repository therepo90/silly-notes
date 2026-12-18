# 0002. Prebuilt Qt and source releases in `deps/`

- Status: Accepted
- Date: 2026-12-18

## Context

The owner rejects source builds of large dependencies (vcpkg building Qt). `aqtinstall` does not understand Qt's
current repository layout, and HTTPS is intercepted on the owner's machine (some Qt mirrors fail).

## Decision

`deps/` (git-ignored) holds:

- Qt 6.11.3 `msvc2022_64`: official archives `qtbase`, `qtsvg`, `qtmultimedia` from Qt's online repository, SHA1
  checked against `download.qt.io`, downloaded from a working mirror (`ftp.fau.de`), unpacked with `py7zr`.
- Qlementine 1.6.0 source release (small library, built by our CMake as a static library), SHA256 pinned.

`scripts/deps.sh` fetches both. Lucide icons are not a build dependency: the used SVGs are committed in
`assets/icons/` with their licence.

## Consequences

A fresh machine runs `scripts/deps.sh` once. Upgrading means new archive names and checksums in `deps.sh`.
