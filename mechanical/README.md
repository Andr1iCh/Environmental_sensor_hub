# SIMPLE SNAP enclosure

<table>
  <tr>
    <td><img src="images/case-closed.png" width="360" alt="Closed enclosure showing the lid engraving, ventilation and port openings"></td>
    <td><img src="images/case-open.png" width="360" alt="Enclosure with the lid removed showing the mounting posts, divider and KY-004 backing"></td>
  </tr>
</table>

130 × 106 × 40.2 mm PLA enclosure for Raspberry Pi 5 with Active Cooler, the Carrier PCB and sensor modules. The eight base pilots and two KY-004 backing pilots are Ø1.9 mm for M2 screws. The KY-004 mounting centers sit 1.2 mm lower than on the printed prototype.

- [Enclosure assembly (STEP)](cad/SIMPLE_SNAP_ENCLOSURE_ASSEMBLY.step)
- [Individual STEP files](cad/)
- [STL files and print settings](print/README.md)
- [Project BOM](../docs/BOM.xlsx)

## Assembly

1. Remove base supports around the microSD opening and front catch. Check that the inserts and pusher roots fit.
2. Fit the Pi SHORT pusher, then mount the Pi with its Active Cooler using four M2×6 screws. Mount the Carrier with four more.
3. Fasten KY-004 to its backing with two M2×6 screws before sliding it into the base. Fit the RGB partition and KY SHORT pusher. Route the nine J5 female-to-female leads according to the schematic, clear of the lid and catches.
4. Check that both switches are released at rest and return after a light press. Try NOMINAL and then LONG only if SHORT cannot actuate the switch.
5. Close all four snap catches by hand. Remove the KY pusher before lifting out the Carrier.

## Regenerate

From `mechanical/` on Windows with Python 3.14:

```powershell
py -3.14 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r src/requirements-lock.txt
.\.venv\Scripts\python.exe -B src/regenerate.py --output generated
.\.venv\Scripts\python.exe -B src/verify.py --generated generated
```

The generator uses [build123d source](src/design.py) and the locally installed Segoe UI Semibold font for the lid engraving. The font must match the SHA256 in [the input configuration](src/config/mechanical_inputs.json). Use `--font-file` to specify its path if needed. Exports are written to `generated/`.
