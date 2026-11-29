# Print SIMPLE SNAP

PLA, 0.4 mm nozzle, 0.2 mm layer, 3 perimeters, 20% gyroid, millimetres and 100% scale. Keep the supplied STL orientation and Z0; the lid prints engraved face down and pushers print flat. No special 3MF, blockers or diagnostic G-code is needed.

| STL | Print quantity | Supports |
|---|---:|---|
| `base.stl` | 1 | Ordinary automatic supports everywhere |
| `lid.stl` | 1 | None |
| `KY_backing.stl` | 1 | None |
| `RGB_partition.stl` | 1 | None; opaque black PLA |
| `power_button_SHORT.stl` | 1 | None |
| `power_button_NOMINAL.stl` | 1 | None |
| `power_button_LONG.stl` | 1 | None |
| `KY_button_SHORT.stl` | 1 | None |
| `KY_button_NOMINAL.stl` | 1 | None |
| `KY_button_LONG.stl` | 1 | None |

Remove supports from the microSD arch and front catch opening; inspect functional edges and clear burrs. Print all ten for initial fitting, then install just one pusher per button: six printed parts in the assembly. Use SHORT first, then NOMINAL/LONG only after checking clearance and release. See [assembly and limits](../README.md).

Audited generic-profile estimates: base about 10 h 54 min, lid 5 h 23 min, inserts 27–32 min each, pushers about 4 min each. The ten-part set totals about 18 hours when estimated as separate jobs; actual time depends on the printer and batching.
