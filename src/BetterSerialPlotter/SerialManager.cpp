#include <BetterSerialPlotter/SerialManager.hpp>
#include <BetterSerialPlotter/BSP.hpp>
#include <iostream>
#include <codecvt>
#include <cstring>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <cstdlib>
#endif

namespace bsp{

SerialManager::SerialManager(BSP* gui_): 
    Widget(gui_),
    serial_port()
    {}

SerialManager::SerialManager(): 
    serial_port()
    {}

SerialManager::SerialManager(const SerialManager& serial_manager):
    serial_port(),
    comport_num(serial_manager.comport_num),
    baud_rate(serial_manager.baud_rate)
    {}

SerialManager& SerialManager::operator=(const SerialManager& serial_manager){
    comport_num = serial_manager.comport_num;
    baud_rate = serial_manager.baud_rate;
    return *this;
}

void SerialManager::render(){
    constexpr ImGuiWindowFlags padding_flag = ImGuiWindowFlags_AlwaysUseWindowPadding;

    ImGui::BeginChild("SerialSetup", ImVec2(-1, 36), false, padding_flag);

    ImGui::PushItemWidth(200);
    if (!port_combo_.input_active()) {
        port_combo_.set_text(get_port_name(comport_num).c_str());
    }
    bool port_color = port_combo_.input_active() ? false : (comport_valid() && strcmp(port_combo_.text(), get_port_name(comport_num).c_str()) == 0);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, port_color ? (serial_status ? gui->PalleteGreen : gui->PalleteRed) : gui->PalleteGray);
    ImGui::PushStyleColor(ImGuiCol_Header, port_color ? (serial_status ? gui->PalleteGreen : gui->PalleteRed) : gui->PalleteGray);
    port_combo_.draw_input("##comport");
    if (port_combo_.committed()) {
        std::string text(port_combo_.text());
#ifdef _WIN32
        if (text.size() > 3 && (text.substr(0, 3) == "COM" || text.substr(0, 3) == "com"))
            text = text.substr(3);
        try {
            int new_port = std::stoi(text) - 1;
            if (new_port != comport_num) {
                if (serial_started) close_serial();
                comport_num = new_port;
                serial_status = false;
                cycles_waited = 0;
                //begin_serial();
                //reset_read();
            }
        } catch (...) {}
#elif defined(__APPLE__)
        if (text != comport_num) {
            if (serial_started) close_serial();
            comport_num = text;
            serial_status = false;
            cycles_waited = 0;
            //begin_serial();
            //reset_read();
        }
#else
        try {
            int new_port = std::stoi(text);
            if (new_port != comport_num) {
                if (serial_started) close_serial();
                comport_num = new_port;
                serial_status = false;
                cycles_waited = 0;
                //begin_serial();
                //reset_read();
            }
        } catch (...) {}
#endif
    }
    ImGui::PopItemWidth();
    ImGui::PopStyleColor();
    ImGui::PopStyleColor();
    ImGui::SameLine();
    
    ImGui::PushItemWidth(200);
    if (!baud_combo_.input_active()) {
        baud_combo_.set_text(std::to_string(baud_rate).c_str());
    }
    bool baud_color = baud_combo_.input_active() ? false : (baud_rate > 0 && strcmp(baud_combo_.text(), std::to_string(baud_rate).c_str()) == 0);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, baud_color ? (baud_status ? gui->PalleteGreen : gui->PalleteRed) : gui->PalleteGray);
    ImGui::PushStyleColor(ImGuiCol_Header, baud_color ? (baud_status ? gui->PalleteGreen : gui->PalleteRed) : gui->PalleteGray);
    baud_combo_.draw_input("##baud");
    if (baud_combo_.committed()) {
        int rate = 0;
        try { rate = std::stoi(baud_combo_.text()); } catch (...) {}
        if (rate > 0 && rate != baud_rate) {
            close_serial();
            baud_rate = rate;
            baud_status = false;
            cycles_waited = 0;
            //begin_serial();
            //reset_read();
        }
    }
    ImGui::PopItemWidth();
    // ImGui::SameLine();
    // ImGui::PopStyleColor();
    // ImGui::PopStyleColor();
    // if (ImGui::Button("Close Comport")){
    //     close_serial();
    //     reset_read();
    // }

    ImGui::EndChild();
}

void SerialManager::render_popup(){
    if (port_combo_.begin_popup("##comport")){
        auto port_names = get_serial_ports();
        for (int i = 0; i < port_names.size(); i++){
            const bool com_is_selected = (comport_num == port_names[i]);
            if (ImGui::Selectable(get_port_display_name(port_names[i]).c_str(), com_is_selected)){
                if (serial_started){
                    close_serial();
                }
                comport_num = port_names[i];
                serial_status = false;
                cycles_waited = 0;
                //begin_serial();
                //reset_read();
            }
            if (com_is_selected) ImGui::SetItemDefaultFocus();
        }
        port_combo_.end_popup();
    }
    if (baud_combo_.begin_popup("##baud")){
        for (int i = 0; i < baud_rates.size(); i++){
            const bool selected = (baud_rate == baud_rates[i]);
            if (ImGui::Selectable(std::to_string(baud_rates[i]).c_str(), selected)){
                close_serial();
                baud_rate = baud_rates[i];
                baud_status = false;
                cycles_waited = 0;
                //begin_serial();
                //reset_read();
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        baud_combo_.end_popup();
    }
}

bool SerialManager::begin_serial(){
    serial_started = false;

    try{
#ifdef __APPLE__
        serial_started = serial_port.open(comport_num,baud_rate);
#else
        serial_started = serial_port.open((mahi::com::Port)(comport_num),baud_rate);
#endif
        serial_port.flush_RXTX();
    }
    catch(const std::exception& e){
        std::cerr << e.what() << '\n';
    }
    // std::thread read_thread(&BSP::read_serial,this);
    if (serial_started){
        std::thread read_thread( [this] { read_serial(); } );
#ifdef _WIN32
        DuplicateHandle(GetCurrentProcess(), read_thread.native_handle(),
                        GetCurrentProcess(), &serial_thread_handle,
                        0, FALSE, DUPLICATE_SAME_ACCESS);
#endif
        read_thread.detach();
    }
    
    return serial_started;
}

// CancelSynchronousIo is used here instead of SetCommMask(0) because
// SetCommMask(0) does not reliably wake WaitCommEvent on this Windows
// configuration — the serial thread hangs during port close.
// Only CancelSynchronousIo (cancelling the synchronous I/O on the serial
// thread) consistently wakes WaitCommEvent. Tested on Win 10/11 with MSVC.
void SerialManager::close_serial(){
    std::lock_guard<std::mutex> lock(mtx);
    serial_started = false;
    if (serial_port.is_open()) {
#ifdef _WIN32
        if (serial_thread_handle) {
            // CancelSynchronousIo(serial_thread_handle);
            // WaitForSingleObject(serial_thread_handle, INFINITE);
            // CloseHandle(serial_thread_handle);
            // serial_thread_handle = NULL;
            CancelSynchronousIo(serial_thread_handle);

            DWORD wait_result =
                WaitForSingleObject(serial_thread_handle, 500);

            if (wait_result == WAIT_TIMEOUT) {
                std::cerr << "Warning: serial thread did not exit within 1 second.\n";
            }

            CloseHandle(serial_thread_handle);
            serial_thread_handle = NULL;
        }
#endif
        serial_port.close();
    }
}

void SerialManager::reset_read(){
    std::lock_guard<std::mutex> lock(mtx);
    curr_line_buff.clear();                              
    gui->PrintBuffer.clear();
    gui->data_manager.clear();
    
    read_once = false;
}

// void SerialManager::read_serial(){
//     static unsigned char message[packet_size];
//     while(serial_started){
// #ifdef _WIN32
//     int result = -1;
//     __try {
//             result = serial_port.wait_for_event();
//         } __except(EXCEPTION_EXECUTE_HANDLER) {
//             break;
//         }
//         if (result < 0) break;
// #else
//         int result = serial_port.wait_for_event();
//         if (result < 0) break;
// #endif
//         int BytesRead = 0;
//         do{
//             BytesRead = serial_port.receive_data(message, packet_size);
//             if(BytesRead > 0 ){
//                 parse_buffer(message, BytesRead);
//                 cycles_waited = 0;
//                 serial_status = true;
//             }
//             else{
//                 if (++cycles_waited > cycle_timeout) serial_status = false;
//             }
//         } while (BytesRead > 0 && serial_started);
//         if (serial_started) {
//             glfwPostEmptyEvent();
//         }
//     }
// }


void SerialManager::read_serial(){
    static unsigned char message[packet_size];
    while(serial_started){
#ifdef _WIN32
        int result = -1;
        __try {
            result = serial_port.wait_for_event();
        }
        __except(EXCEPTION_EXECUTE_HANDLER) {
            break;
        }
        if (result < 0)
            break;
#else
        int result = serial_port.wait_for_event();
        if (result < 0)
            break;
#endif
        int BytesRead = 0;
        int read_count = 0;
        do {
            BytesRead =
                serial_port.receive_data(
                    message,
                    packet_size
                );
            if (BytesRead > 0) {
                parse_buffer(
                    message,
                    BytesRead
                );
                cycles_waited = 0;
                serial_status = true;
            }
            else {
                if (++cycles_waited > cycle_timeout)
                    serial_status = false;
            }
            read_count++;
        } while (
            BytesRead > 0 &&
            serial_started &&
            read_count < 20
        );
        if (serial_started) {
            glfwPostEmptyEvent();
        }
    }
}



void SerialManager::parse_buffer(unsigned char* buff, size_t buff_len){
    size_t seg_start = 0;
    for (size_t i = 0; i < buff_len; i++){
        if (buff[i] == 0x0a){
            if (i > seg_start) {
                curr_line_buff.append(reinterpret_cast<const char*>(buff + seg_start), i - seg_start);
            }
            if (!read_once){
                read_once = true;
                curr_line_buff.clear();
            }
            else{
                std::vector<float> curr_data = parse_line(curr_line_buff);
                gui->append_all_data(curr_data);

                {
                    std::lock_guard<std::mutex> lock(mtx);
                    gui->PrintBuffer.push_back(curr_line_buff);
                }
                curr_line_buff.clear();
                if (gui->verbose) std::cout << std::endl;
            }
            seg_start = i + 1;
        }
        else if (buff[i] == 0x0d){
            if (i > seg_start) {
                curr_line_buff.append(reinterpret_cast<const char*>(buff + seg_start), i - seg_start);
            }
            seg_start = i + 1;
        }
    }
    if (seg_start < buff_len) {
        curr_line_buff.append(reinterpret_cast<const char*>(buff + seg_start), buff_len - seg_start);
    }
}

std::vector<float> SerialManager::parse_line(const std::string& line){
    std::vector<float> curr_data;
    size_t pos = 0;
    while (pos < line.size()) {
        while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
        if (pos >= line.size()) break;
        size_t start = pos;
        while (pos < line.size() && line[pos] != ' ' && line[pos] != '\t') ++pos;
        if (pos > start) {
            char* end = nullptr;
            float val = std::strtof(line.data() + start, &end);
            if (end == (line.data() + pos)) {
                curr_data.push_back(val);
                baud_status = true;
            }
        }
    }
    return curr_data;
}

std::string SerialManager::get_port_name(BspPort port_num){
#if defined(WIN32)
    return "COM" + std::to_string(port_num + 1);
#elif defined(__APPLE__)
    return port_num;
#else
    if (port_num >= 16 && port_num <= 21){
        return "ttyUSB" + std::to_string(port_num - 16);
    } 
    else if (port_num >= 24 && port_num <= 25){
        return "ttyACM" + std::to_string(port_num - 24);
    }
#endif

}

std::string SerialManager::get_port_display_name(BspPort port_num){
    std::string name = get_port_name(port_num);
#if defined(WIN32)
    std::string friendly = get_com_port_friendly_name(port_num);
    if (!friendly.empty()) {
        name += " - " + friendly;
    }
#endif
    return name;
}

bool SerialManager::comport_valid(){
#if defined(__APPLE__)
    return comport_num != "";
#else
    return comport_num > -1;
#endif
}

} // namespace bsp