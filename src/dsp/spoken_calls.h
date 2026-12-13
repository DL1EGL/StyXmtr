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
//
// Locators (QTH locators, Maidenhead) are spelled the same way: "Juliet Oscar 31
// India Echo" becomes JO31IE, "Juliet Oscar three one" JO31. Full locators are
// looked for before callsigns, because "Oscar 31 India Echo" has the shape of a
// callsign too; short ones only in the words no callsign took, so "Delta Lima One
// Echo Golf Lima 73" stays DL1EGL 73 and gives no locator GL73. A locator needs
// two alphabet words and three words in all, like a callsign.
#pragma once

#include <string>
#include <vector>

namespace styxmtr::dsp::transcription {

struct CallsignResult {
    std::string text;                   // with the callsigns written as such
    std::vector<std::string> callsigns; // all in the text, in order, without repeats
    std::vector<std::string> locators;  // likewise
};

CallsignResult spokenCallsigns(const std::string& text);

// Prefix of one or two letters, or letter and digit, or digit and letter; then a
// digit and one to four letters. Portable and other additions are not covered.
bool looksLikeCallsign(const std::string& s);

// Field A-R twice, square two digits, optionally subsquare A-X twice: JO31, JO31IE.
bool looksLikeLocator(const std::string& s);

} // namespace styxmtr::dsp::transcription
