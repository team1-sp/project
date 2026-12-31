#include "editor/dialog_keys.hpp"

namespace editor {

DialogAnswer dialogAnswer(DialogRule rule, const DialogInput& input, bool primaryEnabled) {
    if (input.escape || input.closeClicked) {
        return DialogAnswer::Cancel;
    }
    if (!input.enter) {
        return DialogAnswer::None;
    }
    switch (rule) {
    case DialogRule::Consent:
        return DialogAnswer::None;
    case DialogRule::Destructive:
        return DialogAnswer::Cancel;
    case DialogRule::General:
        break;
    }
    if (input.inMultiLineField && !input.control) {
        return DialogAnswer::None;
    }
    return primaryEnabled ? DialogAnswer::Primary : DialogAnswer::None;
}

ProgressDialogAnswer progressDialogAnswer(OperationState operation, const DialogInput& input) {
    const bool dismissed = input.escape || input.closeClicked;
    switch (operation) {
    case OperationState::Cancellable:
        return dismissed ? ProgressDialogAnswer::RequestCancel : ProgressDialogAnswer::None;
    case OperationState::NotCancellable:
        break;
    case OperationState::Stopped:
        return dismissed || input.enter ? ProgressDialogAnswer::Close : ProgressDialogAnswer::None;
    }
    return ProgressDialogAnswer::None;
}

} // namespace editor
