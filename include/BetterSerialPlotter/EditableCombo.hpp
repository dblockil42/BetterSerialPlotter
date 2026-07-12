#pragma once

// EditableCombo — standalone editable dropdown widget.
//
// Requires imgui_internal.h for popup z-ordering. Tested with ImGui 1.80 (mahi-gui).
// Internal APIs used: OpenPopupEx, BeginPopupEx, BringWindowToDisplayFront,
// ClosePopupToLevel, GetInputTextState, GetCurrentContext()->ActiveId/OpenPopupStack.
// If upgrading ImGui, verify these APIs still exist with the same signatures.

#include <imgui.h>
#include <BetterSerialPlotter/EditableComboLogic.hpp>

namespace bsp{

class EditableCombo {
public:
    EditableCombo();

    /// Phase 1: call inside BeginChild block.
    /// Draws InputText + ArrowButton, pre-resolves popup_id_.
    void draw_input(const char* label);

    /// Phase 2: call after EndChild (after plot renders).
    /// Opens popup, returns true if visible — caller draws Selectable items
    /// and calls end_popup().
    bool begin_popup(const char* label);

    /// Must be called after begin_popup() if it returned true.
    void end_popup();

    /// True if the user pressed Enter this frame.
    bool committed() const;

    /// Get current text in the buffer.
    const char* text() const;

    /// Set the buffer contents (e.g., from external state).
    void set_text(const char* s);

    /// True if the InputText is currently being edited.
    bool input_active() const;

    /// Direct mutable buffer for InputText.
    char* buffer();
    int  buffer_size() const;

    /// Outside-click detection iterates g.OpenPopupStack to check mouse
    /// hover against each popup window's Pos+Size bounds. This does not
    /// account for popup decorations/padding beyond Pos/Size, which may
    /// cause edge-case mis-detection if ImGui's popup geometry changes.
    /// Nested popups are not supported.

private:
    EditableComboLogic logic_;
    bool open_popup_ = false;
    bool popup_open_ = false;
    int popup_opened_frame_ = -1;
    ImGuiID popup_id_ = 0;
    ImGuiID input_id_ = ~ImGuiID(0);
    ImVec2 popup_pos_ = {0, 0};
};

} // namespace bsp

