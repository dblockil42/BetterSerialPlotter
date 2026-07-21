#include <BetterSerialPlotter/EditableCombo.hpp>
#include <imgui_internal.h>
#include <string>

namespace bsp{

EditableCombo::EditableCombo() = default;

void EditableCombo::draw_input(const char* label) {
    logic_.reset_frame();

    float arrow_w = ImGui::GetFrameHeight();
    float spacing = ImGui::GetStyle().ItemInnerSpacing.x;

    ImGui::PushItemWidth(ImGui::CalcItemWidth() - arrow_w - spacing);
    bool entered = ImGui::InputText(label, logic_.buffer(), logic_.buffer_size(),
        ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll, NULL, NULL);
    bool deactivated = ImGui::IsItemDeactivated();
    ImGui::PopItemWidth();

    input_id_ = ImGui::GetItemID();

    if (ImGui::IsItemActivated()) {
        open_popup_ = true;
        logic_.on_activate();
    }

    if (entered) {
        logic_.on_enter();
    } else if (ImGui::IsItemDeactivatedAfterEdit()) {
        logic_.on_deactivate_after_edit();
    }

    float input_min_x = ImGui::GetItemRectMin().x;

    ImGui::SameLine(0, spacing);
    if (ImGui::ArrowButton((std::string(label) + "_arrow").c_str(), ImGuiDir_Down)) {
        open_popup_ = true;
        logic_.on_activate();
        ImGuiInputTextState* state = ImGui::GetInputTextState(input_id_);
        if (state) state->SelectAll();
    }

    popup_pos_ = ImVec2(input_min_x, ImGui::GetItemRectMax().y);

    popup_id_ = ImGui::GetID((std::string(label) + "_popup").c_str());

    if (open_popup_) {
        ImGui::OpenPopupEx(popup_id_);
        open_popup_ = false;
        popup_opened_frame_ = ImGui::GetFrameCount();
    }

    if (ImGui::IsPopupOpen(popup_id_, ImGuiPopupFlags_None) &&
        ImGui::GetFrameCount() > popup_opened_frame_) {
        if (deactivated && !ImGui::IsMouseClicked(0)) {
            logic_.request_close();
        }
    }
}

bool EditableCombo::begin_popup(const char* label) {
    ImGuiWindowFlags popup_flags =
        ImGuiWindowFlags_ChildWindow |
        ImGuiWindowFlags_NoFocusOnAppearing |
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoNav;

    ImGui::SetNextWindowPos(popup_pos_);
    popup_open_ = ImGui::BeginPopupEx(popup_id_, popup_flags);

    if (popup_open_) {
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());

        if (ImGui::GetFrameCount() > popup_opened_frame_) {
            if (ImGui::IsMouseClicked(0)) {
                bool mouse_over_popup = false;
                ImGuiContext& g = *ImGui::GetCurrentContext();
                for (int i = 0; i < g.OpenPopupStack.Size; i++) {
                    ImGuiWindow* popup_win = g.OpenPopupStack[i].Window;
                    if (popup_win) {
                        ImVec2 r_min = popup_win->Pos;
                        ImVec2 r_max(popup_win->Pos.x + popup_win->Size.x, popup_win->Pos.y + popup_win->Size.y);
                        if (ImGui::IsMouseHoveringRect(r_min, r_max)) {
                            mouse_over_popup = true;
                            break;
                        }
                    }
                }
                if (!mouse_over_popup) {
                    logic_.request_close();
                }
            }
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                logic_.request_close();
            }
            if (logic_.is_committed()) {
                logic_.request_close();
            }
        }
    }

    return popup_open_;
}

void EditableCombo::end_popup() {
    if (popup_open_) {
        if (logic_.is_close_requested()) {
            int popup_idx = ImGui::GetCurrentContext()->BeginPopupStack.Size - 1;
            ImGui::ClosePopupToLevel(popup_idx, false);
        }
        ImGui::EndPopup();
        popup_open_ = false;
    }
}

bool EditableCombo::committed() const {
    return logic_.is_committed();
}

const char* EditableCombo::text() const {
    return logic_.text();
}

void EditableCombo::set_text(const char* s) {
    logic_.set_text(s);
}

bool EditableCombo::input_active() const {
    return ImGui::GetCurrentContext()->ActiveId == input_id_;
}

char* EditableCombo::buffer() {
    return logic_.buffer();
}

int EditableCombo::buffer_size() const {
    return logic_.buffer_size();
}

} // namespace bsp
