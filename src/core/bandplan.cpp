#include "core/bandplan.h"

#include <initializer_list>
#include <map>

namespace styxmtr::bandplan {

namespace {

// QO-100: the narrowband transponder as in LogRunner's bandplan_regions.py. The direct
// bands follow the DARC band plans (IARU Region 1), as simple (without calling
// frequencies). Sources: 2 m as of 08/2017, 70 cm 08/2017, 23 cm 11/2011, 13 cm 06/2015.
// On 2 m, DIGI is packet radio and APRS, both in FM.
const std::map<std::string, std::vector<Piece>>& plans() {
    static const std::map<std::string, std::vector<Piece>> all{
        {"qo100",
         {
             {10'489'500'000.0, 10'489'505'000.0, "beacon", "", "CW"},
             {10'489'505'000.0, 10'489'540'000.0, "cw", "CW", "CW"},
             {10'489'540'000.0, 10'489'580'000.0, "digital", "DIGI NB", "USB-D"},
             {10'489'580'000.0, 10'489'650'000.0, "digital", "DIGI", "USB-D"},
             {10'489'650'000.0, 10'489'745'000.0, "phone", "SSB", "USB"},
             {10'489'745'000.0, 10'489'755'000.0, "beacon", "", ""},
             {10'489'755'000.0, 10'489'850'000.0, "phone", "SSB", "USB"},
             {10'489'850'000.0, 10'489'990'000.0, "phone", "MIX", ""},
             {10'489'990'000.0, 10'490'000'000.0, "beacon", "", ""},
         }},
        {"2m",
         {
             {144'000'000.0, 144'110'000.0, "cw", "CW", "CW"},
             {144'110'000.0, 144'180'000.0, "digital", "MGM", "USB-D"},
             {144'180'000.0, 144'400'000.0, "phone", "SSB", "USB"},
             {144'400'000.0, 144'490'000.0, "beacon", "BAKEN", "CW"},
             {144'490'000.0, 144'500'000.0, "beacon", "", ""},
             {144'500'000.0, 144'794'000.0, "phone", "MIX", ""},
             {144'794'000.0, 144'969'000.0, "digital", "DIGI", "FM"},
             {144'969'000.0, 145'194'000.0, "fm", "RELAIS EIN", "FM"},
             {145'194'000.0, 145'206'000.0, "sat", "", ""},
             {145'206'000.0, 145'569'000.0, "fm", "FM", "FM"},
             {145'569'000.0, 145'794'000.0, "fm", "RELAIS AUS", "FM"},
             {145'794'000.0, 146'000'000.0, "sat", "SAT", ""},
         }},
        {"70cm",
         {
             {430'000'000.0, 432'000'000.0, "fm", "FM/DV", "FM"},
             {432'000'000.0, 432'100'000.0, "cw", "CW", "CW"},
             {432'100'000.0, 432'400'000.0, "phone", "SSB", "USB"},
             {432'400'000.0, 432'490'000.0, "beacon", "BAKEN", "CW"},
             {432'490'000.0, 432'500'000.0, "beacon", "", ""},
             {432'500'000.0, 433'000'000.0, "phone", "MIX", ""},
             {433'000'000.0, 434'000'000.0, "fm", "FM", "FM"},
             {434'000'000.0, 435'000'000.0, "other", "DATV/DIGI", ""},
             {435'000'000.0, 438'000'000.0, "sat", "SAT", ""},
             {438'000'000.0, 440'000'000.0, "fm", "RELAIS AUS", "FM"},
         }},
        {"23cm",
         {
             {1'240'000'000.0, 1'243'250'000.0, "digital", "LINK/DV", ""},
             {1'243'250'000.0, 1'260'000'000.0, "other", "ATV", ""},
             {1'260'000'000.0, 1'270'000'000.0, "sat", "SAT", ""},
             {1'270'000'000.0, 1'272'000'000.0, "fm", "RELAIS EIN", "FM"},
             {1'272'000'000.0, 1'296'000'000.0, "other", "ATV/ALLE", ""},
             {1'296'000'000.0, 1'296'150'000.0, "cw", "CW/EME", "CW"},
             {1'296'150'000.0, 1'296'800'000.0, "phone", "SSB", "USB"},
             {1'296'800'000.0, 1'296'994'000.0, "beacon", "BAKEN", "CW"},
             {1'296'994'000.0, 1'298'000'000.0, "fm", "FM", "FM"},
             {1'298'000'000.0, 1'300'000'000.0, "fm", "RELAIS AUS", "FM"},
         }},
        {"13cm",
         {
             {2'320'000'000.0, 2'320'150'000.0, "cw", "CW", "CW"},
             {2'320'150'000.0, 2'320'800'000.0, "phone", "SSB", "USB"},
             {2'320'800'000.0, 2'321'000'000.0, "beacon", "BAKEN", "CW"},
             {2'321'000'000.0, 2'322'000'000.0, "fm", "FM/DV", "FM"},
             {2'322'000'000.0, 2'400'000'000.0, "other", "ALLE", ""},
             {2'400'000'000.0, 2'450'000'000.0, "sat", "SAT (QO-100 auf)", ""},
         }},
    };
    return all;
}

bool isOneOf(const std::string& mode, std::initializer_list<const char*> list) {
    for (const char* entry : list) {
        if (mode == entry) {
            return true;
        }
    }
    return false;
}

} // namespace

const std::vector<Piece>& planFor(const std::string& band) {
    static const std::vector<Piece> none;
    const auto found = plans().find(band);
    return found == plans().end() ? none : found->second;
}

const Piece* pieceAt(double hz) {
    for (const auto& [band, pieces] : plans()) {
        for (const Piece& piece : pieces) {
            if (piece.lowHz <= hz && hz < piece.highHz) {
                return &piece;
            }
        }
    }
    return nullptr;
}

bool suits(const std::string& mode, const std::string& wanted) {
    if (wanted.empty() || mode == wanted) {
        return true;
    }
    if (wanted == "CW") {
        return isOneOf(mode, {"CW-R", "CW-D", "CW-R-D"});
    }
    if (wanted == "USB-D") {
        return isOneOf(mode, {"LSB-D", "RADE", "RADE2"});
    }
    return wanted == "USB" && isOneOf(mode, {"RADE", "RADE2"});
}

} // namespace styxmtr::bandplan
