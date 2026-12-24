#pragma once

// What Enter, Esc and ✕ do in a dialog (US-35.1, US-35.4; srs.fr.35.1 to 35.3, 35.13 to 35.16),
// without a window.

namespace editor {

// Which rule a dialog follows.
enum class DialogRule {
    General,     // Enter triggers the primary button (srs.fr.35.1)
    Destructive, // the primary button deletes or cannot be undone: Enter cancels (srs.fr.35.13)
    Consent,     // Enter does nothing, so that data is never sent by accident (srs.fr.35.15)
};

// The dialog's keys and ✕ in this frame.
struct DialogInput {
    bool enter = false;
    bool escape = false;
    bool closeClicked = false; // ✕
    bool control = false;      // Ctrl is held (Cmd on macOS, as in ImGui's own text fields)
    // The keyboard is in a multi-line text field: there Enter is a new line and only Ctrl+Enter
    // is the primary button (srs.fr.35.16).
    bool inMultiLineField = false;
};

enum class DialogAnswer { None, Primary, Cancel };

// The button that `input` stands for. With an invalid field the primary button is disabled, and so
// is Enter (srs.fr.35.3).
[[nodiscard]] DialogAnswer dialogAnswer(DialogRule rule, const DialogInput& input,
                                        bool primaryEnabled = true);

// The operation behind a progress dialog, such as a build (F-12).
enum class OperationState {
    Cancellable,
    NotCancellable, // it runs, but is past the point where it can stop, or is already stopping
    Stopped,        // it ended, whatever the result
};

enum class ProgressDialogAnswer { None, RequestCancel, Close };

// srs.fr.35.14: Esc and ✕ ask a running operation to stop, and the dialog closes only once it has
// stopped. Then Enter closes it too.
[[nodiscard]] ProgressDialogAnswer progressDialogAnswer(OperationState operation,
                                                        const DialogInput& input);

} // namespace editor
