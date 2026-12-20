# Display diagnostics

Measure what SteamVR actually puts on the panels and compare it with the driver's display model.

## Tools

| Command | Root | Purpose |
|---|---|---|
| `vp2-vrdump [GRID]` | no | Dump props, projection, eye-to-head and a GRID×GRID distortion table as JSON (default 17). |
| `vp2-vsync` | no | `Prop_DisplayFrequency_Float` vs. observed vsync and compositor frame rate. |
| `vp2-overlay PATTERN` | no | Head-locked stereo overlay at 1000 m: `probe`, `maddox-r`, `maddox-l`, `target`. |
| `vp2-capture OUT.png [CARD]` | yes | One scanout frame of the HMD CRTC via KMS (plus a desktop control frame). |
| `vp2-measure STATE.json OUT.png` | no | Locate `probe` dots, compare with the model, fit the compositor's tangent mapping. |

Build: `nix build .#diag`.

## Panel placement check

```sh
vp2-vrdump 129 > state.json
vp2-overlay probe &          # HMD must be awake: wear it or cover the proximity sensor
sudo vp2-capture capture.png
vp2-measure state.json capture.png
kill %1
```

Expected for a correct driver:

- Residuals well under 1 px.
- Fitted `tan_right` at u=0/1 equals driver `l`/`r`.
- Fitted `tan_up` at v=0/1 equals driver `-bottom`/`-top`.

## Conventions (measured on scanout)

| Quantity | Convention |
|---|---|
| Panel UV (ComputeDistortion input) | v = 0 at the top row |
| Render UV (ComputeDistortion output) | v = 1 at the top |
| Raw projection top/bottom | downward-positive tangents: `tan_up = -bottom + v * (bottom - top)` |

## Subjective tests

- `maddox-r`: ruler to the left eye, dot to the right eye. Dot offset from the ruler origin = vertical/horizontal misalignment between eyes plus the viewer's own phoria.
- `maddox-l`: mirror of `maddox-r`; should read as its exact inverse.
- `target`: rings at 2/5/9°; should look round.

## Caveats

- `vp2-capture` reads through VAAPI. Importing scanout buffers through Vulkan instead returned black frames and caused desktop flicker.
- Only one overlay can hold the `vivepro2.diag` key; stop the previous `vp2-overlay` first.
