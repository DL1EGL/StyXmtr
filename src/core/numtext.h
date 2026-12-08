// Numbers as text, always with a decimal point, whatever the system language.
//
// On Linux, QCoreApplication adopts the system locale (setlocale). On a German
// Pi, snprintf("%.3f") then wrote "0,600" and std::stod read "0.5" as 0. On
// Windows this never showed. These helpers use std::to_chars and
// std::from_chars, which know no locale.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace styxmtr::numtext {

// Like printf("%.*f", digits, value).
std::string fixed(double value, int digits);
// Hertz as megahertz text with `digits` decimals.
inline std::string mhz(double hz, int digits) {
    return fixed(hz / 1e6, digits);
}
// Like printf("%.*g", precision, value); Python's format(x, "g") at 6.
std::string general(double value, int precision = 6);
// Like std::stod: leading whitespace and '+' allowed, reads as far as it can.
// `used` receives the number of characters read. Throws std::invalid_argument
// (not a number) or std::out_of_range.
double parseDouble(std::string_view text, std::size_t* used = nullptr);

} // namespace styxmtr::numtext
