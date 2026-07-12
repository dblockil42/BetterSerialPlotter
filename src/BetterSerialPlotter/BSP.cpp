#include <codecvt>
#include <locale>
#include <iostream>
#include <BetterSerialPlotter/BSP.hpp>
#include <BetterSerialPlotter/Utility.hpp>
#include <Mahi/Gui.hpp>
#include <Mahi/Util.hpp>
#include <regex>
#include <thread>
#include <nlohmann/json.hpp>
#include <BetterSerialPlotter/Serialization.hpp>

namespace bsp{

BSP::BSP(/* args */) : 
    mahi::gui::Application(1260,720,"Better Serial Plotter",true),
    data_panel(this),
    serial_manager(this),
    plot_monitor(this),
    serial_monitor(this),
    PrintBuffer(200)
{
    program_clock.restart();
    auto &app_colors = ImGui::GetStyle().Colors;
    app_colors[ImGuiCol_ChildBg] = PalleteBlueGray; // child window bg
    ImGui::GetStyle().AntiAliasedFill = true;
    ImPlot::GetStyle().AntiAliasedLines = true;
    ImGui::DisableViewports();

    on_window_resized.connect(this, &BSP::window_resize_handler); 
}

BSP::~BSP()
{
    serial_manager.close_serial();
}

void BSP::window_resize_handler(int width, int height) {
    was_resizing = true;
}

void BSP::update(){
    if(serial_manager.serial_status){
        std::lock_guard<std::mutex> lock(serial_manager.mtx);
        data_manager.sync();
    }

    time = static_cast<float>(program_clock.get_elapsed_time().as_seconds());

    if (glfwGetWindowAttrib(m_window, GLFW_ICONIFIED)) {
        while (glfwGetWindowAttrib(m_window, GLFW_ICONIFIED))
            glfwWaitEvents();
        return;
    }

    if (glfwGetWindowAttrib(m_window, GLFW_FOCUSED)) {
        set_vsync(true);
    } else {
        set_frame_limit(mahi::util::hertz(0));
        if (has_recent_data())
            glfwWaitEventsTimeout(1.0 / 60.0);
        else
            glfwWaitEventsTimeout(0.5);
    }

constexpr ImGuiWindowFlags padding_flag = ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoTitleBar;
    auto w_size = get_window_size();
    ImGui::BeginFixed("Better Serial Plotter", {0,0}, {w_size.x, w_size.y}, padding_flag);

    io = ImGui::GetIO();
    ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
    data_panel.render();
    
    ImGui::SameLine();
    
    ImGui::BeginGroup();
    serial_manager.render();

    bool was_paused = plot_monitor.paused;
    if (ImGui::Button("Plot All Data")) plot_monitor.plot_all_data(); ImGui::SameLine();
    if (ImGui::Button(plot_monitor.paused ? "Resume" : "Pause")) plot_monitor.paused = !plot_monitor.paused; ImGui::SameLine();
    if (ImGui::Button("Export CSV")) plot_monitor.export_data(); 
    ImGui::SameLine();
    if (ImGui::Button("Save Config")) serialize();
    ImGui::SameLine();
    if (ImGui::Button("Load Config")) deserialize();
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - ImGui::CalcTextSize("Points: 0000000").x);
    int total_points = 0;
    for (const auto& d : data_manager.get_all_data())
        total_points += d.Data.size();
    ImGui::Text("Points: %d", total_points);
    if (plot_monitor.paused && !was_paused){
        for (auto &plot : plot_monitor.all_plots){
            plot.update_paused_data();
        }
        plot_monitor.paused_time = time;
    }
    
    if(serial_manager.baud_status){
        if (ImGui::BeginTabBar("MainAreaTabs")){
            if (ImGui::BeginTabItem("Plots")){
                plot_monitor.render();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("SerialMonitor")){
                serial_monitor.render();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }

    serial_manager.render_popup();

    ImGui::EndGroup();
    
    ImGui::End();
    
    if(!open) quit();
    if (deserialize_success){
        complete_deserialize();
        deserialize_success = false;
    }    
    // std::cout << "end update\n";
}

void BSP::append_all_data(std::vector<float> curr_data){
    data_manager.append_data(curr_data, 
        static_cast<float>(program_clock.get_elapsed_time().as_seconds()), 
        plot_colors);
}

std::optional<std::reference_wrapper<ScrollingData>> BSP::get_data(char identifier){
    return data_manager.get_data(identifier);
}

std::string BSP::get_name(char identifier){
    return data_manager.get_name(identifier);
}

ImVec4 BSP::get_color(char identifier){
    return data_manager.get_color(identifier);
}

std::vector<ScrollingData>& BSP::get_all_data(){
    return data_manager.get_all_data();
}

std::unordered_map<char,DataInfo>& BSP::get_all_data_info(){
    return data_manager.get_all_data_info();
}

void BSP::serialize(){
    std::string filepath;
    auto result = mahi::gui::save_dialog(filepath, {{"Config File", "json"}}, "", "bsp_config");
    if (result == mahi::gui::DialogResult::DialogOkay){
        mahi::util::print("Path: {}",filepath);
        
        BSPData bsp_data;

        // std::cout << bsp_data.serial_manager.comport_num << ", " << bsp_data.serial_manager.baud_rate << std::endl;

        {
            std::lock_guard<std::mutex> lock(mtx);
            // std::cout << "pre this" << std::endl;
            bsp_data = BSPData(this);
            // std::cout << "post this" << std::endl;

            // std::cout << bsp_data.serial_manager.comport_num << ", " << bsp_data.serial_manager.baud_rate << std::endl;
        }

        nlohmann::json j_out;

        j_out["bsp_data"] = bsp_data;

        std::ofstream ofile(filepath);
        
        ofile << j_out;

        ofile.close();
    }
}

void BSP::deserialize(){
    auto result = mahi::gui::open_dialog(deserialize_filepath, {{"Config File", "json"}});
    if (result == mahi::gui::DialogResult::DialogOkay){
        std::lock_guard<std::mutex> lock(mtx);
        mahi::util::print("Path: {}",deserialize_filepath);
        deserialize_success = true;
    }
}

void BSP::complete_deserialize(){
    serial_manager.close_serial();

    std::ifstream ifile(deserialize_filepath);
    nlohmann::json j_in;
    ifile >> j_in;
    auto bsp_data = j_in["bsp_data"].get<BSPData>(); 

    ifile.close();

    data_manager.replace_all(bsp_data.all_data);
    data_manager.replace_info(bsp_data.all_data_info);

    plot_monitor = bsp_data.plot_monitor;
    plot_monitor.gui = this;
    for (auto &plot : plot_monitor.all_plots)
    {
        plot.plot_monitor = &plot_monitor;
    }

    serial_manager = bsp_data.serial_manager;
    serial_manager.gui = this;
    serial_manager.serial_started = true;
    // this is to try to use the comport
    serial_manager.comport_num = bsp_data.serial_manager.comport_num;
    serial_manager.baud_rate = bsp_data.serial_manager.baud_rate;
    serial_manager.begin_serial();
    serial_manager.reset_read();

    program_clock.restart();
    std::cout << "done deserializing";
}

float BSP::get_current_time() const {
    return static_cast<float>(program_clock.get_elapsed_time().as_seconds());
}

bool BSP::has_recent_data() const {
    const auto& all_data = data_manager.get_all_data();
    for (const auto& sd : all_data) {
        if (sd.Data.empty()) continue;
        float last_x = sd.get_back().x;
        for (const auto& plot : plot_monitor.all_plots) {
            if (plot.x_axis_realtime && (time - last_x) < plot.time_frame)
                return true;
        }
    }
    return false;
}

} // namespace bsp