# Branches and releases

| Branch | What it's for |
| --- | --- |
| `develop` | **Day-to-day work.** All new changes go here first. |
| `release/vX.Y.Z-pre` | A **pre-release**, frozen when it's cut. Only fixes for that pre-release go on it. |
| `main` | **Official releases** only. Each official release is merged here and tagged `vX.Y.Z`. |

Tags: pre-releases `vX.Y.Z-pre.N` (on their release branch), official releases `vX.Y.Z`
(on `main`). Each tag gets a GitHub Release with the build-guide PDF attached; pre-releases
are marked "Pre-release".

## Cutting a release (what Claude or the owner does)

Note: Claude's cloud sessions can push branches but not tags or GitHub Releases, so the
owner creates the tag and release on github.com (Releases → Draft a new release → choose
or type the tag, target the release branch, attach the PDF, tick "Set as a pre-release").

1. Work on `develop` until it's ready; test it on the device.
2. Update `FW_VERSION` in `firmware/speedometer/speedometer.ino`, `CHANGELOG.md`, and the
   build guide (`docs/build-guide/build-guide.html`), then regenerate the PDF.
3. Pre-release: create `release/vX.Y.Z-pre` from `develop`, tag `vX.Y.Z-pre.1`, create a
   GitHub pre-release with the PDF. Fixes: commit on the release branch, tag `-pre.2`, …,
   and merge them back into `develop`.
4. Official: merge the release branch into `main`, tag `vX.Y.Z`, create a GitHub Release.

## Firmware files and the update page (automatic)

GitHub Actions ("Firmware and update page") builds the firmware on every push to `develop`
and when a release is published. It attaches `speedometer-*.bin` files to any release that
doesn't have them yet, and updates the USB update page
(https://ceasar1010.github.io/ruckushub-speedometer-device/): Stable = newest official
release, Beta = newest release including pre-releases, Dev = `develop` now. Nothing to do by
hand. To rerun: Actions tab → "Firmware and update page" → Run workflow.

**What's new** on the update page comes from `CHANGELOG.md` (on `develop`): Dev shows the
"## Unreleased" section, Stable and Beta the "## vX.Y.Z…" section for their version. So:
every change on develop gets a line under Unreleased, and cutting a release renames that
section to the version (as for v1.1.0-pre.1).

## Releases so far

- **v0.1.0-pre.1** (29 Nov 2026): first pre-release, published:
  https://github.com/Ceasar1010/ruckushub-speedometer-device/releases/tag/v0.1.0-pre.1
  See `CHANGELOG.md`.
- **v0.2.0-pre.1**: prepared on `release/v0.2.0-pre` but never published; it became v1.0.0.
- **v1.0.0** (30 Nov 2026): first official release (`main`, Stable on the update page):
  Speed Test layout, info screens, honest battery %, USB update page. See `CHANGELOG.md`.
- **v1.1.0-pre.1** (30 Nov 2026): pre-release (Beta): ride recording, Wi-Fi, RuckusHub
  linking and upload, Bike, Auto off, Night theme. Branch `release/v1.1.0-pre`.
- **v1.1.0** (22 Dec 2026): official release (`main`, Stable): v1.1.0-pre.1 plus the network
  name (RuckusHub-Speedo-XXXX), the BOOT/RST flex-tab case and the Wi-Fi set-up fixes.
