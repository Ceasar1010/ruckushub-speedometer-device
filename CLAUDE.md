# RuckusHub Speedometer device

A hardware GPS speedometer for motorcycles and scooters: Waveshare
ESP32-S3-Touch-AMOLED-1.43 + Beitian BE-880 GPS (u-blox M10, needs 5 V) + 1000 mAh LiPo, in a 3D-printed case.
Part of the RuckusHub ecosystem (https://ruckushub.me, repo `Ceasar1010/ruckushub`).

**Read `NOTES.md` first.** It holds every decision so far, the approved interface spec,
the case plan, the ride/RuckusHub plan and the checklist of measurements still needed.

## Working with the owner

- The owner is not a developer. Explain in plain words; give click-by-click steps for
  anything done in a program or website (Arduino IDE, OpenSCAD, GitHub).
- Keep `NOTES.md` up to date when a decision changes or a measurement arrives. It is how
  the next session (here, in a CAD tool, or anywhere else) picks up the project.

## Files

- `simulator.html`: the **approved interface**. Keep this design. Firmware must match it
  (layout, colours, fonts, settings screen behaviour). Open in a browser to try it.
- `case/case.scad`: the case, OpenSCAD, every size a named number at the top. Board sizes
  are **placeholders** until measured; don't present it as ready to print until then.
  Render previews headless with `xvfb-run -a openscad -o out.png -D 'part="exploded"' -D upright=true case.scad`.
- `docs/specs/`: the makers' drawings, pinouts and spec tables (board and GPS), as
  photographed from the listings. NOTES.md "Hardware specs" has them typed out.
- `firmware/speedometer/`: **the release firmware** (Arduino). `firmware/01_..05_*`: the bench
  tests it grew from. `firmware/tools/make_aa_fonts.py`: makes `aa_fonts.h`.
- `docs/build-guide/build-guide.html` → `docs/RuckusHub-Speedometer-Build-Guide-*.pdf`
  (print with Chromium/Playwright, Letter). Keep it in step with features.

## Branches

Work on **`develop`**. `release/*` branches are frozen pre-releases; `main` holds official
releases. See `RELEASES.md` before cutting a release.

## Rules

- Never guess board pin numbers or dimensions and present them as fact. Mark guesses as
  placeholders and ask for the Waveshare wiki details or measurements.
- Rides go straight to RuckusHub over Wi-Fi (`net.cpp`, linked with a code at ruckushub.me/link;
  owner's decision 30 Nov 2026). RuckusHub stores speed and elevation only, never the route;
  the device doesn't record the position either. Keep it that way.
- Changes to the RuckusHub site or phone app happen in the `Ceasar1010/ruckushub` repo and
  follow its own CLAUDE.md (every push to its `main` deploys the live site).
- Safety: LiPo heat and charging limits, mechanical mounts on bikes, ASA/PETG not PLA.
