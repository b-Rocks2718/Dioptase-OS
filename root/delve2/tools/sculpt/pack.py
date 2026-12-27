"""Binary serializer and reader for DELVE 2 .fig files (figure_format.h).

Also provides the figure-builder Figure class that ties together a Mesh, Skeleton,
tags, animations, and 3D paint function, then packs everything into G/data/NAME.fig.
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


def _align4(n):
  """Round byte offset `n` up to a 4-byte word boundary."""
  return (n + 3) & ~3


def _align4096(n):
  """Round byte offset `n` up to a 4096-byte page boundary for mapped figure skins."""
  return (n + 4095) & ~4095


class Figure:
  """Complete procedural figure definition ready to bake into a .fig binary."""

  def __init__(self, name, mesh, skeleton, paint_fn, anims, tags=None,
               skin_size=128, radius=None, height=None):
    """Bundle a sculpted mesh, rig, skin shader, animation list, and tags for .fig packing."""
    self.name = name
    self.mesh = mesh
    self.skeleton = skeleton
    self.paint_fn = paint_fn
    self.anims = list(anims)
    self.tags = list(tags) if tags else []
    self.skin_size = int(skin_size)
    self.radius = radius
    self.height = height

  def bake(self):
    """Evaluate all poses, build skin, pack binary .fig bytes, and return summary dict."""
    v_rest, tris, flags, parts, imp = self.mesh.to_arrays()
    nv = len(v_rest)
    nt = len(tris)
    assert 0 < nv <= FIG_VERTS, f"{self.name}: {nv} verts exceeds FIG_VERTS={FIG_VERTS}"
    assert 0 < nt <= FIG_TRIS, f"{self.name}: {nt} tris exceeds FIG_TRIS={FIG_TRIS}"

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

    verts_units = np.array(all_verts, dtype=np.float64) * UNITS_PER_M  # (F, V, 3)

    # Compute packed bounds across all frames: x in 0..1023, y in 0..1023, z in 0..4095.
    vmin = verts_units.min(axis=(0, 1))
    vmax = verts_units.max(axis=(0, 1))
    org = np.floor(vmin).astype(np.int32)
    span = np.maximum(vmax - org, 1.0)
    step_float = max(span[0] / 1022.0, span[1] / 1022.0, span[2] / 4094.0)
    step_fixed = max(1, int(math.ceil(step_float * 65536.0)))
    inv_step = 65536.0 / float(step_fixed)

    # Pack coordinates: x in bits 0..9, y in 10..19, z in 20..31.
    rel = (verts_units - org[None, None, :]) * inv_step
    px = np.clip(np.rint(rel[..., 0]), 0, 1023).astype(np.uint32)
    py = np.clip(np.rint(rel[..., 1]), 0, 1023).astype(np.uint32)
    pz = np.clip(np.rint(rel[..., 2]), 0, 4095).astype(np.uint32)
    packed_frames = px | (py << 10) | (pz << 20)  # (F, V) uint32

    # Collision cylinder & reach metrics from resting pose / all poses.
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

    # Pack UVs and paint skin in 3D resting space.
    uvs, _ = pack_uvs(v_rest, tris, parts, imp, flags, tex_size=self.skin_size)
    rgb, shine, opaque = paint_skin(v_rest, tris, parts, uvs, self.paint_fn, tex_size=self.skin_size)
    skin_bytes, _, _ = quantize_and_build_skin(rgb, shine, opaque)
    skin_log2 = 7 if self.skin_size == 128 else 6

    # Build string table (offsets relative to at_names).
    name_pool = bytearray()
    name_offsets = {}

    def intern(s):
      """Append ASCII string `s` to the NUL-terminated name pool once and return its byte offset."""
      if s in name_offsets:
        return name_offsets[s]
      off = len(name_pool)
      name_pool.extend(s.encode("ascii") + b"\x00")
      name_offsets[s] = off
      return off

    for am in anim_meta:
      am["name_off"] = intern(am["name"])
    tag_name_offs = [intern(t.name) for t in self.tags]

    # Serialize each section.
    tri_buf = bytearray()
    for i in range(nt):
      a, b, c = int(tris[i, 0]), int(tris[i, 1]), int(tris[i, 2])
      tri_buf.extend(struct.pack(
          "<hhhhBBBBBBBB",
          a, b, c, int(flags[i]),
          int(uvs[i, 0, 0]), int(uvs[i, 0, 1]),
          int(uvs[i, 1, 0]), int(uvs[i, 1, 1]),
          int(uvs[i, 2, 0]), int(uvs[i, 2, 1]),
          int(parts[i]), 0,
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
      for pos, d in all_tags[fi]:
        x = int(np.clip(round(pos[0] * UNITS_PER_M), -32768, 32767))
        y = int(np.clip(round(pos[1] * UNITS_PER_M), -32768, 32767))
        z = int(np.clip(round(pos[2] * UNITS_PER_M), -32768, 32767))
        dx = int(np.clip(round(d[0] * 16384.0), -16384, 16384))
        dy = int(np.clip(round(d[1] * 16384.0), -16384, 16384))
        dz = int(np.clip(round(d[2] * 16384.0), -16384, 16384))
        tag_buf.extend(struct.pack("<hhhhhh", x, y, z, dx, dy, dz))

    tag_names_buf = struct.pack(f"<{ntag}i", *tag_name_offs) if ntag > 0 else b""

    # Compute section offsets.
    header_size = 30 * 4  # 120 bytes
    at_tris = _align4(header_size)
    at_frames = _align4(at_tris + len(tri_buf))
    at_normals = _align4(at_frames + len(frame_buf))
    at_anims = _align4(at_normals + len(norm_buf))
    at_tags = _align4(at_anims + len(anim_buf))
    at_tag_names = _align4(at_tags + len(tag_buf))
    at_names = _align4(at_tag_names + len(tag_names_buf))
    at_skin = _align4096(at_names + len(name_pool))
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
        0, 0, 0, 0, 0, 0,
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
    out[at_skin : at_skin + len(skin_bytes)] = skin_bytes

    return bytes(out), {
        "name": self.name,
        "nvert": nv,
        "ntri": nt,
        "nframe": nframe,
        "anims": [am["name"] for am in anim_meta],
        "tags": [t.name for t in self.tags],
        "bytes": total_bytes,
        "skin_size": self.skin_size,
    }


def load_fig(path):
  """Read a packed .fig binary file back into unpacked numpy arrays (in metres)."""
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
      *_,
  ) = hdr
  assert magic == FIG_MAGIC, f"Bad magic in {path}: {magic:#x}"
  assert version == FIG_VERSION, f"Bad version in {path}: {version}"
  assert total_bytes == len(data), f"Length mismatch in {path}: {total_bytes} != {len(data)}"
  assert at_skin % 4096 == 0, f"at_skin not page-aligned: {at_skin}"

  def read_cstr(off):
    """Decode a NUL-terminated ASCII string from the loaded .fig name pool at `off`."""
    start = at_names + off
    end = data.index(b"\x00", start)
    return data[start:end].decode("ascii")

  tris = np.zeros((ntri, 3), dtype=np.int32)
  tri_flags = np.zeros(ntri, dtype=np.int16)
  tri_uvs = np.zeros((ntri, 3, 2), dtype=np.uint8)
  tri_parts = np.zeros(ntri, dtype=np.uint8)
  for i in range(ntri):
    a, b, c, fl, ua, va, ub, vb, uc, vc, pt, _ = struct.unpack_from(
        "<hhhhBBBBBBBB", data, at_tris + i * 16
    )
    tris[i] = (a, b, c)
    tri_flags[i] = fl
    tri_uvs[i] = ((ua, va), (ub, vb), (uc, vc))
    tri_parts[i] = pt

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

  # Decode skin palette and top mipmap.
  pal_words = np.frombuffer(data, dtype="<u4", count=256, offset=at_skin)
  pal_r = ((pal_words >> 1) & 31).astype(np.float64) / 31.0
  pal_g = ((pal_words >> 11) & 31).astype(np.float64) / 31.0
  pal_b = ((pal_words >> 21) & 31).astype(np.float64) / 31.0
  pal_shine = ((pal_words >> 6) & 31).astype(np.float64) / 16.0  # 16 of 32 = 1.0 "as painted"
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
      "frames": frames,
      "normals": normals,
      "anims": anims,
      "tag_names": tag_names,
      "tags": tags,
      "pal_rgb": pal_rgb,
      "pal_shine": pal_shine,
      "skin_idx": skin_idx,
      "skin_size": skin_size,
      "radius": radius / UNITS_PER_M,
      "height": height / UNITS_PER_M,
      "reach": reach / UNITS_PER_M,
  }
