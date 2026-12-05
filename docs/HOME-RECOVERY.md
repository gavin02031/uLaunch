# Recovery-first HOME management

The original Manager required the full installation to recognize an active override. Missing /glassnx files could therefore prevent disabling the very override that caused startup failure.

The Manager first action now offers a reversible rename of only atmosphere/contents/0100000000001000/exefs.nsp to exefs.nsp.glassnx-disabled, even if /glassnx is missing or the update journal is pending. It explicitly warns that the exact path could contain a different HOME replacement. It refuses to overwrite an existing parked file, validates the rename, and does not delete saves, themes, configuration, or the pending journal. Enable requires a separate confirmation and a complete local installation. Existing parked files remain backups; move them elsewhere before a later disable if necessary. Do not run restore/update after disabling an interrupted update unless you intend to repair the custom HOME.

This does not solve an inaccessible HOME menu by itself: the Manager/Recovery NRO needs a working homebrew launch path. Existing Hekate UMS or a separately installed SD file manager can perform the same rename without booting CFW. Stock boot is not a repair of CFW. A future preboot recovery payload and guarded boot design need independent implementation and hardware testing; no automatic stock fallback is claimed.

QA: missing base, missing menu, pending journal, other HOME override, existing parked backup, missing active path, SD I/O failure, normal enable/disable, reboots on intended NAND, and unchanged themes/saves. Test on Switch Lite before recommending installation.
