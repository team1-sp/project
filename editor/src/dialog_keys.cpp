#include "editor/dialog_keys.hpp"

namespace editor {

DialogAnswer dialogAnswer(DialogRule rule, const DialogInput& input, bool primaryEnabled) {
    if (input.escape || input.closeClicked) {
        return DialogAnswer::Cancel;
    }
    if (!input.enter) {
        return DialogAnswer::None;
    }
    if (rule == DialogRule::Destructive) {
        return DialogAnswer::Cancel;
    }
    return primaryEnabled ? DialogAnswer::Primary : DialogAnswer::None;
}

} // namespace editor
