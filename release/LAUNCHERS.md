# How launchers pick this project's downloads

A release can be correct and still be unreachable: if a launcher's catalog looks
for `*-Linux-x64.zip` while CI ships `*-Linux-x64.tar.xz`, the catalog shows the
new version but Linux players never get it. Windows keeps working because its
own selector still matches. This file records what each launcher matches, where
that rule is kept, and how to check it.

## Naming scheme (owned by this repo)

```
Mega-Man-7-Recomp-v<version>-<OS>-<arch>.<ext>
```

| Lane | Platform | OS word | Archive | Status |
| --- | --- | --- | --- | --- |
| stable | windows-x64 | `Windows` | `.zip` | shipped |
| stable | linux-x64 | `Linux` | `.tar.xz` | shipped |
| stable | macos-arm64, macos-x64 | `macOS` | `.zip` | planned, not available |

`scripts/package_release.sh` writes these names; the Linux tarball holds the same
folder as the zip, with Unix modes kept. This project publishes only stable
releases (no pre-release or early-access lane).

## Release path

1. **Release** workflow (`.github/workflows/release.yml`, started by hand):
   `build` packs one download per platform, then `verify` checks every file the
   builds produced with `scripts/check_release_artifacts.py`, then `release` checks
   the same files again after the transfer, tags `v<version>`, and publishes them
   with `SHA256SUMS`.
2. **Upstream discovery.** Each launcher's site notices the new GitHub release.
   That doesn't mean players get it yet.
3. **Approval.** Each catalog lets the release out on its own:
   RecompLauncher sets the entry's `tag` (and `files` with their SHA-256);
   Quiver sets `entry.verified` (stable) or `entry.verifiedPrerelease`.
4. **Install.** The launcher picks the file for the player's system from the
   approved release, by the rules below.

## RecompLauncher

- Catalog: `https://recomplauncher.com/pc-catalog.json`, entry `id` =
  `mm7recomp`. Kept by RecompLauncher's maintainers; editing
  `recomplauncher.json` here does **not** change it. The catalog keeps its own
  copy of that file under `launcher`.
- Selector: `assets.<system>`, a glob (`*` any run, `?` one character, case
  ignored; dots, dashes and underscores count alike when nothing matches
  exactly). Source: `src-tauri/src/assets.rs` in elripalda/RecompLauncher
  (`wild`, `matching`, `pick`).
- **A pattern that matches no file in a release means that release has no build
  for that system**: the launcher does not guess, and falls back to an older
  release. A stale pattern is silent.
- The release comes from `tag`, or `linux_tag` / `macos_tag` when those are set.

## Quiver

- Catalog: `https://api.quiverlauncher.com/api/v1/apps/mega-man-7-mm7recomp`.
  Kept by Quiver's maintainers.
- Selector: Quiver's site labels each release file with an OS and
  architecture. The only per-app selector is `entry.launcher.releaseAssetFilter`, one
  case-insensitive substring for all systems (unset for this project). Source:
  `apps/launcher/src/assets.ts` (`bestAssets`) in tgeorgiadis/quiver.
- If nothing is labelled Linux, Quiver on Linux falls back to the **Windows
  build under Wine** rather than failing.

## Checking the live catalogs

```
python3 scripts/check_release_artifacts.py --dist dist --version <version> --live
python3 scripts/check_release_artifacts.py --version <version> --live-only   # no downloads needed
```

The output has two results: `LOCAL CHECK` for the downloads and
`release/launcher_selectors.json`, and `LIVE CATALOG` for the catalogs. A live
mismatch exits with code 3 and is a warning in CI. Fix it in the catalog, then
update `release/launcher_selectors.json` to match. Never rename a download to
fit a stale selector.

For an external fix, give the maintainers the catalog, the entry, the field, the
old value and the new value (see the open fix below for the shape).

## State at 2026-12-13

| Launcher | Platform | Approved tag | Archive | Selector | Match |
| --- | --- | --- | --- | --- | --- |
| RecompLauncher | windows-x64 | v1.1.2 (stable) | `Mega-Man-7-Recomp-v1.1.2-Windows-x64.zip` | `assets.windows` = `Mega-Man-7-Recomp-*-Windows-x64.zip` | yes |
| RecompLauncher | linux-x64 | v1.1.2 (stable; no `linux_tag`) | `Mega-Man-7-Recomp-v1.1.2-Linux-x64.tar.xz` | `assets.linux` = `Mega-Man-7-Recomp-*-Linux-x64.zip` | **no** |
| Quiver | windows-x64 | v1.1.2 (verified, stable, pinned) | `Mega-Man-7-Recomp-v1.1.2-Windows-x64.zip` | labelled windows/x64, no filter | yes |
| Quiver | linux-x64 | v1.1.2 (verified, stable, pinned) | `Mega-Man-7-Recomp-v1.1.2-Linux-x64.tar.xz` | labelled linux/x64, no filter | yes |

Checksums in both catalogs match the release's `SHA256SUMS`. These rows are
from catalog data and the launchers' source. Neither launcher was run to
install the game.

### Open fix: RecompLauncher's Linux selector

v1.1.1 shipped Linux as `Mega-Man-7-Recomp-v1.1.1-Linux-x64.zip`; from v1.1.2 it
is a `.tar.xz`, and the catalog was not updated. With the live pattern, the
launcher's `pick()` finds no Linux build in v1.1.2, so Linux players install
v1.1.1 (its `.zip` still matches) and are not offered v1.1.2. Windows is
unaffected. The catalog's own record agrees: its `files` for v1.1.2 list only
the Windows download, where Yoshi's Safari's list both. The fix is in
RecompLauncher's catalog, not in this repo:

- Catalog: `https://recomplauncher.com/pc-catalog.json`
- Entry: `mm7recomp`
- Field: `assets.linux`
- Old: `Mega-Man-7-Recomp-*-Linux-x64.zip`
- New: `Mega-Man-7-Recomp-*-Linux-x64.tar.xz`

Until then, `release/launcher_selectors.json` holds the new value (what the
release really ships), and the CI live comparison reports this one mismatch.
When the catalog changes, the live comparison passes and this section goes.
