#pragma once

namespace editor {

class ConsentingQuestionSender;

// Draws the AI data consent dialog (F-11, US-33.4) while a question waits for an answer about one
// data category, and passes the user's answer on. Enter triggers no button (srs.fr.35.15); ✕ and
// Esc send nothing and keep the question (srs.fr.33.42).
class ConsentDialog {
public:
    void draw(ConsentingQuestionSender& consent);

private:
    double openedAt_ = 0.0;
};

} // namespace editor
