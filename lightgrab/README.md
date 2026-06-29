# PSX LightGrab

Grab the lighting and environment from PSX game scenes and use it as a
Blender world / HDRI. You navigate the game in **DuckStation** (savestates,
rewind, frame advance = your timeline), take screenshots at the angles you
want, and this tool turns those LDR frames into a pseudo-HDR equirectangular
environment map plus a ready-to-run Blender setup script.

Works on captured frames only — no ROM/BIOS parsing — so it's actually
emulator-agnostic (PCSX2, mGBA, Dolphin screenshots all work the same way).

---

## What is psx2blend and why does this exist

PSX games have atmosphere that is almost impossible to reproduce from scratch.
The dithered gradients, the vertex-color key lights, the way fog sits in a
corridor — that quality comes from severe hardware constraints that forced
artists to make every color decision count. Recreating that look in Blender
manually takes hours and still feels approximate.

This project steals it instead.

**psx2blend** is a two-part pipeline:

1. **DuckStation** (this repo — forked from
   [scurest's 3D-screenshot branch](https://github.com/stenzek/duckstation))
   serves as the capture tool. Its freecam, PGXP geometry correction, and
   3D-screenshot feature let you export actual PSX scene geometry as OBJ/MTL
   with textures and vertex colors intact.

2. **LightGrab** (this directory — `lightgrab/`) is the post-processing step.
   It takes whatever you captured — 2D screenshots, 3D-screenshot OBJ bakes,
   or texture dumps — and produces a pseudo-HDR equirectangular map that
   Blender's World shader can use for image-based lighting, with a one-click
   setup script.

### Philosophy

**DuckStation is the timeline, not a dependency.**
We don't parse ROMs, hook into emulator internals, or require any specific
emulator at all. DuckStation's existing save states, rewind, and frame-advance
already give you frame-perfect scrubbing to the exact scene you want. We treat
that as solved and build on top of it — you navigate the game, we process what
the screen shows.

**Fabricated HDR, honest about it.**
PSX hardware is strictly 8-bit LDR. The "HDR" in the output is an inverse
Reinhard inflation curve applied to the linearized pixels, with a secondary
boost on the brightest connected blob (sun, lamp, fog glow) so Blender gets
a usable key light. It lights scenes convincingly and preserves the original
palette, but it is not physically measured luminance. The README calls this out
explicitly rather than pretending otherwise.

**The OBJ path is better than the screenshot path.**
Stitching 2D screenshots has seams, FOV guesswork, and missing coverage.
The 3D screenshot exports real geometry — you can drop a panoramic camera
anywhere inside the scene, not just where the game camera stood, and render
a seam-free equirect at any resolution. The screenshot path exists for games
with fixed cameras (survival horror, racing) or when you want a result in
under a minute without opening Blender.

### Our changes to DuckStation

This fork tracks scurest's `feature/3d-screenshot` branch, which adds:

- **Freecam** — fly anywhere inside the scene independent of game logic.
- **3D screenshot** — dumps OBJ + MTL + textures from the current VRAM/geometry
  state. Respects PGXP geometry correction for cleaner meshes.
- **Packed texture mode** — packs all textures into a single atlas PNG for
  easier Blender import.
- **fpng** — faster PNG writing for the texture dump.

Our Phase 2 additions on top of that:

- **JSON metadata sidecar** — every 3D screenshot also writes
  `shot_<timestamp>.json` with the game title, freecam position, and a
  GTE-derived horizontal FOV (`hfov = 2 × atan(160 / H)`, where H is the GTE
  projection-plane register). LightGrab reads this sidecar to pre-fill Shot
  fields automatically — no more hand-entering FOV guesses.
- **OBJ object groups** — polygons are grouped by texture page (`g tp_<x>_<y>`)
  so Blender's outliner shows per-tpage objects you can hide, isolate, or export
  individually. Untextured polys land in `g untextured`.

We have not modified the emulator core, renderer, or any game-compatibility
paths. All additions are in the freecam and 3D-screenshot subsystems.

---

## Honest caveat

PSX hardware never rendered HDR. The dynamic range in the output is
**fabricated** (inverse tonemapping + a boost on the brightest blob so Blender
gets a key light). It lights scenes convincingly and nails the palette, but
it's not physically measured luminance.

## Install (v3)

```
pip install numpy opencv-python Pillow
python3 psx_lightgrab.py --doctor    # diagnoses missing pieces with exact fixes
python3 psx_lightgrab.py             # GUI
```

Common Linux gotchas the doctor will catch: `sudo apt install python3-tk
python3-pil.imagetk`. The CLI modes (`--cli`, `--boost`) work without Tk.

## What's new in v3

- **Auto-crop borders** toggle: strips the black emulator-padding bars
  per shot automatically (on by default).
- **HUD removal**: click the shot thumbnail on a HUD pixel to sample its
  color (health bars, timers, PRESS START); matching pixels get inpainted
  before projection. Clear the hex box to disable.
- **`--doctor`**: environment diagnosis with copy-paste fixes.
- **`--boost in.exr --out name`**: pseudo-HDR pass for any existing render —
  the post step for the Blender OBJ workflow below.
- **`blender_psx_bake.py`**: the OBJ path (see below).

## What's new in Phase 2

- **Auto-import from JSON sidecar**: drop a sidecar-bearing OBJ into the watch
  folder (or pass it to `--boost`) and LightGrab pre-fills yaw, pitch, and HFOV
  from the DuckStation capture metadata automatically via `shot_from_sidecar()`.
  Fields stay editable if you want to override.
- **SH9 export**: every HDR export now writes a sibling `<name>_sh9.json`
  containing 9 L2 spherical harmonic coefficients (Ramamoorthi 2001 normalized
  basis). Paste into a PBR renderer or Blender shader for diffuse IBL without
  the full equirect texture lookup. The `--boost` CLI reports the path.
- **Additive material emission boost** (`blender_psx_bake.py`): materials whose
  MTL name starts with `B+F,` (PSX full-additive blend — fire, explosions, glows)
  get 4× emission strength instead of the standard 2×. On PSX hardware these
  polys are pure light sources (destination + source, clamped); boosting them
  gives Blender accurate key lights from in-scene fire and lamps.
  Quarter-additive (`B+F/4,`) gets 2×. Average and subtractive modes are
  unaffected.
- **Texture alpha reconnected** (`blender_psx_bake.py`): the node graph now adds
  `MixShader(Transparent → Emission, factor = tex_alpha)` for every textured
  material, so sprite cutouts (characters, UI, decals) no longer bleed opaque
  rectangles into the panorama bake.
- **`--camera-pos X Y Z`** (`blender_psx_bake.py`): set the panorama camera
  position from the command line without opening Blender interactively. Useful
  for headless batch workflows where the cursor position isn't meaningful.

## The OBJ path (best quality)

For real 1:1 geometry, build this fork (or grab a release binary when
available): enable PGXP Geometry Correction, use the freecam to zoom out,
take a 3D screenshot (exports OBJ/MTL + textures + JSON sidecar). Then either:

```
blender --background --python blender_psx_bake.py -- \
    --obj shot.obj --out pano.exr --size 2048 [--camera-pos X Y Z]
python3 psx_lightgrab.py --boost pano.exr --out final
# writes: final.hdr, final.exr, final_preview.png, final_sh9.json
```

or interactively: import the OBJ in Blender, place the 3D cursor where you
want to stand, run blender_psx_bake.py from the Scripting tab. The script
converts materials to PS1-accurate emission (texture × vertex_color × 2 —
that doubling is the PS1 lighting model; additive-blend materials get an extra
2–4× boost since they are light sources), reconnects texture alpha for correct
sprite cutouts, drops an equirectangular camera at the cursor, and renders a
float EXR with zero bounces. The boost step then inflates fire/lamps into
proper key lights and writes an `_sh9.json` alongside the HDR. No stitching,
no seams, and you can grab the lighting from anywhere inside the scene, not
just where the game camera stood.

## Workflow

1. **Navigate in DuckStation.** Load your ROM. Use save states
   (`F1`–`F8` style hotkeys), rewind, and frame advance to land on the exact
   scene/mission moment you want. This replaces building a custom
   ROM-timeline GUI — DuckStation already is one.
2. **Capture.** Point the in-game camera around and hit the screenshot
   hotkey (default `F10`). Where the camera goes:
   - **Free/rotatable camera** (e.g. lots of 3D platformers): grab Front,
     Right, Back, Left, plus Up/Down if possible → best panoramas.
   - **Fixed camera** (survival horror, racing): grab one shot and use
     **Gradient mode** — it reads the screenshot's vertical color structure
     (sky → ground) and sweeps it around the sphere. You lose detail but keep
     the palette and light-from-above behavior, which is most of what IBL
     gives you.
   - Some games have **freecam cheats/patches** (check DuckStation's
     built-in patch list or GameHacking-style cheat DBs) — those make full
     coverage easy.
3. **Ingest.** In LightGrab, `Add screenshots…` or `Watch folder…` pointed at
   DuckStation's screenshots directory — new shots appear automatically as
   you take them.
4. **Tag.** Select each shot, click Front/Right/Back/Left/Up/Down (or type
   exact yaw/pitch). Set HFOV to roughly match the game (most PSX games sit
   around 50–70°; if straight lines look bent in the panorama seams, nudge it).
5. **Build.** Live preview shows the equirect. Tune:
   - **De-dither** — melts the PSX checkerboard pattern (recommended on).
   - **HDR strength** — how hard highlights are inflated.
   - **Sun boost** — extra multiplier on the brightest blob (sun, lamp,
     fog glow) so it acts as a key light. Set to 1 to disable.
   - **Exposure** — global gain.
6. **Export.** You get:
   - `name.hdr` (Radiance) and `name.exr` — drop either into Blender
   - `name_preview.png` — tonemapped preview
   - `name_sh9.json` — 9 L2 spherical harmonic coefficients for diffuse IBL
     (paste into a PBR renderer or Blender shader node group)
   - `name_blender_setup.py` — run in Blender's Scripting tab (or
     `blender --python name_blender_setup.py`) to wire the map into the World
     shader with a Mapping node for rotation. It defaults to **Closest**
     interpolation so the map stays crunchy-PSX; flip to Linear in the
     Environment Texture node if you want it smooth.

## Headless / batch

Save a project in the GUI, then:

```
python3 psx_lightgrab.py --cli myproject.json --out level3_sunset
python3 psx_lightgrab.py --cli myproject.json --gradient shot.png --out level3_vibe
```

## Tips

- In Blender, if you only want the *lighting* and not the visible blurry
  backdrop: split the World shader into two Background nodes via a Light Path
  node ("Is Camera Ray") — grabbed map drives lighting, anything you like
  drives the visible background.
- Disable DuckStation's enhancements (internal resolution upscale is fine;
  avoid PGXP texture correction artifacts and any post-processing shaders)
  so captures stay faithful.
- If a game stores its sky as an actual skybox texture, DuckStation's
  texture-dumping feature can hand you the raw asset directly — sometimes
  that's cleaner than stitching. LightGrab can ingest those dumps as shots too.
