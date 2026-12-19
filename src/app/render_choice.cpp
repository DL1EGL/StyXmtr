#include "app/render_choice.h"

#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QtGlobal>

namespace styxmtr::app {

bool softwareRendererByDefault(bool linuxOnArm, bool quickBackendSet, bool rhiBackendSet) {
    return linuxOnArm && !quickBackendSet && !rhiBackendSet;
}

bool applyRenderChoice() {
#if defined(Q_OS_LINUX) && defined(Q_PROCESSOR_ARM)
    constexpr bool linuxOnArm = true;
#else
    constexpr bool linuxOnArm = false;
#endif
    if (!softwareRendererByDefault(linuxOnArm, !qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND"),
                                   !qEnvironmentVariableIsEmpty("QSG_RHI_BACKEND"))) {
        return false;
    }
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    return true;
}

} // namespace styxmtr::app
