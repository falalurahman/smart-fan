# Hardware

PCB design files. Put the KiCad project in `hardware/kicad/`:

```
hardware/kicad/<project>.kicad_pro
hardware/kicad/<project>.kicad_sch
hardware/kicad/<project>.kicad_pcb
```

Only those three files (plus any project-specific symbol/footprint libraries)
belong in git. KiCad backups (`*-backups/`), `fp-info-cache`, `*.kicad_prl`,
autosave and lock files are ignored by the root `.gitignore`.

Exported fabrication files (Gerbers, BOM, pick-and-place) can go in
`hardware/fab/<revision>/` when you order boards.

In this project the Gerbers for the boards ordered so far are in
`hardware/fab/gerbers/`.
