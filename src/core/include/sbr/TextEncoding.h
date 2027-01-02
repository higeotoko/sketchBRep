#pragma once
// Text for files read by Japanese CAD (DXF for Jw_cad / AutoCAD, JWW):
// UTF-8 to Shift_JIS (Windows code page 932).

#include <optional>
#include <string>
#include <vector>

namespace sbr {

// Lane dxffix1 (docs/lanes/dxffix1.md): the words as a file in Shift_JIS can hold them, still UTF-8, the same on every
// computer: a character without a code there is written another way (「〜」 as 「～」, 「−」 as 「－」, m² as ㎡, cm² as cm2, bh² as
// bh＾2, ⁴√ as 4乗根, › as ＞ ...). One there is no other way for (a rare kanji, a picture) is 「〓」, the printers' mark for a
// character they do not have, and is added to `without` (once each). Control characters (a line feed) become a space.
std::string cadText(const std::string& utf8, std::vector<std::string>* without = nullptr);
// cadText's bytes.
std::string toShiftJis(const std::string& utf8);
// Shift_JIS (code page 932, as Jw_cad and Japanese AutoCAD write DXF) to
// UTF-8; nothing when the bytes are not Shift_JIS.
std::optional<std::string> fromShiftJis(const std::string& sjis);

}  // namespace sbr
