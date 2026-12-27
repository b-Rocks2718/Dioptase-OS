"""Skeleton hierarchy, linear-blend skinning, tag tracking, and pose/animation builders.

A figure is posed via a tree of named bones with resting pivot positions. Each animation
frame is baked directly into world-space vertex positions, outward normals, and tag
spots for the vertex-morphing .fig format.
"""

import math
import numpy as np
from .math3d import vec3, normalize, euler_xyz, ease


class Bone:
  """One joint in a resting skeleton tree."""

  def __init__(self, name, parent=None, pos=(0.0, 0.0, 0.0)):
    """Create a bone joint at rest position `pos` under `parent`."""
    self.name = name
    self.parent = parent
    self.pos = vec3(pos)


class TagDef:
  """A named point and facing direction bound to a bone."""

  def __init__(self, name, bone, pos, direction=(1.0, 0.0, 0.0)):
    """Attach a named spot tag to `bone` at rest position `pos` pointing along `direction`."""
    self.name = name
    self.bone = bone
    self.pos = vec3(pos)
    self.direction = normalize(vec3(direction))


class Skeleton:
  """Tree of bones that computes forward kinematics and skins a Mesh per pose."""

  def __init__(self):
    """Initialize a skeleton containing only the root bone at the origin."""
    self.bones = {}
    self.order = []
    self.add("root", None, (0.0, 0.0, 0.0))

  def add(self, name, parent="root", pos=(0.0, 0.0, 0.0)):
    """Add a bone at its resting world position under parent."""
    if name in self.bones:
      self.bones[name].parent = parent
      self.bones[name].pos = vec3(pos)
      return self
    self.bones[name] = Bone(name, parent, pos)
    self.order.append(name)
    return self

  def add_mirror(self, name_l, parent="root", pos=(0.0, 0.2, 0.5)):
    """Add a left bone (name_l) and its y-mirrored right twin automatically."""
    self.add(name_l, parent, pos)
    name_r = name_l[:-2] + "_r" if name_l.endswith("_l") else name_l + "_r"
    parent_r = parent
    if parent and parent.endswith("_l"):
      parent_r = parent[:-2] + "_r"
    self.add(name_r, parent_r, (pos[0], -pos[1], pos[2]))
    return self

  def compute_transforms(self, pose):
    """Return {bone_name: (R_3x3, world_origin, rest_origin)} for a pose dict.

    Pose dict keys:
      bone_name: (rx, ry, rz) local rotation in degrees
      bone_name + '.pos': (dx, dy, dz) local translation in metres
      'root_pos': (dx, dy, dz) global root shift in metres
      'root_rot': (rx, ry, rz) global root rotation in degrees
      'scale': float or (sx, sy, sz) applied around root
    """
    pose = pose or {}
    xforms = {}
    for name in self.order:
      b = self.bones[name]
      if name == "root":
        r_ang = pose.get("root_rot", pose.get("root", (0.0, 0.0, 0.0)))
        t_off = vec3(pose.get("root_pos", pose.get("root.pos", (0.0, 0.0, 0.0))))
        R = euler_xyz(*r_ang)
        world_p = b.pos + t_off
      else:
        pR, p_world, p_rest = xforms[b.parent]
        rel = b.pos - p_rest
        t_off = vec3(pose.get(name + ".pos", (0.0, 0.0, 0.0)))
        r_ang = pose.get(name, (0.0, 0.0, 0.0))
        R = pR @ euler_xyz(*r_ang)
        world_p = p_world + pR @ (rel + t_off)
      xforms[name] = (R, world_p, b.pos)
    return xforms

  def skin_mesh(self, mesh, pose):
    """Evaluate resting mesh vertices at pose, returning (V, 3) float64 positions."""
    pose = pose or {}
    xforms = self.compute_transforms(pose)
    v_rest = np.array(mesh.verts, dtype=np.float64)
    out = np.zeros_like(v_rest)
    for i, wlist in enumerate(mesh.weights):
      p = v_rest[i]
      acc = np.zeros(3, dtype=np.float64)
      for bname, w in wlist:
        if bname not in xforms:
          bname = "root"
        R, world_p, rest_p = xforms[bname]
        acc += w * (world_p + R @ (p - rest_p))
      out[i] = acc

    scale = pose.get("scale")
    if scale is not None:
      sc = np.array(scale, dtype=np.float64)
      if sc.ndim == 0:
        out *= float(sc)
      else:
        out *= sc.reshape(1, 3)

    deform_fn = pose.get("deform")
    if deform_fn is not None:
      out = np.asarray(deform_fn(out, pose), dtype=np.float64)

    ground_z = pose.get("ground_z")
    if ground_z is not None and len(out) > 0:
      min_z = float(np.min(out[:, 2]))
      out[:, 2] += float(ground_z) - min_z

    return out

  def eval_tags(self, tags, pose):
    """Return list of (pos_vec3, dir_vec3) for each TagDef in pose."""
    pose = pose or {}
    xforms = self.compute_transforms(pose)
    scale = pose.get("scale")
    out = []
    for tag in tags:
      bname = tag.bone if tag.bone in xforms else "root"
      R, world_p, rest_p = xforms[bname]
      p = world_p + R @ (tag.pos - rest_p)
      d = normalize(R @ tag.direction)
      if scale is not None:
        sc = np.array(scale, dtype=np.float64)
        p = p * sc
      out.append((p, d))
    return out


def blend_poses(p0, p1, t):
  """Linearly interpolate two pose dicts at factor t in [0, 1]."""
  keys = set(p0.keys()) | set(p1.keys())
  out = {}
  for k in keys:
    if k in ("deform", "ground_z"):
      out[k] = p1[k] if t >= 0.5 and k in p1 else p0.get(k, p1.get(k))
      continue
    v0 = p0.get(k)
    v1 = p1.get(k)
    if k == "scale":
      a = np.ones(3) if v0 is None else (np.full(3, v0) if np.isscalar(v0) else vec3(v0))
      b = np.ones(3) if v1 is None else (np.full(3, v1) if np.isscalar(v1) else vec3(v1))
      out[k] = tuple(a + (b - a) * t)
    else:
      a = np.zeros(3) if v0 is None else vec3(v0)
      b = np.zeros(3) if v1 is None else vec3(v1)
      out[k] = tuple(a + (b - a) * t)
  return out


def sample_keyframes(keyframes, nframes, loop=False, curve="smooth"):
  """Sample a list of (t_0_to_1, pose_dict[, seg_curve]) into nframes poses.

  For looping animations, frames cover [0, 1) evenly so the last pose glides smoothly
  back to pose 0 without a duplicate end frame.
  """
  if nframes <= 1:
    return [dict(keyframes[0][1])]
  keys = sorted(keyframes, key=lambda x: x[0])
  poses = []
  for f in range(nframes):
    u = f / float(nframes) if loop else f / float(nframes - 1)
    # Locate segment containing u.
    seg_i = 0
    for i in range(len(keys) - 1):
      if u >= keys[i][0]:
        seg_i = i
    k0 = keys[seg_i]
    k1 = keys[min(seg_i + 1, len(keys) - 1)]
    t0, p0 = k0[0], k0[1]
    t1, p1 = k1[0], k1[1]
    seg_curve = k0[2] if len(k0) > 2 else curve
    if t1 <= t0 + 1e-9:
      local_t = 0.0
    else:
      local_t = ease((u - t0) / (t1 - t0), seg_curve)
    poses.append(blend_poses(p0, p1, local_t))
  return poses


def add_pose_offset(pose, key, delta):
  """Add a 3-tuple delta onto an existing pose entry without mutating the original."""
  p = dict(pose)
  cur = vec3(p.get(key, (0.0, 0.0, 0.0)))
  p[key] = tuple(cur + vec3(delta))
  return p


def add_breath(poses, bones_amp, cycles=1):
  """Overlay a smooth cyclic breathing motion onto a list of pose dicts."""
  n = len(poses)
  out = []
  for i, p in enumerate(poses):
    s = math.sin(2.0 * math.pi * cycles * i / max(n, 1))
    np_ = dict(p)
    for k, amp in bones_amp.items():
      cur = vec3(np_.get(k, (0.0, 0.0, 0.0)))
      np_[k] = tuple(cur + vec3(amp) * s)
    out.append(np_)
  return out


def add_lag(poses, dst_bone, src_bone, lag_frames=1, scale=(0.4, 0.4, 0.4), loop=True):
  """Add secondary follow-through on dst_bone driven by src_bone's delayed motion."""
  n = len(poses)
  sc = vec3(scale)
  out = []
  for i, p in enumerate(poses):
    j = (i - lag_frames) % n if loop else max(0, i - lag_frames)
    src = vec3(poses[j].get(src_bone, (0.0, 0.0, 0.0)))
    np_ = dict(p)
    cur = vec3(np_.get(dst_bone, (0.0, 0.0, 0.0)))
    np_[dst_bone] = tuple(cur + src * sc)
    out.append(np_)
  return out


def add_tremble(poses, bone, amp=(0.0, 3.0, 4.0), seed=7):
  """Overlay high-frequency anticipation tremor onto a bone across poses."""
  rng = np.random.default_rng(seed)
  a = vec3(amp)
  out = []
  for i, p in enumerate(poses):
    sign = 1.0 if (i % 2 == 0) else -1.0
    jitter = sign * (0.7 + 0.3 * rng.uniform(0.0, 1.0, size=3)) * a
    np_ = dict(p)
    cur = vec3(np_.get(bone, (0.0, 0.0, 0.0)))
    np_[bone] = tuple(cur + jitter)
    out.append(np_)
  return out


class AnimDef:
  """One named animation clip ready to be baked into the figure."""

  def __init__(self, name, poses, ticks=6, loop=False, events=None):
    """Define a named animation clip with keyframes, inter-pose ticks, loop flag, and up to four event frames."""
    self.name = name
    self.poses = list(poses)
    self.ticks = int(ticks)
    self.loop = bool(loop)
    ev = list(events) if events else []
    while len(ev) < 4:
      ev.append(-1)
    self.events = [int(x) for x in ev[:4]]
