# Releases and the desktop app

Updates on the Pi: [transactional-updates.md](transactional-updates.md).

## Desktop app install and updates

The desktop app installs per user (no root/admin) and updates itself (`shared/desktop/SelfUpdate.{h,cpp}`): `versions/<v>/` plus a `current` symlink (Linux) or junction (Windows) under `~/.local/share/led-matrix-desktop` or `%LOCALAPPDATA%\led-matrix-desktop`, and launchers, autostart and the Windows "Installed apps" entry all point at `current/`. `led-matrix-desktop --install` installs the package it was started from (`scripts/install-desktop.sh`, `.ps1`, and the Windows setup `.exe` built from the ZIP by `packaging/windows/`). CPack's NSIS generator is not used because it always requires admin. `--uninstall` removes it. `UpdateManager` follows the **matrix's** version (GitHub latest when no matrix answers). When a newer release is out and the matrix has auto-update on, it first sends `POST /api/update/install` to the matrix, so both run one release with aligned features and data contracts. Updates install silently and restart while the app is hidden in the tray. Release assets `led-matrix-desktop-<v>-Linux.tar.gz` / `-win64.zip` (with GitHub sha256 digests) are what it downloads, so keep those names.

## Release handling

`shared/common/Releases.{h,cpp}` is the one module for GitHub release fetching (latest / by tag / list, with User-Agent and timeouts), null-safe parsing, asset choice, allowed download host (`https://github.com/` only), the single SHA-256 check, and the shared `UpdateStatus` with its JSON names. The Pi `UpdateManager`, desktop `UpdateChecker`/`SelfUpdate`/`MatrixVersionChecker` and `GET /api/update/releases` only call it. Policy: never install a package without a valid SHA-256 digest (the Pi reports the refusal through the update status and `.update_error`; parsing without a digest still succeeds). `GET /api/update/status` sends both the legacy int `status` and `status_name`; readers use `Releases::read_status` (name wins, int is the fallback for older matrices). Fixture tests (no network): `releases_smoke`, `update_release_parse_smoke`, `desktop_update_release_smoke`.
