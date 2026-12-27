/* Reference views read the same DTEX palette and mip levels as region.c.
 * This dependency is optional: unpainted pictures use the declared mean.
 * The baker always uses the linear mean and never the display transfer curve.
 */
#pragma once
#include "trace.h"

namespace artwork {
// Offsets are relative to the start of the DTEX file.
struct Picture {
  int palette = 0, side = 0;
};
vector<Picture> table;
vector<unsigned char> data;
// Decode without casting an unaligned address or relying on host byte order.
unsigned word(size_t pos) {
  if (pos + 4 > data.size())
    fail("truncated picture table at byte " + to_string(pos));
  return data[pos] | unsigned(data[pos + 1]) << 8 |
         unsigned(data[pos + 2]) << 16 | unsigned(data[pos + 3]) << 24;
}
// Resolve by name. The global picture numbers have no meaning in a region.
void load() {
  table.resize(textures.size());
  ifstream in("data/pictures.tex", ios::binary);
  if (!in)
    return;
  data.assign(istreambuf_iterator<char>(in), {});
  constexpr unsigned magic = 0x58455444;
  if (word(0) != magic || word(4) != 1)
    fail("expected version 1 DTEX at data/pictures.tex");
  for (unsigned i = 0; i < word(8); i++) {
    size_t row = 16 + 32 * i, at = word(row), palette = word(row + 16);
    unsigned logSide = word(row + 4);
    if ((logSide != 6 && logSide != 7) || at >= data.size() ||
        palette + (logSide == 7 ? 24576 : 8192) > data.size())
      fail("invalid DTEX entry " + to_string(i));
    auto end = find(data.begin() + at, data.end(), 0);
    if (end == data.end())
      fail("unterminated DTEX name");
    string title(data.begin() + at, end);
    for (size_t j = 0; j < textures.size(); j++)
      if (textures[j] >= 0 && title == names.data() + textures[j])
        table[j] = {int(palette), 1 << logSide};
  }
}
// Mip offsets and packed colour fields match picture_at and the painter.
bool texel(const Panel &f, V p, double range, V &light, V &albedo) {
  auto image = table[f.tex];
  albedo = paints[f.tex].color;
  if (!image.side)
    return true;
  int size = image.side, scale = 1;
  while (size > 16 && range * max(f.u.len(), f.v.len()) > 190 * scale * 1.5) {
    size /= 2;
    scale *= 2;
  }
  int offset = size == 128  ? 8192
               : size == 64 ? 4096
               : size == 32 ? 1280
                            : 1024;
  int x = int(floor((f.u.dot(p) + f.u0) / scale)) & (size - 1);
  int y = int(floor((f.v.dot(p) + f.v0) / scale)) & (size - 1);
  int index = data[image.palette + offset + y * size + x];
  if (!index && (f.flags & FACE_CLEAR))
    return false;
  unsigned c = word(image.palette + index * 4);
  albedo = V{double(c >> 1 & 31), double(c >> 11 & 31), double(c >> 21 & 31)} *
           (1. / 31);
  double minimum = (c >> 6 & 15) / 8.;
  light = {max(light.x, minimum), max(light.y, minimum), max(light.z, minimum)};
  return true;
}
} // namespace artwork
