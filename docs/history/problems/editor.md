# Problems: Editor

**Append-only.** Scope: Editor panels and models, Dear ImGui, the assistant UI. How to use this folder: [README.md](README.md).

---

### PRB-007 — Chip sizes were missing or zero when measured through GroundedAssistant::prepare()
- **Date:** 2026-11-22
- **Area:** Editor / Assistant
- **Status:** Solved
- **Symptom:** `AssistantChatGroundedTest.ChipSizesAreTheBytesTheItemAddsToTheContextDocument` failed
  first with `Value of: source.has_value() Actual: false Expected: true`, then with
  `Expected: (*source) >= (std::string("bool unlocked = false;\n").size()), actual: 0 vs 23`.
- **Context:** US-33.2 `GroundedContextSizeEstimator`, headless preset.
- **Root cause:** `assembleContext()` refuses an empty question (`question is empty`); after giving
  it a text, the diagnosis in the context document shortened when evidence was attached, cancelling
  the source file's bytes.
- **Solution:** measure with a fixed placeholder question and render both documents with
  `renderContextDocument(context, Diagnosis{})`, so only the item's evidence differs.
- **How verified:** the test passes; headless 258/258 and macOS Debug 271/271 with warnings as errors.
- **Prevention:** measure one item's contribution against an otherwise identical document.
- **Keywords:** context chip size, assembleContext, question is empty, renderContextDocument, diagnosis
- **Related:** TASK-025, DEC-071, DEC-070
- **Occurrences:** US-33.2 tests

---

### PRB-84.1 — Ctrl+\ (Grid snap) does nothing on a Turkish Q keyboard
- **Date:** 2026-12-13
- **Reported by:** Elifnur Özçelik (manual test of US-17.1), recorded by claude-code/opus-5.5/us-17.1
- **Area:** Input
- **Status:** Solved (DEC-84.6)
- **Symptom:** in the Editor on Windows with a Turkish Q layout, typing the snap shortcut as the layout writes it, Ctrl with AltGr + `*` (the key right of 0, which types `\`), does not toggle the toolbar's Snap (srs.fr.17.8). The Snap button and the other tool keys (Q, W, E, R, T, Z, X) work.
- **Context:** branch `feat/us-17.1-transform-tools`, Windows 11, Turkish Q layout, Editor built with the `windows-debug` preset.
- **Root cause:** shortcuts are matched on physical keys, not on the characters a layout types. `MainWindowView` asks Dear ImGui for `ImGuiMod_Ctrl | ImGuiKey_Backslash`; rlImGui maps raylib's `KEY_BACKSLASH` to `ImGuiKey_Backslash`; GLFW on Windows names keys by scancode (`win32_init.c`: scancode `0x2B` is `GLFW_KEY_BACKSLASH`), the key that types `\` on a US layout. On Turkish Q that key types `,` and `;`, and `\` is AltGr + `*`; Windows sends AltGr as Ctrl+Alt, so the Editor sees Ctrl+Alt+Minus. Letters such as Q, W and E sit at the same place on both layouts, so they work. Ctrl+, (Preferences, srs.fr.16.18) is matched the same way: on Turkish Q it is Ctrl + the `ö` key.
- **Solution:** at first none in the code (workaround: on Turkish Q press Ctrl + the key left of Enter, labelled `,` `;`, the physical US backslash key, or click Snap). In the stack #460 review Işık Dönger asked for a new shortcut: Grid snap is now Ctrl+G, a letter key at the same place on US and Turkish Q (DEC-84.6, `requirements/changes/84.md` rewords srs.fr.17.8). Ctrl+, (Preferences) had the same problem (Ctrl + the `ö` key on Turkish Q) and is now Ctrl+Shift+E (DEC-84.8, srs.fr.16.18 reworded).
- **How verified:** by hand on 2026-12-13: Ctrl + the key left of Enter toggles Snap on and off on Turkish Q. Ctrl+G: `MainMenuTest.Toolbar_TogglesFlipTheOptionAndTheLabel` and `MainMenuTest.Shortcuts_BelongToOneCommandEach` (no other command takes Ctrl+G); by hand on Turkish Q still to do.
- **Prevention:** Q-84.1 asks how shortcuts should treat non-US layouts, for all character-key shortcuts at once (keyboard shortcuts are US-14.6, #344).
- **Keywords:** Ctrl+\, Ctrl+Backslash, ImGuiKey_Backslash, KEY_BACKSLASH, GLFW_KEY_BACKSLASH, keyboard layout, Turkish Q, AltGr, scancode, Grid snap, Ctrl+,
- **Related:** #84, #344, srs.fr.17.8, srs.fr.16.18, srs.fr.14.6, DEC-84.5, Q-84.1
- **Occurrences:**

---

### PRB-477.1 — Text comes back in a Dear ImGui text box after the code empties it
- **Date:** 2026-12-14
- **Reported by:** Arda Sarıtaş, recorded by claude-code/opus-5.5
- **Area:** Input
- **Status:** Solved
- **Symptom:** in the AI Assistant panel, Enter sends the question but the text stays in the message box, and the next message is typed after it ("FirstSecond"). Sending with the Send button empties the box.
- **Context:** Dear ImGui 1.93.0, `InputTextMultiline` over a `std::string`, `main` at 480e63d.
- **Root cause:** after a send the panel called `ImGui::ClearActiveID()` and emptied its buffer. When an edited text box loses the focus, Dear ImGui keeps a copy of its text (`InputTextDeactivateHook()`) and writes it into the buffer in the next frame, so the sent text returned. With the Send button the box had already lost the focus, and the copy was already used, before the send.
- **Solution:** keep the focus, and tell Dear ImGui to read the changed buffer: `ImGui::GetInputTextState(id)->ReloadUserBufAndMoveToEnd()`. `AssistantChatPanel::drawComposer()` does it whenever the model's draft differs from the box.
- **How verified:** `AssistantChatPanelTest` (4 tests; 3 failed before the fix).
- **Prevention:** those tests type and press Enter in the real panel through a Dear ImGui context without a window.
- **Keywords:** Dear ImGui, InputText, InputTextMultiline, ClearActiveID, InputTextDeactivateHook, InputTextDeactivatedState, ReloadUserBufAndMoveToEnd, text not cleared, Enter, AI Assistant, message box
- **Related:** #477, srs.fr.33.5, srs.fr.33.6
- **Occurrences:**

---

### PRB-566.1 — A selected row or switched-on button turns gray under the mouse
- **Date:** 2026-12-25
- **Reported by:** Arda Sarıtaş, recorded by claude-code/opus-5.6
- **Area:** Rendering
- **Status:** Solved
- **Symptom:** a clicked row turns blue, but is gray while the mouse is over it (Hierarchy, Console, Systems, combo boxes, entity picker). The same happens to buttons that are on (transform tools, Snap, Play, Grid, component filters, Game view toggles, UI scale, lock, Edit Collider).
- **Context:** Dear ImGui 1.93.0, `main` at eb19828 and the Editor stack at 64fa08ea.
- **Root cause:** Dear ImGui has one hover colour for selected and unselected items (`ImGuiCol_HeaderHovered`, `ImGuiCol_ButtonHovered`), and it replaces the selected colour. The buttons pushed only `ImGuiCol_Button`.
- **Solution:** `editor::selectable()` and `editor::toggleButton()` in `ui_style.hpp` also set the hover colour to blue while the item is selected or on.
- **How verified:** `UiStyle.Selectable_IsGrayUnderTheMouseAndStaysBlueOnceSelected` and `UiStyle.ToggleButton_IsGrayUnderTheMouseAndStaysBlueWhileOn` (both failed without the hover colour); pixel colours in the running Editor before and after.
- **Prevention:** those tests; use the two functions, not `ImGui::Selectable()` or a pushed `ImGuiCol_Button`, for anything that stays selected or on.
- **Keywords:** Dear ImGui, Selectable, HeaderHovered, ButtonHovered, hover, selected, gray, blue, Hierarchy, Systems, toolbar, toggle
- **Related:** #563, #566, srs.fr.35.4
- **Occurrences:**

---
