// Parse floating-point numbers independent of the locale, like std::from_chars.
//
// Apple's standard library only supports std::from_chars for double from macOS 26 on;
// StyXmtr is meant to run from macOS 13.3. There strtod_l parses with a fixed C locale,
// restricted to what from_chars accepts: no leading whitespace, no '+',
// no hex number ("0x10" reads only the 0, like from_chars). Elsewhere from_chars itself.
#pragma once

#include <charconv>
#include <system_error>

#ifdef __APPLE__
#include <cerrno>
#include <cstdlib>
#include <string>
#include <xlocale.h>
#endif

namespace styxmtr::wire {

inline std::from_chars_result parseFloat(const char* first, const char* last, double& value) {
#ifdef __APPLE__
    const char* p = first;
    if (p != last && *p == '-') {
        ++p;
    }
    // What from_chars does not accept as the start of a number, strtod must not accept either.
    const bool digit = p != last && ((*p >= '0' && *p <= '9') || *p == '.');
    const bool word = p != last && (*p == 'i' || *p == 'I' || *p == 'n' || *p == 'N');
    if (!digit && !word) {
        return {first, std::errc::invalid_argument};
    }
    if (p != last && *p == '0' && p + 1 != last && (p[1] == 'x' || p[1] == 'X')) {
        value = (p != first) ? -0.0 : 0.0;
        return {p + 1, std::errc()};
    }
    static const locale_t cLocale = newlocale(LC_ALL_MASK, "C", nullptr);
    const std::string copy(first, last); // strtod needs a '\0' terminator
    char* end = nullptr;
    errno = 0;
    const double parsed = strtod_l(copy.c_str(), &end, cLocale);
    if (end == copy.c_str()) {
        return {first, std::errc::invalid_argument};
    }
    const char* stop = first + (end - copy.c_str());
    if (errno == ERANGE) {
        return {stop, std::errc::result_out_of_range};
    }
    value = parsed;
    return {stop, std::errc()};
#else
    return std::from_chars(first, last, value, std::chars_format::general);
#endif
}

} // namespace styxmtr::wire
