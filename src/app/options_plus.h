// Is Logi Options+ running? Then StyXmtr leaves the MX Creative Console alone:
// both on the device at once would mean every turn counts twice, and Options+
// sets up the redirection of the keys itself.
//
// We look for the Options+ services that talk to the devices: the agent
// logioptionsplus_agent and the plugin service LogiPluginService (it draws the
// display keys). Options+ does not exist on Linux. On the Mac,
// LogiPluginServiceNative is added, and the agent hangs off launchd
// (com.logi.cp-dev-mgr).

#pragma once

namespace styxmtr::app {

bool optionsPlusRunning();
// Stops the service: closing the Options+ window is not enough, the service
// keeps driving the devices. It comes back with the next system start (on
// Windows the OptionsPlusUpdaterService starts it). true if none is running
// afterwards.
bool stopOptionsPlus();

// macOS: may StyXmtr read input devices? Over Bluetooth the dialpad also
// registers as a mouse, and macOS opens such devices only with the "Input
// Monitoring" permission (on the Mac mini: "not permitted"; with the permission
// it worked). The keypad on USB does not need it. Because every beta is signed
// anew, macOS asks again for each one. Elsewhere always true.
bool inputMonitoringGranted();
// Shows the system dialog for the permission (only the first time per
// signature, nothing after that). No effect elsewhere.
void requestInputMonitoring();

} // namespace styxmtr::app
