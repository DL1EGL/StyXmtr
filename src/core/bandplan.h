// The band plans: what the strip below the waterfall shows, and which mode belongs where.
#pragma once

#include <string>
#include <vector>

namespace styxmtr::bandplan {

struct Piece {
    double lowHz;
    double highHz; // belongs to the next piece
    std::string kind; // cw, digital, phone, beacon, fm, sat, other
    std::string name; // on the strip, "" = none
    std::string mode; // the mode that belongs here, "" = the plan leaves it open
};

// The plan for a band (bands::DirectBand::key or "qo100"), empty if there is none.
const std::vector<Piece>& planFor(const std::string& band);

// The piece of any plan this frequency lies in, nullptr outside of all plans.
const Piece* pieceAt(double hz);

// Whether a mode does for a piece that wants another one: CW-R where CW belongs, LSB-D and
// FreeDV where USB-D does, FreeDV as well where USB does.
bool suits(const std::string& mode, const std::string& wanted);

} // namespace styxmtr::bandplan
