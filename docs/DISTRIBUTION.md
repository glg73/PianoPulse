# Distribution

PianoPulse source code is published under AGPL-3.0-or-later. This repository contains source and development materials only: it does not contain compiled plug-ins, installers or release archives.

When official packages are issued, publish them through [gianluigiantonelli.eu](https://gianluigiantonelli.eu), with the version, supported operating system, included formats, SHA-256 checksum and a link to the matching source tag.

## Before publishing a release

1. Confirm that the source tag, `CMakeLists.txt`, `PianoPulse.jucer` and `CHANGELOG.md` identify the same version.
2. Build and test each intended platform package.
3. Verify the package contents and platform installation instructions.
4. Publish release notes and SHA-256 checksums with the packages.
5. Keep the matching source tag permanently available in this repository.

## Code signing

Unsigned or ad-hoc signed macOS packages may require explicit Gatekeeper approval. Unsigned Windows packages may show a publisher or reputation warning. State the exact signing status and required installation steps wherever an official package is offered.
