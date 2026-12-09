#include <BetterSerialPlotter/EditableComboLogic.hpp>

#include <cstring>

namespace bsp {

EditableComboLogic::EditableComboLogic() = default;

void EditableComboLogic::reset_frame() {
    committed_ = false;
    close_requested_ = false;
}

void EditableComboLogic::on_activate() {
    close_requested_ = false;
}

void EditableComboLogic::on_enter() {
    committed_ = true;
    close_requested_ = true;
}

void EditableComboLogic::on_deactivate_after_edit() {
    committed_ = true;
    close_requested_ = true;
}

void EditableComboLogic::request_close() {
    close_requested_ = true;
}

bool EditableComboLogic::is_committed() const {
    return committed_;
}

bool EditableComboLogic::is_close_requested() const {
    return close_requested_;
}

const char* EditableComboLogic::text() const {
    return text_buffer_;
}

void EditableComboLogic::set_text(const char* text) {
    if (!text) {
        text_buffer_[0] = '\0';
        return;
    }
    if (text == text_buffer_) return;
    std::strncpy(text_buffer_, text, kBufferSize - 1);
    text_buffer_[kBufferSize - 1] = '\0';
}

char* EditableComboLogic::buffer() {
    return text_buffer_;
}

int EditableComboLogic::buffer_size() const {
    return static_cast<int>(kBufferSize);
}

} // namespace bsp
