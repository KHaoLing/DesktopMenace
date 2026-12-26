# Credits & provenance

Desktop Menace uses procedural cat geometry and animation. `live_rig.h` and `pose.h` implement the current runtime model. The historical sprite generators and generated assets were removed in v1.5. No external cat sprites or model files are loaded by the runtime.

## Inspiration

- [Oneko](https://github.com/Sky-creates/Oneko) — desktop-cat concept and behavior reference (MIT).
- [Goose](https://github.com/RealEmmettS/goose) — procedural locomotion and desktop rendering architecture reference (PolyForm Noncommercial 1.0.0).

References are acknowledgments, not a claim of affiliation or an authorization to copy code. The current source is presented for the project owner's review; the owner should verify the provenance of all earlier contributions and confirm the distribution license before publishing. No license grant is made by this file.

## Build-time dependencies

- [Python](https://www.python.org/), [LLVM](https://llvm.org/)

These are separately obtained build tools, not bundled Python libraries in the released executable. The program uses the public Windows system APIs.
