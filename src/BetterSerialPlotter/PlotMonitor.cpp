#include <BetterSerialPlotter/PlotMonitor.hpp>
#include <BetterSerialPlotter/BSP.hpp>
#include <iostream>
#include <Mahi/Util/Logging/Csv.hpp>
#include <array>
#include <Mahi/Util/Random.hpp>
#include <Mahi/Util/Print.hpp>
#include <thread>
#ifdef BSP_ENABLE_MATLAB
#include "MatlabEngine.hpp"
#include "MatlabDataArray.hpp"

#ifdef _WIN32
#include <Windows.h>
#endif
#endif // BSP_ENABLE_MATLAB

using namespace mahi::util;

namespace bsp{

#ifdef BSP_ENABLE_MATLAB
namespace {
void show_matlab_message(const char* message, const char* title, bool error)
{
#ifdef _WIN32
    MessageBoxA(NULL, message, title,
                MB_OK | (error ? MB_ICONERROR : MB_ICONINFORMATION));
#else
    std::cerr << title << (error ? " (error): " : ": ")
              << message << '\n';
#endif
}
} // namespace
#endif


PlotMonitor::PlotMonitor(BSP* gui_): 
    Widget(gui_)
    {
        all_plots.emplace_back(this);
    }

void PlotMonitor::render(){

    for (auto i = 0; i < all_plots.size(); i++){
        all_plots[i].make_plot(paused ? paused_time : gui->time, i);
    }
    
    ImGui::PushStyleColor(ImGuiCol_Button,gui->PalleteBlue);

    if(ImGui::Button("Add Plot")) {
        all_plots.emplace_back(this);
        all_plots[all_plots.size()-1].name = "Plot " + std::to_string(all_plots.size());
    }
    ImGui::PopStyleColor();
    if (all_plots.size() > 1){
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button,gui->PalleteRed);
        if(ImGui::Button("Remove Plot")) {
            all_plots.pop_back();
        }
        ImGui::PopStyleColor();
    }
}

void PlotMonitor::plot_all_data(){
    for (const auto &i : gui->get_all_data()){
        all_plots[0].add_identifier(i.identifier);
    }
}

void PlotMonitor::export_data(){
    std::string filepath;
    auto result = mahi::gui::save_dialog(filepath, {{"CSV", "csv"}}, "", "data.csv");
    if (result == mahi::gui::DialogResult::DialogOkay){
        auto num_datas = gui->get_all_data().size();

        if (num_datas == 0){
            std::cout << "no data to export";
            return;
        }

        //auto num_samples = gui->get_all_data()[0].Data.size();
        size_t total_samples = gui->get_all_data()[0].Data.size();

        size_t num_samples = std::min(
            total_samples,
            static_cast<size_t>(gui->max_export_points)
        );
        size_t start_sample = total_samples - num_samples;

        mahi::util::print("Path: {}",filepath);
        
        std::vector<std::string> headers;
        std::vector<std::vector<double>> all_rows;
        
        headers.reserve(num_datas+1);

        // add the names as headers for the csv file
        headers.push_back("Program Time [s]");
        for (const auto &data : gui->get_all_data()){
            headers.push_back(gui->get_name(data.identifier));
        }
        
        // // add all of the data points
        //for (auto i = 0; i < num_samples; i++){
        for (size_t i = start_sample; i < total_samples; i++){
            std::vector<double> row;
            row.reserve(num_datas+1);
            row.push_back(gui->get_all_data()[0].Data[i].x);
            for (const auto &data : gui->get_all_data()){           
                row.push_back(data.Data[i].y);
            }
            all_rows.push_back(row);
        }
        
        csv_write_row(filepath, headers);
        csv_append_rows(filepath, all_rows);
    }
}

void PlotMonitor::plot_in_matlab(){
#ifdef BSP_ENABLE_MATLAB

    // ------------------------------------------------------------
    // Look for an existing shared MATLAB session
    // ------------------------------------------------------------
    std::vector<matlab::engine::String> matlab_sessions;

    try {
        matlab_sessions = matlab::engine::findMATLAB();
    }
    catch (...) {
        show_matlab_message(
            "Unable to communicate with MATLAB.",
            "Better Serial Plotter",
            true
        );
        return;
    }

    if (matlab_sessions.empty()){
        show_matlab_message(
            "MATLAB is not available.\n\n"
            "Start MATLAB and enter:\n\n"
            "matlab.engine.shareEngine",
            "Plot in Matlab",
            false
        );
        return;
    }

    // ------------------------------------------------------------
    // Check that data exists
    // ------------------------------------------------------------
    auto &all_data = gui->get_all_data();
    size_t num_datas = all_data.size();

    if (num_datas == 0){
        show_matlab_message(
            "There is no data to send to MATLAB.",
            "Plot in Matlab",
            false
        );
        return;
    }

    size_t total_samples = all_data[0].Data.size();

    size_t num_samples = std::min(
        total_samples,
        static_cast<size_t>(gui->max_export_points)
    );

    size_t start_sample = total_samples - num_samples;

    try {

        // --------------------------------------------------------
        // Connect to MATLAB
        // --------------------------------------------------------
        std::unique_ptr<matlab::engine::MATLABEngine> matlabPtr =
            matlab::engine::connectMATLAB(matlab_sessions[0]);

        matlab::data::ArrayFactory factory;

        // --------------------------------------------------------
        // BSP_time
        // --------------------------------------------------------
        std::vector<double> time_data;
        time_data.reserve(num_samples);

        for (size_t i = start_sample; i < total_samples; i++){
            time_data.push_back(all_data[0].Data[i].x);
        }

        auto matlab_time =
            factory.createArray<double>(
                {num_samples, static_cast<size_t>(1)},
                time_data.data(),
                time_data.data() + time_data.size()
            );

        matlabPtr->setVariable(u"BSP_time", matlab_time);

        // --------------------------------------------------------
        // BSP_data1, BSP_data2, BSP_data3, ...
        // --------------------------------------------------------
        for (size_t channel = 0; channel < num_datas; channel++){

            std::vector<double> channel_data;
            channel_data.reserve(num_samples);

            for (size_t i = start_sample; i < total_samples; i++){
                channel_data.push_back(
                    all_data[channel].Data[i].y
                );
            }

            auto matlab_data =
                factory.createArray<double>(
                    {num_samples, static_cast<size_t>(1)},
                    channel_data.data(),
                    channel_data.data() + channel_data.size()
                );

            std::string variable_name =
                "BSP_data" + std::to_string(channel + 1);

            std::u16string matlab_variable_name(
                variable_name.begin(),
                variable_name.end()
            );

            matlabPtr->setVariable(
                matlab_variable_name,
                matlab_data
            );
        }

        // --------------------------------------------------------
        // Plot every data column
        // --------------------------------------------------------
        matlabPtr->eval(
            u"figure; hold on; grid on;"
        );

        for (size_t channel = 0; channel < num_datas; channel++){

            std::string plot_command =
                "plot(BSP_time, BSP_data" +
                std::to_string(channel + 1) +
                ");";

            std::u16string matlab_plot_command(
                plot_command.begin(),
                plot_command.end()
            );

            matlabPtr->eval(matlab_plot_command);
        }

        matlabPtr->eval(
            u"xlabel('Time (sec)'); "
            u"hold off;"
        );
    }

    catch (const std::exception& e){

        show_matlab_message(
            e.what(),
            "MATLAB Error",
            true
        );
    }
#else
    std::cerr << "MATLAB support is not enabled in this build.\n";
#endif
}

} // namespace bsp