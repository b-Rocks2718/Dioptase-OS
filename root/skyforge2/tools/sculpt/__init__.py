"""Procedural sculpting, animation, skin painting, and .fig binary packing for SKYFORGE 2."""

from .math3d import (
    vec3, normalize, rot_x, rot_y, rot_z, euler_xyz, rot_axis, basis_from_dir,
    smoothstep, ease, value_noise3, fbm3, voronoi3,
)
from .mesh import (
    Mesh, TRI_BOTH, TRI_CLEAR, TRI_GLASS, TRI_SHINY, compute_vertex_normals,
    hull_mesh, stone, box, chamfer_box, wedge, slab, rod, loft, loft_path,
    revolve, cloth_grid, wheel_mesh, quad_strip,
)
from .rig import (
    Bone, TagDef, Skeleton, AnimDef,
    blend_poses, sample_keyframes, add_pose_offset, add_breath, add_lag, add_tremble,
)
from .pack import (
    Figure, LampDef, PartDef, load_fig,
    FIG_MAGIC, FIG_VERSION, ANIM_LOOP, FIG_PARTS_EXPLICIT,
    LAMP_HEAD, LAMP_FOG, LAMP_ROOF, LAMP_TAIL, LAMP_BRAKE,
    LAMP_BLINK, LAMP_REVERSE, LAMP_BEACON, LAMP_CABIN,
    rgb_to_0bgr,
)
from .normals import write_normals_header, quantize_normals, NORMALS_F64, NORMALS_I16
from .render import render_pose, render_sheet, render_bird_sheet, render_film
