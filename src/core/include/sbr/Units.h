#pragma once
// Parsing and formatting of lengths typed into the measurement box.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sbr::units {

// Parses a single length such as "3000", "4.5m", "300 cm", "-12.5mm".
// A value without a suffix is interpreted in millimetres. Returns mm.
std::optional<double> parseLength(std::string_view text);

// Parses a comma/semicolon separated list of lengths, e.g. "3000,4500" or
// "3m; 4.5m". Returns std::nullopt if any element fails to parse.
std::optional<std::vector<double>> parseLengthList(std::string_view text);

// Like parseLengthList, but an item may be left empty to keep that value
// as it is: "3000," = the first only, ",1500" = the second only. Empty
// slots are std::nullopt; at least one item has a value.
std::optional<std::vector<std::optional<double>>> parseLengthSlots(std::string_view text);

// Grid spacings: a length list where an item may repeat, "3600*3" or
// "3600x3" (three bays of 3600). Empty text = no spacings. The repeat
// count must be a whole number from 1 to 1000.
std::optional<std::vector<double>> parseSpacingList(std::string_view text);

// Formats a mm value for display with the given number of decimals.
// Display precision is independent from the model precision.
std::string formatLength(double mm, int decimals = 1);

// Lane persona1b (G-18): an angle as a survey gives it. Degrees, minutes and seconds - 「5°15′」「5°15'30"」「5度15分」
// 「5 15 30」 - or decimal degrees 「5.25」, with a sign or a side: 「東へ」 / 「東」 + (clockwise from the drawing's up),
// 「西へ」 / 「西」 −. ASCII digits (the screen turns full-width ones to ASCII first). None when it is not one, or minutes or
// seconds are 60 or more.
std::optional<double> parseBearing(std::string_view text);
// 「5°15′」 「5°15′30″」 「5°」 of |degrees|, to the nearest second.
std::string formatDegreesDms(double degrees);
// The site's north for people (clockwise + from the model's +Y, the drawings' up): 「東へ 5°15′」「西へ 5°15′」「0°」.
std::string formatBearing(double degrees);

}  // namespace sbr::units
