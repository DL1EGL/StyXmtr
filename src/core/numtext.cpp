#include "core/numtext.h"

#include <charconv>
#include <stdexcept>
#include <system_error>

#include "wire/float_chars.h"

namespace styxmtr::numtext {

namespace {

std::string format(double value, std::chars_format style, int precision) {
    char buffer[400]; // %.f of 1e308 needs a good 300 digits
    const auto [end, error] = std::to_chars(buffer, buffer + sizeof buffer, value, style, precision);
    if (error != std::errc()) {
        throw std::out_of_range("Zahl passt nicht in den Puffer");
    }
    return std::string(buffer, end);
}

} // namespace

std::string fixed(double value, int digits) {
    return format(value, std::chars_format::fixed, digits);
}

std::string general(double value, int precision) {
    return format(value, std::chars_format::general, precision);
}

double parseDouble(std::string_view text, std::size_t* used) {
    std::size_t pos = 0;
    while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\t' || text[pos] == '\n' || text[pos] == '\r' ||
                                 text[pos] == '\f' || text[pos] == '\v')) {
        ++pos;
    }
    const std::size_t start = pos;
    if (pos < text.size() && text[pos] == '+') {
        ++pos; // from_chars does not accept '+', stod does
    }
    double value = 0.0;
    const auto [end, error] = wire::parseFloat(text.data() + pos, text.data() + text.size(), value);
    if (error == std::errc::invalid_argument || (pos > start && end == text.data() + pos)) {
        throw std::invalid_argument("keine Zahl: '" + std::string(text) + "'");
    }
    if (error == std::errc::result_out_of_range) {
        throw std::out_of_range("Zahl ausserhalb des Bereichs: '" + std::string(text) + "'");
    }
    if (used != nullptr) {
        *used = static_cast<std::size_t>(end - text.data());
    }
    return value;
}

} // namespace styxmtr::numtext
