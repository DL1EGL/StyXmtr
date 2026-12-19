// Which scene graph renderer StyXmtr asks Qt Quick for.
//
// Measured on 19 Dec 2026 on the Pi 5 (0.8.1b9, real QO-100 at 0.768 MS/s,
// layout 2): with OpenGL ES StyXmtr took 58-60 % of a core, with the software
// renderer 50 %, at the same picture (29.0 against 27.8 frames per second, same
// screenshots, the multimedia beacon's web view included). The waterfall and the
// spectrum are painted with QPainter on the CPU anyway; with OpenGL that picture
// is then uploaded as a texture every frame, which costs more than it saves.
// Vulkan was no better than OpenGL.
//
// So on Linux on ARM (the Raspberry Pi) the software renderer is the default.
// Whoever sets QT_QUICK_BACKEND or QSG_RHI_BACKEND decides themselves, e.g.
// QSG_RHI_BACKEND=opengl for the previous behaviour. Windows, macOS and Linux on
// x86 stay as they were.
#pragma once

namespace styxmtr::app {

// True if the software renderer should be chosen: on Linux on ARM, unless one
// of the two environment variables is set (non-empty).
bool softwareRendererByDefault(bool linuxOnArm, bool quickBackendSet, bool rhiBackendSet);

// Applies the choice for this machine before the first window; true if the
// software renderer was chosen.
bool applyRenderChoice();

} // namespace styxmtr::app
