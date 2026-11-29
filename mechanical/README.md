# Environmental Sensor Hub — SIMPLE SNAP

Minimal PLA enclosure for Raspberry Pi 5 with Active Cooler, the project Carrier PCB and environmental sensor modules. The enclosure measures 130 × 106 × 40.2 mm, a flat roof, four integrated lid catches, two removable inserts and interchangeable button pushers. The engineering status remains **READY WITH WARNINGS for a demonstrator prototype**; physical button, snap-life and temperature tests remain necessary.

## Files

```text
src/             build123d source, configuration, pinned dependencies and release reference hashes
cad/             final mechanical assembly and 10 individual manufacturing STEP files
cad/private/     local editable Fusion project and full electronics assembly; ignored by Git
print/stl/       exactly 10 approved production STL files in printing orientation
print/README.md  settings, parts and quantities
```

Open [the complete mechanical assembly](cad/SIMPLE_SNAP_ENCLOSURE_ASSEMBLY.step) to inspect all six installed printed parts, including both NOMINAL pushers. Its lid uses an approximate elastically seated pose; manufacturing STL files contain the stress-free catches. Individual STEP files use assembly coordinates; STL files use millimetres, printing orientation and Z0.

## Regenerate

From `mechanical/`, using Windows x64 and Python 3.14:

```powershell
py -3.14 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r src/requirements-lock.txt
.\.venv\Scripts\python.exe -B src/regenerate.py --output generated
.\.venv\Scripts\python.exe -B src/verify.py --generated generated
```

The lock records the tested build123d 0.13.0 / NumPy 2.5.4 Windows environment. The short `src/requirements.txt` lists direct dependencies. The generator needs a locally licensed Segoe UI Semibold `seguisb.ttf` matching the SHA256 in `src/config/mechanical_inputs.json`; it uses the Windows Fonts location by default. Supply another location with `--font-file path/to/seguisb.ttf`. No font binary is distributed and no fallback changes the approved engraving. Ready-made STEP/STL files need no font.

No third-party STEP files, old revisions or BRep caches are needed to generate the enclosure. Configuration contains only the required mounting coordinates. Edit `P`, `STATIONS` and the relevant dimensions in `src/design.py`, the mounting configuration in `src/config/`, and lettering parameters in `src/roof_graphics.py`. These are the actual modelling inputs, not a promise that all dimensions can be changed independently. Changed geometry needs a new clearance/print audit; `verify.py` intentionally rejects changes to the release reference. Exports go to `generated/` and never replace the approved files automatically.

## Print and assemble

PLA, 0.4 mm nozzle, 0.2 mm layers, 3 perimeters, 20% gyroid, 100% scale. Use ordinary automatic supports only for `base.stl`; the other nine files need none in the audited setup. Keep the supplied orientation. Print one of every STL for initial selection: ten parts printed, six installed. See [print details](print/README.md).

1. Remove base supports near microSD and the front catch; test insert and pusher-root fits before installing electronics.
2. Fit the Pi SHORT pusher, then Pi with its factory-mounted Active Cooler; use four M2×6 screws.
3. Install Carrier with its modules using four M2×6 screws. Mount KY-004 to its removable backing with two M2×6 screws, then insert the backing and opaque black RGB partition.
4. Fit the KY SHORT pusher and route all nine J5 Female–Female wires clear of the lid/catches. Follow the electrical schematic, not the geometric cable-routing example.
5. Check positive switch clearance, the electrically released state and full return. Select SHORT, then NOMINAL, then LONG only if needed; press lightly to the first event, never force a switch to the enclosure stop.
6. Close all four catches by hand and test opening on a table. Loose pushers can fall out if the open base is inverted. Remove the KY pusher before lifting Carrier out.

The only enclosure fasteners are **10 M2×6 screws**: Pi 4, Carrier 4, KY-004 2. No closure/pusher screws, separate nuts, threaded inserts or metal standoffs are required. Keep the cooler's factory clips. The consolidated purchasing/component list is [the project BOM](../docs/BOM.xlsx); its original electronic rows are retained. The switch stop is not a qualified force limiter, and nominally flush CAD outlines do not certify a real printer's seam alignment.

## Publication

Public files contain only project-created enclosure geometry. Full electronics STEP and the linked Fusion archive are local-only in `cad/private/`; they contain third-party modules with unconfirmed redistribution rights. They are not required by the mechanical generator. The full STEP exceeds GitHub's ordinary 100 MiB file limit; ignoring it also avoids a size failure, but LFS/Releases do not resolve redistribution rights.

The complete previous workspace and final engineering evidence are retained in an external local backup, not in Git. A complete repeat of the original electronics collision audit still requires those private source models. The project owner must choose a license for their own code/design separately.
