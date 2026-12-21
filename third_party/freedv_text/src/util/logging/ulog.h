// Stand-in for freedv-backend's microlog (src/util/logging/ulog.h), so that
// rade_text.cpp builds unchanged: its debug and info lines are dropped.
#pragma once

#define log_debug(...) ((void)0)
#define log_info(...) ((void)0)
#define log_warn(...) ((void)0)
#define log_error(...) ((void)0)
