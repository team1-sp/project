#pragma once

// What Enter, Esc and ✕ do in a dialog (US-35.1, srs.fr.35.1 to 35.3, 35.13), without a window.

namespace editor {

// Which rule a dialog follows.
enum class DialogRule {
    General,     // Enter triggers the primary button (srs.fr.35.1)
    Destructive, // the primary button deletes or cannot be undone: Enter cancels (srs.fr.35.13)
};

// The dialog's keys and ✕ in this frame.
struct DialogInput {
    bool enter = false;
    bool escape = false;
    bool closeClicked = false; // ✕
};

enum class DialogAnswer { None, Primary, Cancel };

// The button that `input` stands for. With an invalid field the primary button is disabled, and so
// is Enter (srs.fr.35.3).
[[nodiscard]] DialogAnswer dialogAnswer(DialogRule rule, const DialogInput& input,
                                        bool primaryEnabled = true);

} // namespace editor
