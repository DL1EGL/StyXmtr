// Stand-in for freedv-backend's src/util/audio_spin_mutex.h, so that
// rade_text.cpp builds unchanged: StyXmtr feeds the text decoder outside the
// real-time audio path, so a plain mutex does.
#pragma once

#include <mutex>

using audio_spin_mutex = std::mutex;
