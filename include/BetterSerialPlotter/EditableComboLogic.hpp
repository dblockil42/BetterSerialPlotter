#pragma once

#include <cstddef>

namespace bsp {

// UI-independent state for an editable combo box.
class EditableComboLogic {
public:
    EditableComboLogic();

    void reset_frame();
    void on_activate();
    void on_enter();
    void on_deactivate_after_edit();
    void request_close();

    bool is_committed() const;
    bool is_close_requested() const;

    const char* text() const;
    void set_text(const char* text);
    char* buffer();
    int buffer_size() const;

private:
    static constexpr std::size_t kBufferSize = 256;
    char text_buffer_[kBufferSize] = {};
    bool committed_ = false;
    bool close_requested_ = false;
};

} // namespace bsp
