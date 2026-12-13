// Callsigns in transcribed speech.
//
// Spelled callsigns arrive from the speech model as words: "Delta Lima One Echo
// Golf Lima". The rule turns runs of phonetic alphabet words (ITU/NATO), number
// words (English, German, French), digits and short capitals such as "F5" back
// into letters and digits, and keeps the result only where it has the shape of
// a callsign. Everything else stays as it was spoken.
//
// A run may go on across commas, because the model puts a comma wherever the
// speaker takes a breath: "Delta Lima One Echo, Golf Lima" is one callsign.
// Several callsigns in one run are told apart by their shape; the split that
// covers the most words wins.
//
// To keep ordinary speech untouched, a callsign needs at least two alphabet words
// and at least three words in all, and two letters after the digit; "F5 Delta"
// alone and "Delta Fox 6 India" stay text.
#pragma once

#include <string>
#include <vector>

namespace styxmtr::dsp::transcription {

struct CallsignResult {
    std::string text;                   // with the callsigns written as such
    std::vector<std::string> callsigns; // all in the text, in order, without repeats
};

CallsignResult spokenCallsigns(const std::string& text);

// Prefix of one or two letters, or letter and digit, or digit and letter; then a
// digit and one to four letters. Portable and other additions are not covered.
bool looksLikeCallsign(const std::string& s);

} // namespace styxmtr::dsp::transcription
