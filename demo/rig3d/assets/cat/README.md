# The cat of rig3d

A low-poly cat with a skeleton and seven motions, made in Blender (saved by 5.1: Blender 4 cannot
open `cat.blend`).

| File | |
|---|---|
| `cat.blend` | The source: mesh, UVs, rig and motions. Edit it in Blender |
| `cat.png` | The texture, 256 x 128. Edit it in a paint program |
| `cat.glb` | What the converter reads: exported from `cat.blend` by `export_glb.py` |
| `export_glb.py` | `blender -b cat.blend --python export_glb.py` (Blender 5.1) |
| `make_cat.py` | The script that generated the first `cat.blend` and `cat.png`, since edited by hand. It refuses to overwrite them without `--force`: after an edit by hand they are the sources, and the script only documents how they were made |

## Model

One unit is one meter. In Blender the cat stands on z = 0 at the origin and faces -Y;
in the glTF file it faces +Z with +Y up. 284 triangles, 144 vertices (154 in the glTF
file, where the seam of the face splits some), smooth shaded, one material with the
texture.

The mesh is one welded surface: the legs, the ears and the tail grow out of faces of
the body. Keep it that way; the renderer does not split triangles that intersect.

## Texture

The left 192 columns hold the cat seen from its side (240 pixels per meter, the nose
to the left). Both halves of the cat are mapped to it, and so are the faces seen edge
on from the side (the back, the belly, the fronts of the legs), which take the colors
along the outline. The top right 64 x 64 pixels hold the face seen from the front,
with the insides of the ears above it. The 64 x 64 pixels below the face are free.

## Rig

21 deforming bones, at most two per vertex:

```
hips ─ spine ─ chest ─ neck ─ head
  │              └ upperarm.L/R ─ forearm.L/R ─ paw.L/R
  ├ thigh.L/R ─ shin.L/R ─ foot.L/R
  └ tail1 ─ tail2 ─ tail3 ─ tail4
```

`.L` is the cat's left (+X in Blender). Every bone lies in a plane x = const with its
local X axis along +X, so rotation X bends it in the cat's sagittal plane.

Controls that are not exported: `root`, and one `ik_*` bone per leg at the ankle
(`ik_hind.L`, `ik_front.R`, ...). Moving a control places the ankle (IK over the two
upper bones of the leg, which bend in their plane only), and turning it turns the paw.
The exporter bakes this into rotations of the leg bones.

The keys of a control's location are in the control's own axes. Turning a control in
edit mode turns the motions it carries with it: after the hind legs were reshaped, the
location keys of `ik_hind.L/R` were converted from the old direction of those bones
(along the old foot, 28 degrees from the vertical) to the new one so the ankles move as
before.

## Motions

24 frames per second. All motions are in place: the application moves the cat.

| Name | Frames | Loop | |
|---|---|---|---|
| `idle` | 0..96 | yes | Standing, looking about, the tail swaying |
| `walk` | 0..24 | yes | One cycle; the feet travel 0.15 m on the ground, 0.23 m per cycle |
| `run` | 0..12 | yes | A gallop; 0.17 to 0.20 m on the ground, about 0.6 m per cycle |
| `jump` | 0..14 | no | Crouches (frame 5), pushes off (8) and ends nose up in the air |
| `air` | 0..24 | yes | In the air, level, the legs paddling a little |
| `land` | 0..14 | no | From the air, nose down: front paws (3), hind paws (6), up again |
| `drop` | 0..12 | no | Reaches down over an edge (5), pushes off (8) and ends nose down in the air |

A motion is an action on its own NLA track, muted so that only the action being
edited shows; `export_glb.py` exports one glTF animation per track, named after the
track. A loop's last frame repeats its first. There is no motion for turning on the
spot.

The thighs have an IK limit (`thigh.L/R`, rotation X from -66 to +120 degrees: at
most 100 degrees forward of straight down). Without it the gallop's gathering folded
the hind legs until the knees came out above the back; with it the hind legs stay a
little short of their targets there, and a hind paw dips 2 mm into the ground at the
end of its swing.

Rough spots left as they are: the thighs cut into the belly where the gallop gathers,
the feet miss their targets by up to 2 cm in `land`, and a paw goes below the ground
in `drop` (it reaches over the edge the cat stands on).
