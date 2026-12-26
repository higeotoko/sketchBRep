// A6-4 (docs/lanes/intake.md): the pictures of a sheet (the vicinity map's, docs/233) for DXF and JWW. The DXF the app
// writes is R12 (no IMAGE entity) and the JWW is version 6.00 data (no images in the file): each picture goes into a
// BMP file beside the drawing (24 bit, what Jw_cad and every CAD reads), and a note on the drawing says which file it
// is and where it goes (the picture's lower left corner and its size, on paper), for the person to insert it there.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "DrawingInternal.h"

namespace sbr::draw::detail {
namespace {

void le16(std::string& b, std::uint16_t v) {
  b += static_cast<char>(v & 0xFF);
  b += static_cast<char>((v >> 8) & 0xFF);
}
void le32(std::string& b, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) b += static_cast<char>((v >> (8 * i)) & 0xFF);
}

}  // namespace

bool writeBmp(const Item& picture, const std::string& path) {
  if (!picture.rgba || picture.imageWidth <= 0 || picture.imageHeight <= 0) return false;
  const auto& px = *picture.rgba;
  const std::size_t w = static_cast<std::size_t>(picture.imageWidth), h = static_cast<std::size_t>(picture.imageHeight);
  if (px.size() < w * h * 4) return false;
  const std::size_t stride = (w * 3 + 3) / 4 * 4;
  std::string b;
  b.reserve(54 + stride * h);
  b += "BM";
  le32(b, static_cast<std::uint32_t>(54 + stride * h));
  le32(b, 0);
  le32(b, 54);
  le32(b, 40);
  le32(b, static_cast<std::uint32_t>(w));
  le32(b, static_cast<std::uint32_t>(h));  // positive: rows from the bottom
  le16(b, 1);
  le16(b, 24);
  le32(b, 0);
  le32(b, static_cast<std::uint32_t>(stride * h));
  le32(b, 3780);  // 96 dpi
  le32(b, 3780);
  le32(b, 0);
  le32(b, 0);
  for (std::size_t row = h; row-- > 0;) {
    std::size_t written = 0;
    for (std::size_t x = 0; x < w; ++x) {
      const unsigned char* p = &px[(row * w + x) * 4];
      const double a = p[3] / 255.0;
      for (const int c : {2, 1, 0})  // BGR, over white
        b += static_cast<char>(static_cast<unsigned char>(std::lround(p[c] * a + 255.0 * (1.0 - a))));
      written += 3;
    }
    for (; written < stride; ++written) b += '\0';
  }
  std::ofstream f(std::filesystem::u8path(path), std::ios::binary);
  if (!f) return false;
  f.write(b.data(), static_cast<std::streamsize>(b.size()));
  return static_cast<bool>(f);
}

std::vector<Item> withPictureNotes(const Sheet& sheet, const std::string& path) {
  std::vector<Item> items = sheet.items;
  const std::filesystem::path target = std::filesystem::u8path(path);
  int n = 0;
  for (const Item& i : sheet.items) {
    if (i.kind != Item::Kind::Image || i.points.size() < 2 || !i.rgba) continue;
    ++n;
    const std::string stem = target.stem().u8string();
    const std::string name = stem + "_付近見取図" + (n > 1 ? "_" + std::to_string(n) : std::string()) + ".bmp";
    const bool ok = writeBmp(i, (target.parent_path() / std::filesystem::u8path(name)).u8string());
    const double s = sheet.scale > 0 ? sheet.scale : 1.0;
    const double x0 = std::min(i.points[0].X(), i.points[1].X()), y0 = std::min(i.points[0].Y(), i.points[1].Y());
    const double w = std::abs(i.points[1].X() - i.points[0].X()) / s, h = std::abs(i.points[1].Y() - i.points[0].Y()) / s;
    char size[96];
    std::snprintf(size, sizeof size, "（この枠の左下に、紙で幅 %.1f × 高さ %.1f mm の画像として挿入）", w, h);
    Item note;
    note.kind = Item::Kind::Text;
    note.pen = Pen::Text;
    note.height = 2.5;
    note.points = {gp_Pnt2d(x0 + 2.0 * s, y0 + 2.0 * s)};
    note.text = ok ? "地図の絵：" + name + size : "地図の絵のファイル " + name + " を書けませんでした";
    items.push_back(std::move(note));
  }
  return items;
}

std::vector<Item> itemsForCad(const Sheet& sheet, const std::string& path) {  // lane exchange2
  std::vector<Item> items = withPictureNotes(sheet, path);
  std::stable_partition(items.begin(), items.end(), [](const Item& i) { return i.kind == Item::Kind::Fill; });
  return items;
}

}  // namespace sbr::draw::detail
