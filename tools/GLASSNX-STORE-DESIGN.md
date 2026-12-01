# GlassNX Store — v0.45 design

Public builds ship without personal sources. Keep per-console sources under /glassnx/store/ outside packaged assets and Git. Never bundle third-party game catalogs, private URLs, tokens or credentials. Preserve this directory across updates.

## Initial scope

- Public homebrew catalog for software authorized by its publishers.
- User-configurable HTTPS JSON catalog for files the user is authorized to download.
- Local file import from SD. No site-specific scraping or login bypass.
- Native Liquid Glass storefront with Sources, My Collection, Homebrew and Downloads.
- Read-only catalog first; explicit download confirmation, then checksum verification.
- Show actual available storage. Reject oversized or insufficient-space transfers; stage to an isolated downloads folder.
- No automatic title installation or writes into Nintendo content storage in the initial implementation.

## Proposed catalog v1

A JSON object with version: 1, name, and items. Each item has id, name, type, version, description, bytes, sha256, and HTTPS url. Optional artwork URL. Validate types, lengths, URL scheme, item count, duplicate IDs, and byte bounds. Credentials remain in local config, never logs or catalog exports. Verify TLS and checksums, refuse executable auto-launch and archive traversal. A matching checksum is not an independent publisher signature.

## QA gates

Empty catalog, malformed fields, duplicate IDs, untrusted TLS, expired link, low storage, interrupted download, checksum mismatch, cancel, restart, and update preserving local sources. Hardware testing is required before release.

The bounded v1 schema parser is implemented in StoreCatalog.hpp with host tests. The storefront, networking, downloads, installation and external-site compatibility are not yet implemented. Catalog URLs are never bundled with the public release.
