#include "engine/core/fullscreen_switch.hpp"

namespace engine {

FullscreenSwitchSteps FullscreenSwitch::toggle(bool maximizedNow) {
    FullscreenSwitchSteps steps;
    if (!fullscreen_) {
        steps.restoreFirst = maximizedNow;
        wasMaximized_ = maximizedNow;
        fullscreen_ = true;
    } else {
        steps.maximizeAfter = wasMaximized_;
        wasMaximized_ = false;
        fullscreen_ = false;
    }
    return steps;
}

} // namespace engine
