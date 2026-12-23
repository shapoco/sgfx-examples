# Exports cat.blend to cat.glb: the mesh with its skin and texture, and one
# glTF animation per NLA track (the IK of the legs is baked into the bones).
#
#   blender -b cat.blend --python export_glb.py
#
# A motion added in Blender needs a track of its own in the NLA editor, named
# as the animation is to be called; the controls (root, ik_*) are not exported.

import os

import bpy

out = os.path.join(os.path.dirname(bpy.data.filepath), "cat.glb")
rig = bpy.data.objects["cat_rig"]
# The exporter plays the tracks one at a time; the action being edited would
# play over each of them
muted = [t.mute for t in rig.animation_data.nla_tracks]
action = rig.animation_data.action
rig.animation_data.action = None
for t in rig.animation_data.nla_tracks:
    t.mute = False
bpy.ops.export_scene.gltf(
    filepath=out, export_format="GLB", export_yup=True,
    export_texcoords=True, export_normals=True, export_tangents=False,
    export_materials="EXPORT", export_image_format="AUTO",
    export_skins=True, export_def_bones=True, export_all_influences=False,
    export_morph=False, export_apply=False,
    export_animations=True, export_animation_mode="NLA_TRACKS",
    export_force_sampling=True, export_frame_range=False,
    export_optimize_animation_size=True, export_anim_slide_to_zero=True,
    export_reset_pose_bones=True, export_cameras=False, export_lights=False)
for t, m in zip(rig.animation_data.nla_tracks, muted):
    t.mute = m
rig.animation_data.action = action
print("wrote", out)
