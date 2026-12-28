"""Binary serializer and reader for OVERDRIVE 2 .fig files (figure_format.h).

Packs meshes, pose frames, quantized normals, animations, lamp metadata, optional
visibility groups, and repaintable skins into G/data/NAME.fig.
"""

import math
import struct
import numpy as np
from .mesh import compute_vertex_normals
from .normals import quantize_normals, NORMALS_UNIT_FROM_I16
from .skin import pack_uvs, paint_skin, quantize_and_build_skin

FIG_MAGIC = 0x47494644
FIG_VERSION = 1
FIG_VERTS = 900
FIG_TRIS = 1200
UNITS_PER_M = 256.0
ANIM_LOOP = 1
FIG_PARTS_EXPLICIT = 0x80000000

LAMP_HEAD = 0
LAMP_FOG = 1
LAMP_ROOF = 2
LAMP_TAIL = 3
LAMP_BRAKE = 4
LAMP_BLINK = 5
LAMP_REVERSE = 6
LAMP_BEACON = 7
LAMP_CABIN = 8


def rgb_to_0bgr(r, g, b):
  """Pack float RGB in [0, 1] into 12-bit 0x0BGR integer."""
  ri = int(np.clip(round(r * 15.0), 0, 15))
  gi = int(np.clip(round(g * 15.0), 0, 15))
  bi = int(np.clip(round(b * 15.0), 0, 15))
  return (bi << 8) | (gi << 4) | ri


def _align4(n):
  """Round byte offset `n` up to a 4-byte word boundary."""
  return (n + 3) & ~3


def _align4096(n):
  """Round byte offset `n` up to a 4096-byte page boundary for mapped figure skins."""
  return (n + 4095) & ~4095


class LampDef:
  """Glow metadata for one lamp tag (stored in at_lamps as struct FigLamp)."""

  def __init__(self, tag, colour, size_m=0.35, kind=LAMP_TAIL, mirrors=True):
    """Attach glow colour (0x0BGR int or (r, g, b) tuple), radius in metres, kind, and reflection flag to `tag`."""
    self.tag = str(tag)
    if isinstance(colour, (tuple, list, np.ndarray)):
      self.colour = rgb_to_0bgr(colour[0], colour[1], colour[2])
    else:
      self.colour = int(colour) & 0x0FFF
    self.size_m = float(size_m)
    self.kind = int(kind)
    self.mirrors = 1 if mirrors else 0


class PartDef:
  """One optional visibility group (FigTri.part = 1..30) toggled by a parts bitmask."""

  def __init__(self, name, default_on=False):
    """Define a named optional visibility part and whether it is visible by default."""
    self.name = str(name)
    self.default_on = bool(default_on)


class Figure:
  """Complete procedural figure definition ready to bake into a .fig binary."""

  def __init__(self, name, mesh, skeleton, paint_fn, anims, tags=None,
               lamps=None, parts=None, skin_size=128, radius=None, height=None):
    """Bundle sculpted mesh, rig, skin shader, animations, tags, lamps, and optional parts."""
    self.name = name
    self.mesh = mesh
    self.skeleton = skeleton
    self.paint_fn = paint_fn
    self.anims = list(anims)
    self.tags = list(tags) if tags else []
    self.lamps = list(lamps) if lamps else []
    self.parts = list(parts) if parts else []
    self.skin_size = int(skin_size)
    self.radius = radius
    self.height = height

  def _order_tags_for_lamps(self):
    """Ensure all lamp tags occupy indices 0 .. nlamp - 1 in exact `self.lamps` order."""
    if not self.lamps:
      return
    tag_map = {t.name: t for t in self.tags}
    lamp_names = []
    for ld in self.lamps:
      if ld.tag not in tag_map:
        raise ValueError(f"{self.name}: LampDef refers to missing tag '{ld.tag}'")
      lamp_names.append(ld.tag)
    lamp_set = set(lamp_names)
    ordered = [tag_map[n] for n in lamp_names]
    ordered.extend([t for t in self.tags if t.name not in lamp_set])
    self.tags = ordered

  def bake(self):
    """Evaluate all poses, build skin, pack binary .fig bytes, and return summary dict."""
    self._order_tags_for_lamps()

    v_rest, tris, flags, mat_parts, imp = self.mesh.to_arrays()
    nv = len(v_rest)
    nt = len(tris)
    assert 0 < nv <= FIG_VERTS, f"{self.name}: {nv} verts exceeds FIG_VERTS={FIG_VERTS}"
    assert 0 < nt <= FIG_TRIS, f"{self.name}: {nt} tris exceeds FIG_TRIS={FIG_TRIS}"

    # Resolve optional visibility parts (1..30) and default_parts bitmask.
    part_idx_map = {}
    default_parts = 0
    for idx, pd in enumerate(self.parts):
      assert idx < 30, f"{self.name}: at most 30 optional visibility parts supported"
      part_idx_map[pd.name] = idx + 1
      if pd.default_on:
        default_parts |= (1 << idx)

    tri_vis = np.zeros(nt, dtype=np.uint8)
    for i, vg in enumerate(self.mesh.vis_groups):
      if vg is None or vg == 0 or vg == "":
        tri_vis[i] = 0
      elif isinstance(vg, int):
        tri_vis[i] = vg
      else:
        if vg not in part_idx_map:
          raise ValueError(f"{self.name}: triangle uses undeclared visibility part '{vg}'")
        tri_vis[i] = part_idx_map[vg]

    # Resolve per-triangle lamp index (1..nlamp, matching bit (lamp - 1) in FigureDraw.lamps).
    nlamp = len(self.lamps)
    assert nlamp <= 32, f"{self.name}: at most 32 lamps supported"
    lamp_idx_map = {ld.tag: idx + 1 for idx, ld in enumerate(self.lamps)}
    tri_lamps = np.zeros(nt, dtype=np.uint8)
    for i, ln in enumerate(self.mesh.lamp_names):
      if ln is None or ln == 0 or ln == "":
        tri_lamps[i] = 0
      elif isinstance(ln, int):
        tri_lamps[i] = ln
      else:
        if ln not in lamp_idx_map:
          raise ValueError(f"{self.name}: triangle uses undeclared lamp tag '{ln}'")
        tri_lamps[i] = lamp_idx_map[ln]

    # Collect all animation frames sequentially.
    all_verts = []
    all_normals = []
    all_tags = []
    anim_meta = []
    frame_cursor = 0
    for anim in self.anims:
      count = len(anim.poses)
      assert count > 0, f"{self.name}: animation '{anim.name}' has 0 poses"
      anim_meta.append({
          "name": anim.name,
          "frame": frame_cursor,
          "count": count,
          "ticks": anim.ticks,
          "flags": ANIM_LOOP if anim.loop else 0,
          "events": anim.events,
      })
      for pose in anim.poses:
        vp = self.skeleton.skin_mesh(self.mesh, pose)
        vn = compute_vertex_normals(vp, tris)
        all_verts.append(vp)
        all_normals.append(quantize_normals(vn))
        all_tags.append(self.skeleton.eval_tags(self.tags, pose))
      frame_cursor += count

    nframe = frame_cursor
    nanim = len(anim_meta)
    ntag = len(self.tags)

    verts_units = np.array(all_verts, dtype=np.float64) * UNITS_PER_M

    vmin = verts_units.min(axis=(0, 1))
    vmax = verts_units.max(axis=(0, 1))
    org = np.floor(vmin).astype(np.int32)
    span = np.maximum(vmax - org, 1.0)
    step_float = max(span[0] / 1022.0, span[1] / 1022.0, span[2] / 4094.0)
    step_fixed = max(1, int(math.ceil(step_float * 65536.0)))
    inv_step = 65536.0 / float(step_fixed)

    rel = (verts_units - org[None, None, :]) * inv_step
    px = np.clip(np.rint(rel[..., 0]), 0, 1023).astype(np.uint32)
    py = np.clip(np.rint(rel[..., 1]), 0, 1023).astype(np.uint32)
    pz = np.clip(np.rint(rel[..., 2]), 0, 4095).astype(np.uint32)
    packed_frames = px | (py << 10) | (pz << 20)

    rest_u = v_rest * UNITS_PER_M
    if self.height is not None:
      height_u = int(round(self.height * UNITS_PER_M))
    else:
      height_u = max(16, int(round(float(rest_u[:, 2].max() - min(0.0, rest_u[:, 2].min())))))
    if self.radius is not None:
      radius_u = int(round(self.radius * UNITS_PER_M))
    else:
      xy_r = np.sqrt(rest_u[:, 0] ** 2 + rest_u[:, 1] ** 2)
      radius_u = max(16, int(round(float(np.percentile(xy_r, 85)))))
    center = np.array([0.0, 0.0, height_u * 0.5], dtype=np.float64)
    reach_u = int(math.ceil(float(np.linalg.norm(verts_units - center[None, None, :], axis=-1).max()))) + 4

    uvs, _ = pack_uvs(v_rest, tris, mat_parts, imp, flags, tex_size=self.skin_size)
    rgb, shine, opaque, is_paint = paint_skin(
        v_rest, tris, mat_parts, uvs, self.paint_fn, tex_size=self.skin_size
    )
    skin_bytes, _, _, paint_first, paint_count = quantize_and_build_skin(
        rgb, shine, opaque, is_paint=is_paint
    )
    skin_log2 = 7 if self.skin_size == 128 else 6

    name_pool = bytearray()
    name_offsets = {}

    def intern(s):
      if s in name_offsets:
        return name_offsets[s]
      off = len(name_pool)
      name_pool.extend(s.encode("ascii") + b"\x00")
      name_offsets[s] = off
      return off

    for am in anim_meta:
      am["name_off"] = intern(am["name"])
    tag_name_offs = [intern(t.name) for t in self.tags]

    tri_buf = bytearray()
    for i in range(nt):
      a, b, c = int(tris[i, 0]), int(tris[i, 1]), int(tris[i, 2])
      tri_buf.extend(struct.pack(
          "<hhhhBBBBBBBB",
          a, b, c, int(flags[i]),
          int(uvs[i, 0, 0]), int(uvs[i, 0, 1]),
          int(uvs[i, 1, 0]), int(uvs[i, 1, 1]),
          int(uvs[i, 2, 0]), int(uvs[i, 2, 1]),
          int(tri_vis[i]), int(tri_lamps[i]),
      ))

    frame_buf = packed_frames.astype("<u4").tobytes()

    norm_stride = _align4(nv)
    norm_buf = bytearray(nframe * norm_stride)
    for fi in range(nframe):
      row = all_normals[fi].tobytes()
      norm_buf[fi * norm_stride : fi * norm_stride + nv] = row

    anim_buf = bytearray()
    for am in anim_meta:
      ev = am["events"]
      anim_buf.extend(struct.pack(
          "<ihhhhhhhh",
          am["name_off"], am["frame"], am["count"], am["ticks"], am["flags"],
          ev[0], ev[1], ev[2], ev[3],
      ))

    tag_buf = bytearray()
    for fi in range(nframe):
      for ti, (pos, d) in enumerate(all_tags[fi]):
        rx = round(pos[0] * UNITS_PER_M)
        ry = round(pos[1] * UNITS_PER_M)
        rz = round(pos[2] * UNITS_PER_M)
        if not (-32768 <= rx <= 32767 and -32768 <= ry <= 32767 and -32768 <= rz <= 32767):
          raise ValueError(
              f"{self.name}: tag '{self.tags[ti].name}' frame {fi} out of short range: "
              f"({pos[0]:.2f}, {pos[1]:.2f}, {pos[2]:.2f}) m (limit +/-127.99 m)"
          )
        x, y, z = int(rx), int(ry), int(rz)
        dx = int(np.clip(round(d[0] * 16384.0), -16384, 16384))
        dy = int(np.clip(round(d[1] * 16384.0), -16384, 16384))
        dz = int(np.clip(round(d[2] * 16384.0), -16384, 16384))
        tag_buf.extend(struct.pack("<hhhhhh", x, y, z, dx, dy, dz))

    tag_names_buf = struct.pack(f"<{ntag}i", *tag_name_offs) if ntag > 0 else b""

    lamp_buf = bytearray()
    for ld in self.lamps:
      sz_u = int(np.clip(round(ld.size_m * UNITS_PER_M), 8, 32767))
      lamp_buf.extend(struct.pack("<hhBBh", ld.colour, sz_u, ld.kind, ld.mirrors, 0))

    header_size = 30 * 4
    at_tris = _align4(header_size)
    at_frames = _align4(at_tris + len(tri_buf))
    at_normals = _align4(at_frames + len(frame_buf))
    at_anims = _align4(at_normals + len(norm_buf))
    at_tags = _align4(at_anims + len(anim_buf))
    at_tag_names = _align4(at_tags + len(tag_buf))
    at_names = _align4(at_tag_names + len(tag_names_buf))
    if nlamp > 0:
      at_lamps = _align4(at_names + len(name_pool))
      end_meta = at_lamps + len(lamp_buf)
    else:
      at_lamps = 0
      end_meta = at_names + len(name_pool)
    at_skin = _align4096(end_meta)
    total_bytes = at_skin + len(skin_bytes)

    header = struct.pack(
        "<30i",
        FIG_MAGIC, FIG_VERSION, total_bytes,
        nv, nt, nframe, nanim, ntag,
        at_tris, at_frames, at_normals, at_anims,
        at_tags, at_tag_names, at_names, at_skin,
        skin_log2, step_fixed,
        int(org[0]), int(org[1]), int(org[2]),
        radius_u, height_u, reach_u,
        int(paint_first), int(paint_count), int(nlamp),
        int(default_parts), int(at_lamps), 0,
    )

    out = bytearray(total_bytes)
    out[0:header_size] = header
    out[at_tris : at_tris + len(tri_buf)] = tri_buf
    out[at_frames : at_frames + len(frame_buf)] = frame_buf
    out[at_normals : at_normals + len(norm_buf)] = norm_buf
    out[at_anims : at_anims + len(anim_buf)] = anim_buf
    out[at_tags : at_tags + len(tag_buf)] = tag_buf
    out[at_tag_names : at_tag_names + len(tag_names_buf)] = tag_names_buf
    out[at_names : at_names + len(name_pool)] = name_pool
    if nlamp > 0:
      out[at_lamps : at_lamps + len(lamp_buf)] = lamp_buf
    out[at_skin : at_skin + len(skin_bytes)] = skin_bytes

    return bytes(out), {
        "name": self.name,
        "nvert": nv,
        "ntri": nt,
        "nframe": nframe,
        "anims": [am["name"] for am in anim_meta],
        "tags": [t.name for t in self.tags],
        "lamps": [ld.tag for ld in self.lamps],
        "parts": [pd.name for pd in self.parts],
        "paint_first": paint_first,
        "paint_count": paint_count,
        "default_parts": default_parts,
        "bytes": total_bytes,
        "skin_size": self.skin_size,
    }


def load_fig(path):
  """Read a packed OVERDRIVE 2 .fig binary file back into unpacked numpy arrays (in metres)."""
  with open(path, "rb") as f:
    data = f.read()

  hdr = struct.unpack_from("<30i", data, 0)
  (
      magic, version, total_bytes,
      nvert, ntri, nframe, nanim, ntag,
      at_tris, at_frames, at_normals, at_anims,
      at_tags, at_tag_names, at_names, at_skin,
      skin_log2, step_fixed,
      org_x, org_y, org_z,
      radius, height, reach,
      paint_first, paint_count, nlamp,
      default_parts, at_lamps, _spare,
  ) = hdr
  assert magic == FIG_MAGIC, f"Bad magic in {path}: {magic:#x}"
  assert version == FIG_VERSION, f"Bad version in {path}: {version}"
  assert total_bytes == len(data), f"Length mismatch in {path}: {total_bytes} != {len(data)}"
  assert at_skin % 4096 == 0, f"at_skin not page-aligned: {at_skin}"

  def read_cstr(off):
    start = at_names + off
    end = data.index(b"\x00", start)
    return data[start:end].decode("ascii")

  tris = np.zeros((ntri, 3), dtype=np.int32)
  tri_flags = np.zeros(ntri, dtype=np.int16)
  tri_uvs = np.zeros((ntri, 3, 2), dtype=np.uint8)
  tri_parts = np.zeros(ntri, dtype=np.uint8)
  tri_lamps = np.zeros(ntri, dtype=np.uint8)
  for i in range(ntri):
    a, b, c, fl, ua, va, ub, vb, uc, vc, pt, lp = struct.unpack_from(
        "<hhhhBBBBBBBB", data, at_tris + i * 16
    )
    tris[i] = (a, b, c)
    tri_flags[i] = fl
    tri_uvs[i] = ((ua, va), (ub, vb), (uc, vc))
    tri_parts[i] = pt
    tri_lamps[i] = lp

  raw_frames = np.frombuffer(data, dtype="<u4", count=nframe * nvert, offset=at_frames)
  raw_frames = raw_frames.reshape(nframe, nvert)
  px = (raw_frames & 0x3FF).astype(np.float64)
  py = ((raw_frames >> 10) & 0x3FF).astype(np.float64)
  pz = ((raw_frames >> 20) & 0xFFF).astype(np.float64)
  step_m = (step_fixed / 65536.0) / UNITS_PER_M
  org_m = np.array([org_x, org_y, org_z], dtype=np.float64) / UNITS_PER_M
  frames = np.stack([
      org_m[0] + px * step_m,
      org_m[1] + py * step_m,
      org_m[2] + pz * step_m,
  ], axis=-1)

  norm_stride = _align4(nvert)
  normals = np.zeros((nframe, nvert, 3), dtype=np.float64)
  for fi in range(nframe):
    idx = np.frombuffer(data, dtype=np.uint8, count=nvert, offset=at_normals + fi * norm_stride)
    normals[fi] = NORMALS_UNIT_FROM_I16[idx]

  anims = []
  for i in range(nanim):
    name_off, fr, cnt, ticks, fl, e0, e1, e2, e3 = struct.unpack_from(
        "<ihhhhhhhh", data, at_anims + i * 20
    )
    anims.append({
        "name": read_cstr(name_off),
        "frame": fr,
        "count": cnt,
        "ticks": ticks,
        "flags": fl,
        "events": [e0, e1, e2, e3],
    })

  tag_names = []
  for i in range(ntag):
    off = struct.unpack_from("<i", data, at_tag_names + i * 4)[0]
    tag_names.append(read_cstr(off))

  tags = np.zeros((nframe, ntag, 6), dtype=np.float64)
  for fi in range(nframe):
    for ti in range(ntag):
      x, y, z, dx, dy, dz = struct.unpack_from(
          "<hhhhhh", data, at_tags + (fi * ntag + ti) * 12
      )
      tags[fi, ti] = [
          x / UNITS_PER_M, y / UNITS_PER_M, z / UNITS_PER_M,
          dx / 16384.0, dy / 16384.0, dz / 16384.0,
      ]

  lamps = []
  if nlamp > 0 and at_lamps > 0:
    for i in range(nlamp):
      col, sz, kind, mirrors, _ = struct.unpack_from("<hhBBh", data, at_lamps + i * 8)
      lamps.append({
          "tag": tag_names[i] if i < len(tag_names) else f"lamp_{i}",
          "colour": col & 0x0FFF,
          "rgb": np.array([(col & 15) / 15.0, ((col >> 4) & 15) / 15.0, ((col >> 8) & 15) / 15.0]),
          "size_m": sz / UNITS_PER_M,
          "kind": kind,
          "mirrors": mirrors,
      })

  pal_words = np.frombuffer(data, dtype="<u4", count=256, offset=at_skin)
  pal_r = ((pal_words >> 1) & 31).astype(np.float64) / 31.0
  pal_g = ((pal_words >> 11) & 31).astype(np.float64) / 31.0
  pal_b = ((pal_words >> 21) & 31).astype(np.float64) / 31.0
  pal_shine = ((pal_words >> 6) & 31).astype(np.float64) / 16.0
  pal_rgb = np.stack([pal_r, pal_g, pal_b], axis=-1)

  skin_size = 1 << skin_log2
  skin_off = at_skin + (8192 if skin_size == 128 else 4096)
  skin_idx = np.frombuffer(
      data, dtype=np.uint8, count=skin_size * skin_size, offset=skin_off
  ).reshape(skin_size, skin_size)

  return {
      "nvert": nvert,
      "ntri": ntri,
      "nframe": nframe,
      "tris": tris,
      "tri_flags": tri_flags,
      "tri_uvs": tri_uvs,
      "tri_parts": tri_parts,
      "tri_lamps": tri_lamps,
      "frames": frames,
      "normals": normals,
      "anims": anims,
      "tag_names": tag_names,
      "tags": tags,
      "lamps": lamps,
      "nlamp": nlamp,
      "paint_first": paint_first,
      "paint_count": paint_count,
      "default_parts": default_parts,
      "pal_rgb": pal_rgb,
      "pal_shine": pal_shine,
      "skin_idx": skin_idx,
      "skin_size": skin_size,
      "radius": radius / UNITS_PER_M,
      "height": height / UNITS_PER_M,
      "reach": reach / UNITS_PER_M,
  }
