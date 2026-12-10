#include <codecvt>
#include <locale>
#include <iostream>
#include <filesystem>
#include <system_error>
#ifdef _WIN32
#include <windows.h>
#endif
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

    if (acquisition_active) {

        time = static_cast<float>(
            program_clock.get_elapsed_time().as_seconds()
        );

        if (time >= static_cast<float>(acquisition_time_sec)) {

            // Stop the plot exactly at the requested acquisition time
            time = static_cast<float>(acquisition_time_sec);

            acquisition_active = false;
            serial_manager.close_serial();
            {
                std::lock_guard<std::mutex> lock(serial_manager.mtx);
                data_manager.sync();
            }
            data_actions_enabled = true;
            allow_loadconfig_firsttime = false;
        }
    }

    if (glfwGetWindowAttrib(m_window, GLFW_ICONIFIED)) {
        glfwWaitEventsTimeout(0.05);
        return;
    }

    //set_vsync(true);
    //set_frame_limit(mahi::util::hertz(40));

    set_vsync(true);

    if (acquisition_active ||
        glfwGetWindowAttrib(m_window, GLFW_FOCUSED)) {
        set_frame_limit(mahi::util::hertz(40));
    }
    else {
        set_frame_limit(mahi::util::hertz(10));
    }


    constexpr ImGuiWindowFlags padding_flag = ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoTitleBar;
    auto w_size = get_window_size();
    ImGui::BeginFixed("Better Serial Plotter", {0,0}, {w_size.x, w_size.y}, padding_flag);

    io = ImGui::GetIO();
    ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
    data_panel.render();
    
    ImGui::SameLine();
    
    ImGui::BeginGroup();
    ImGui::BeginDisabled(acquisition_active);
    serial_manager.render();
    ImGui::EndDisabled();

    // bool was_paused = plot_monitor.paused;
    // if (ImGui::Button("Plot All Data")) plot_monitor.plot_all_data(); ImGui::SameLine();
    // if (ImGui::Button(plot_monitor.paused ? "Resume" : "Pause")) plot_monitor.paused = !plot_monitor.paused; ImGui::SameLine();
    // if (ImGui::Button("Export CSV")) plot_monitor.export_data(); 
    // ImGui::SameLine();
    // if (ImGui::Button("Save Config")) serialize();
    // ImGui::SameLine();
    // if (ImGui::Button("Load Config")) deserialize();
    //bool was_paused = plot_monitor.paused;
    ImGui::BeginDisabled(acquisition_active);
    if (ImGui::Button("Start Acquisition")) {
        // Clear old data and restart plot time
        serial_manager.reset_read();
        time = 0.0f;
        program_clock.restart();

        data_actions_enabled = false;
        allow_loadconfig_firsttime = false;
        // Open the port if it is currently closed
        if (!serial_manager.serial_started) {
            serial_manager.begin_serial();
        }
        acquisition_active = serial_manager.serial_started;
        if (acquisition_active)
            show_workflow_instructions = false;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Stop / Close Comport")) {
        acquisition_active = false;
        serial_manager.close_serial();
        {
            std::lock_guard<std::mutex> lock(serial_manager.mtx);
            data_manager.sync();
        }
        data_actions_enabled = true;
        allow_loadconfig_firsttime = false;
    }
    ImGui::SameLine();

    if (ImGui::Button("Plot All Data"))
        plot_monitor.plot_all_data();

    ImGui::SameLine();
    ImGui::BeginDisabled(!data_actions_enabled);
    if (ImGui::Button("Export CSV"))
        plot_monitor.export_data();
    ImGui::EndDisabled();

    ImGui::SameLine();
#ifdef BSP_ENABLE_MATLAB
    ImGui::BeginDisabled(!data_actions_enabled);
#else
    ImGui::BeginDisabled(true);
#endif
    if (ImGui::Button("Plot in Matlab"))
        plot_monitor.plot_in_matlab();
    ImGui::EndDisabled();

    ImGui::BeginDisabled(!data_actions_enabled);    
    ImGui::SameLine();
    if (ImGui::Button("Save Config"))
        serialize();
    ImGui::EndDisabled();

    ImGui::BeginDisabled(acquisition_active);    
    ImGui::SameLine();
    if (ImGui::Button("Load Config"))
        deserialize();
    ImGui::EndDisabled();

    ImGui::SameLine();
    ImGui::BeginDisabled(acquisition_active);
    ImGui::PushItemWidth(100);
    ImGui::InputInt("Acquisition Time (sec)", &acquisition_time_sec);
    ImGui::PopItemWidth();
    ImGui::EndDisabled();

    if (acquisition_active) {
        float remaining =
            static_cast<float>(acquisition_time_sec) - time;
        if (remaining < 0.0f)
            remaining = 0.0f;
        ImGui::SameLine();
        ImGui::Text(
            "Acquiring - %.1f sec remaining",
            remaining
        );
    }
    else {
        ImGui::SameLine();
        if (serial_manager.serial_started)
            ImGui::Text("Serial connected");
        else
            ImGui::Text("Serial disconnected");
    }

    if (acquisition_time_sec < 1)
        acquisition_time_sec = 1;

    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - ImGui::CalcTextSize("Points: 0000000").x);
    int total_points = 0;
    for (const auto& d : data_manager.get_all_data())
        total_points += d.Data.size();
    ImGui::Text("Points: %d", total_points);

    ImGui::BeginDisabled(acquisition_active);
    ImGui::PushItemWidth(120);
    ImGui::InputInt("Max Points", &max_export_points);
    ImGui::PopItemWidth();
    ImGui::EndDisabled();
    if (max_export_points < 100)
        max_export_points = 100;
    
//    if(serial_manager.baud_status){
        if (ImGui::BeginTabBar("MainAreaTabs")){
            // if (ImGui::BeginTabItem("Plots")){
            //     plot_monitor.render();
            //     ImGui::EndTabItem();
            // }
            if (ImGui::BeginTabItem("Plots")){

                if (show_workflow_instructions) {

                    ImGui::Spacing();

                    ImGui::Text("Standard Work Flow:");
                    ImGui::Spacing();

                    ImGui::TextWrapped(
                        "1. Get your F28379D code running and sending data over the serial port."
                    );

                    ImGui::Spacing();

                    ImGui::TextWrapped(
                        "2. Select the serial port (COM on Windows, ttyS or ttyUSB on Linux)."
                    );

                    ImGui::Spacing();

                    ImGui::TextWrapped(
                        "3. Press Start Acquisition. "
                        "You should see data values changing in the upper left of this window."
                    );

                    ImGui::Spacing();

                    ImGui::TextWrapped(
                        "4. Click Plot All Data to plot all of your data in one plot. "
                        "If you loaded a previous configuration, you may not need this step."
                    );

                    ImGui::Spacing();

                    ImGui::TextWrapped(
                        "5. Set up which data signals you would like to plot and create additional plots, 'Add Plot' button, if needed. "
                        "Before the next acquisition, you can adjust Acquisition Time and Max Points for export. "
                        "10000 samples at a 0.005 second sample period represent approximately 50 seconds."
                    );

                    ImGui::Spacing();

#ifdef BSP_ENABLE_MATLAB
                    ImGui::TextWrapped(
                        "6. In MATLAB, run setupBetterSerialPlotter.m."
                    );

                    ImGui::Spacing();

                    ImGui::TextWrapped(
                        "7. When the BSP plots are set up the way you want, press Plot in Matlab to send the data to MATLAB."
                    );

#else
                    ImGui::TextWrapped("6. Use Export CSV to save your data. MATLAB support is not enabled in this build.");
#endif

                    ImGui::Spacing();

                    ImGui::TextWrapped(
#ifdef BSP_ENABLE_MATLAB
                        "8. "
#else
                        "7. "
#endif
                        "If you would like to reuse your plot setup later, press Save Config. "
                        "On a future run of BSP, press Load Config to restore that setup."
                    );
                }
                else {
                    plot_monitor.render();
                }

                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("SerialMonitor")){
                serial_monitor.render();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
//    }

    if (!acquisition_active)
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

static std::string get_executable_directory()
{
#ifdef _WIN32
    char path[MAX_PATH];

    DWORD length = GetModuleFileNameA(
        NULL,
        path,
        MAX_PATH
    );

    if (length == 0 || length >= MAX_PATH)
        return "";

    return std::filesystem::path(path)
        .parent_path()
        .string();
#elif defined(__linux__)
    std::error_code ec;
    const auto path = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (ec) return "";
    return path.parent_path().string();
#else
    return "";
#endif
}


// void BSP::serialize(){
//     std::string filepath;
//     auto result = mahi::gui::save_dialog(filepath, {{"Config File", "json"}}, "", "bsp_config");
//     if (result == mahi::gui::DialogResult::DialogOkay){
//         mahi::util::print("Path: {}",filepath);
        
//         BSPData bsp_data;

//         // std::cout << bsp_data.serial_manager.comport_num << ", " << bsp_data.serial_manager.baud_rate << std::endl;

//         {
//             std::lock_guard<std::mutex> lock(mtx);
//             // std::cout << "pre this" << std::endl;
//             bsp_data = BSPData(this);
//             // std::cout << "post this" << std::endl;

//             // std::cout << bsp_data.serial_manager.comport_num << ", " << bsp_data.serial_manager.baud_rate << std::endl;
//         }

//         nlohmann::json j_out;

//         j_out["bsp_data"] = bsp_data;

//         std::ofstream ofile(filepath);
        
//         ofile << j_out;

//         ofile.close();
//     }
// }

void BSP::serialize(){
    std::string filepath;
    std::string default_path = get_executable_directory();

    auto result = mahi::gui::save_dialog(
        filepath,
        {{"Config File", "json"}},
        default_path,
        "bsp_config"
    );

    if (result == mahi::gui::DialogResult::DialogOkay){
        mahi::util::print("Path: {}",filepath);
        
        BSPData bsp_data;

        {
            std::lock_guard<std::mutex> lock(mtx);
            bsp_data = BSPData(this);
        }

        nlohmann::json j_out;

        j_out["bsp_data"] = bsp_data;

        std::ofstream ofile(filepath);
        
        ofile << j_out;

        ofile.close();
    }
}

void BSP::deserialize(){
    std::string default_path = get_executable_directory();

    auto result = mahi::gui::open_dialog(
        deserialize_filepath,
        {{"Config File", "json"}},
        default_path
    );

    if (result == mahi::gui::DialogResult::DialogOkay){
        std::lock_guard<std::mutex> lock(mtx);
        mahi::util::print("Path: {}",deserialize_filepath);
        deserialize_success = true;
    }
}

void BSP::complete_deserialize(){
    serial_manager.close_serial();

    show_workflow_instructions = false;
    std::ifstream ifile(deserialize_filepath);
    nlohmann::json j_in;
    ifile >> j_in;
    auto bsp_data = j_in["bsp_data"].get<BSPData>(); 

    ifile.close();

    data_manager.replace_all(bsp_data.all_data);
    data_manager.replace_info(bsp_data.all_data_info);
    max_export_points = bsp_data.max_export_points;
    acquisition_time_sec = bsp_data.acquisition_time_sec;
    plot_monitor = bsp_data.plot_monitor;
    plot_monitor.gui = this;
    for (auto &plot : plot_monitor.all_plots)
    {
        plot.plot_monitor = &plot_monitor;
    }


    serial_manager = bsp_data.serial_manager;
    serial_manager.gui = this;

    serial_manager.serial_started = false;

    serial_manager.comport_num =
        bsp_data.serial_manager.comport_num;

    serial_manager.baud_rate =
        bsp_data.serial_manager.baud_rate;

    serial_manager.serial_status = false;
    serial_manager.baud_status = false;
    time = 0.0f;

    acquisition_active = false;
    data_actions_enabled = false;
    allow_loadconfig_firsttime = false;

    // serial_manager = bsp_data.serial_manager;
    // serial_manager.gui = this;
    // serial_manager.serial_started = true;
    // // this is to try to use the comport
    // serial_manager.comport_num = bsp_data.serial_manager.comport_num;
    // serial_manager.baud_rate = bsp_data.serial_manager.baud_rate;
    // serial_manager.begin_serial();
    // serial_manager.reset_read();
    //program_clock.restart();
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