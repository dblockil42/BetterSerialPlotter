#include <BetterSerialPlotter/Plot.hpp>
#include <BetterSerialPlotter/PlotMonitor.hpp>
#include <BetterSerialPlotter/BSP.hpp>
#include <Mahi/Gui.hpp>
#include <iostream>
#include <array>
#include <cfloat>
#include <string>
#include <vector>
namespace bsp{

Plot::Plot(PlotMonitor* plot_monitor_): 
    plot_monitor(plot_monitor_)
    {}

Plot::Plot(): plot_monitor(nullptr){}

void Plot::make_plot(float time, int plot_num){
    ImPlot::PushStyleVar(ImPlotStyleVar_LineWeight, 3);
    ImPlot::PushStyleVar(ImPlotStyleVar_LabelPadding,ImVec2(3,2));
    ImPlot::PushStyleVar(ImPlotStyleVar_PlotPadding,ImVec2(2,2));
    ImPlot::PushStyleColor(ImPlotCol_FrameBg,ImVec4(0.33f,0.35f,0.39f,1.0f));
    // set x_axis limits if we aren't paused
    if(!plot_monitor->paused){
        float x_min = 0.0f;
        float x_max = 1.0f;

        std::vector<bool> active_other_x_indices;
        // if we are a user-variable as the x-axis, 
        if (other_x_axis && get_data(x_axis) != std::nullopt){
            // if (get_data(x_axis) != std::nullopt){
                auto other_x_data = get_data(x_axis)->get().get_y();
                active_other_x_indices = std::vector<bool>(other_x_data.size(),false);
                // if it is a realtime x-axis, get lragest data (aka most-recent time)
                if (x_axis_realtime){
                    float most_recent_time = 0.0f;
                    if (get_data(x_axis)->get().Data.size()){
                        most_recent_time = mahi::util::max_element(other_x_data);
                    }
                    x_min = most_recent_time - time_frame;
                    x_max = most_recent_time;
                    ImPlot::SetNextPlotLimitsX(x_min, x_max, ImGuiCond_Always);
                }
                // otherwise, if it is autoscale, get the min and max elements of the data
                else if(autoscale){
                    if (get_data(x_axis)->get().Data.size()){
                        x_min = mahi::util::min_element(other_x_data);
                        x_max = mahi::util::max_element(other_x_data);
                    }
                    ImPlot::SetNextPlotLimitsX(x_min, x_max, ImGuiCond_Always);
                }
                for (auto i = 0; i < other_x_data.size(); i++){
                    if (other_x_data[i] <= x_max && other_x_data[i] >= x_min){
                        active_other_x_indices[i] = true;    
                    }
                }
            // }
        }
        // otherwise, we just use time with timeframe to set x-lims
        else{
            x_min = time - time_frame;
            x_max = time;
            ImPlot::SetNextPlotLimitsX(x_min, x_max, ImGuiCond_Always);
        }
        // set y_axis limits if autoscaled
        if (autoscale){
            // vectors which contain min and max for y axis 0 and y axis 1
            std::vector<float> y_min = {0.0f,0.0f};
            std::vector<float> y_max = {1.0f,1.0f};
            std::vector<bool>  axis_exists = {false,false};

            // go through each of the variables for the plot
            for (auto it = y_axis.begin(); it != y_axis.end(); it++){
                auto data_opt = get_data(it->first);
                if (data_opt == std::nullopt) continue;
                auto& data = data_opt->get();
                if(!data.Data.empty()){
                    int n = data.Data.size();
                        for (int j = 0; j < n; j++){
                         float xv = data.Data[j].x;
                         float yv = data.Data[j].y;
                         if (((xv >= x_min && xv <= x_max) && !other_x_axis) ||
                             (other_x_axis && active_other_x_indices[j]) ){
                            if(!axis_exists[it->second]){
                                y_min[it->second] = yv;
                                y_max[it->second] = yv;
                                axis_exists[it->second] = true;
                            }
                            else if (yv < y_min[it->second]){
                                y_min[it->second] = yv;
                            }
                            else if (yv > y_max[it->second]){
                                y_max[it->second] = yv;
                            }
                        }
                    }
                }
            }
            // only if we marked axes as existing, set lims based on found values
            for (auto i = 0; i < 2; i++){            
                if (axis_exists[i]){
                    ImPlot::SetNextPlotLimitsY(y_min[i],y_max[i],ImGuiCond_Always,i);
                }
                else if(i == 0){
                    std::cout << name + " axis 0 doesn't exist\n";
                }
            }
        } else if (restore_axis_extents) {
            ImPlot::SetNextPlotLimitsY(saved_y1_min, saved_y1_max, ImGuiCond_Always, 0);
            ImPlot::SetNextPlotLimitsY(saved_y2_min, saved_y2_max, ImGuiCond_Always, 1);
        }
        restore_axis_extents = false;
    }
    
    // make plot given x and y variables
    if(ImPlot::BeginPlot(name.c_str(), other_x_axis ? plot_monitor->gui->get_name(x_axis).c_str() : "Time (s)", 0, {-1,plot_height}, ImPlotFlags_NoMenus | ImPlotFlags_YAxis2, 0, 0)){
        
        plot_data(); // see plot_data() function
        
        auto limits1 = ImPlot::GetPlotLimits(ImPlotYAxis_1);
        saved_y1_min = static_cast<float>(limits1.Y.Min);
        saved_y1_max = static_cast<float>(limits1.Y.Max);
        auto limits2 = ImPlot::GetPlotLimits(ImPlotYAxis_2);
        saved_y2_min = static_cast<float>(limits2.Y.Min);
        saved_y2_max = static_cast<float>(limits2.Y.Max);

        // make drag and drop targets for all axes and the main plot area
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("DND_PLOT")) {
                int i = *(int*)payload->Data;
                add_identifier(plot_monitor->gui->get_all_data()[i].identifier);
            }
            ImGui::EndDragDropTarget();
        }
        for (int y = 0; y < 2; ++y) {
            if (ImPlot::BeginDragDropTargetY(y)) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("DND_PLOT")) {
                    int i = *(int*)payload->Data;
                    add_identifier(plot_monitor->gui->get_all_data()[i].identifier, y);                    
                }
                ImPlot::EndDragDropTarget();
            }
        }
        if (ImPlot::BeginDragDropTargetX()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("DND_PLOT")) {
                int i = *(int*)payload->Data;
                other_x_axis = true;
                x_axis = plot_monitor->gui->get_all_data()[i].identifier;
            }
            ImPlot::EndDragDropTarget();
        }
        
        // handle x-axis resizing if hovering x-axis
        if(ImPlot::IsPlotXAxisHovered()){
            if (other_x_axis & !x_axis_realtime) paused_x_axis_modifier += plot_monitor->gui->io.MouseWheel/20.0f;
            else time_frame *= 1.0f+plot_monitor->gui->io.MouseWheel/100.0f;
        }
        // handle context menus
        if (ImGui::IsMouseReleased(1)){
            if (ImPlot::IsPlotHovered()){
                ImGui::OpenPopup("##BSPPlotContext");
            }

            else if (ImPlot::IsPlotXAxisHovered()){
                ImGui::OpenPopup("##XAxisContext"); // not yet implemented
            }

            else if (ImPlot::IsPlotYAxisHovered(0)){
                ImGui::OpenPopup("##YAxis0Context"); // not yet implemented
            }

            else if (ImPlot::IsPlotYAxisHovered(1)){
                ImGui::OpenPopup("##YAxis1Context"); // not yet implemented
            }
        }

        // context menu for right clicking main area
        if(ImGui::BeginPopup("##BSPPlotContext")){
            // add data to plot
            if ((ImGui::BeginMenu("Add Data"))){
                for (auto i = 0; i < plot_monitor->gui->get_all_data().size(); i++){
                    ImPlot::ItemIcon(plot_monitor->gui->get_color(plot_monitor->gui->get_all_data()[i].identifier)); ImGui::SameLine();
                    if(ImGui::BeginMenu(plot_monitor->gui->get_name(plot_monitor->gui->get_all_data()[i].identifier).c_str())){
                        // add based on y axis
                        for (auto y = 0; y < 2; y++){
                            char menu_item_name[16];
                            snprintf(menu_item_name, sizeof(menu_item_name), "Y-Axis %i", y);
                            if(ImGui::MenuItem(menu_item_name)){
                                add_identifier(plot_monitor->gui->get_all_data()[i].identifier,y);
                            }
                        }
                        // add to x axis
                        if(ImGui::MenuItem("X-Axis")){
                            x_axis = plot_monitor->gui->get_all_data()[i].identifier;
                            other_x_axis = true;
                        }
                        ImGui::EndMenu();
                    }
                }
                ImGui::EndMenu();
            } 
            // remove data from plot
            if ((ImGui::BeginMenu("Remove Data"))){
                for (auto i = 0; i < all_plot_data.size(); i++){
                    ImPlot::ItemIcon(plot_monitor->gui->get_color(all_plot_data[i])); ImGui::SameLine();
                    if(ImGui::MenuItem((plot_monitor->gui->get_name(all_plot_data[i]) + " (y-axis " + std::to_string(y_axis[all_plot_data[i]]) + ")").c_str())){
                        remove_identifier(get_data(all_plot_data[i])->get().identifier);
                        break;
                    }
                }
                if (other_x_axis){
                    ImPlot::ItemIcon(plot_monitor->gui->get_color(x_axis));  ImGui::SameLine();
                    if(ImGui::MenuItem((plot_monitor->gui->get_name(x_axis) + " (x-axis)").c_str())){
                        other_x_axis = false;
                        x_axis = -1;
                    }
                }
                ImGui::EndMenu();
            } 
            ImGui::MenuItem("Auto Scale",0,&autoscale);
            ImGui::MenuItem("Realtime X-axis",0,&x_axis_realtime);
            ImGui::EndPopup();
        }

        // update and region of the plot for dragging to resize        
        plot_y_end = ImGui::GetWindowPos().y + ImGui::GetWindowContentRegionMax().y;
        ImPlot::EndPlot();
    }
    
    // reize plot if we are in the right area
    if (ImGui::GetMousePos().y <= plot_y_end + resize_area && ImGui::GetMousePos().y >= plot_y_end - resize_area){
        ImGui::SetMouseCursor(3);
        if (ImGui::IsMouseClicked(0)){
            is_resizing = true;
        }
    }

    if (ImGui::IsMouseReleased(0) && is_resizing){
        is_resizing = false;
        ImGui::SetMouseCursor(0);
    }

    if (is_resizing){
        plot_height += plot_monitor->gui->io.MouseDelta.y;
        ImGui::SetMouseCursor(3);
    }
    ImPlot::PopStyleColor();
    ImPlot::PopStyleVar();
    ImPlot::PopStyleVar();
    ImPlot::PopStyleVar();
    // std::cout << "end plot\n";
}

void Plot::plot_data(){
    float plot_x_min = (float)ImPlot::GetPlotLimits().X.Min;
    float plot_x_max = (float)ImPlot::GetPlotLimits().X.Max;
    for (auto i = 0; i < all_plot_data.size(); i++){
        if (get_data(all_plot_data[i]) == std::nullopt) break;
        auto &curr_data = plot_monitor->paused ? all_plot_paused_data[i] : get_data(all_plot_data[i])->get();
        auto &curr_identifier = plot_monitor->paused ? all_plot_paused_data[i].identifier : all_plot_data[i];

        ImPlot::PushStyleColor(ImPlotCol_Line,plot_monitor->gui->get_color(curr_data.identifier));
        char id[64];
        sprintf(id,"%s###%i",plot_monitor->gui->get_name(curr_data.identifier).c_str(),i);
        snprintf(id, sizeof(id), "%s###%i", plot_monitor->gui->get_name(curr_data.identifier).c_str(), i);
        ImPlot::SetPlotYAxis(y_axis[curr_identifier]);

        int plot_width = (int)ImPlot::GetPlotSize().x;
        if (plot_width <= 0) { ImPlot::PopStyleColor(); continue; }

        float range = plot_x_max - plot_x_min;
        if (range <= 0.0f) { ImPlot::PopStyleColor(); continue; }
        int num_segments = plot_width * 2;

        ImVector<float> xs, min_ys, max_ys;
        xs.reserve(num_segments * 3);
        min_ys.reserve(num_segments * 3);
        max_ys.reserve(num_segments * 3);

        bool prev_has_data = false;
        RangeQueryResult prev_result;

        // Incremental data index walk - advances monotonically across segments
        int data_idx = 0;
        while (data_idx < (int)curr_data.Data.size() && curr_data.Data[data_idx].x < plot_x_min)
            data_idx++;

        float seg_range = range / num_segments;

        for (int s = 0; s < num_segments; s++) {
            float seg_start = plot_x_min + s * seg_range;
            float seg_end   = seg_start + seg_range;
            float center    = (seg_start + seg_end) * 0.5f;

            // Scan raw Data for exact first/last y in segment range
            int di_start = data_idx;
            while (data_idx < (int)curr_data.Data.size() && curr_data.Data[data_idx].x < seg_end)
                data_idx++;

            float first_y = 0, last_y = 0, raw_min_y = FLT_MAX, raw_max_y = -FLT_MAX;
            bool has_raw = false;
            for (int di = di_start; di < data_idx; di++) {
                if (!has_raw) { first_y = curr_data.Data[di].y; has_raw = true; }
                last_y = curr_data.Data[di].y;
                if (curr_data.Data[di].y < raw_min_y) raw_min_y = curr_data.Data[di].y;
                if (curr_data.Data[di].y > raw_max_y) raw_max_y = curr_data.Data[di].y;
            }

            // Query LOD tree for min/max over segment range
            auto result = curr_data.query_range(seg_start, seg_end);

            if (result.has_data || has_raw) {
                bool lod_had_data = result.has_data;
                result.has_data = true;
                if (has_raw) {
                    result.first_y = first_y;
                    result.last_y = last_y;
                    if (!lod_had_data) {
                        // Pending batch not yet in LOD; use raw min/max
                        result.min_y = raw_min_y;
                        result.max_y = raw_max_y;
                    }
                } else {
                    // Fallback: data point may be at seg_end (exact boundary)
                    // missed by the incremental raw scan's strict < comparison
                    auto it = std::lower_bound(curr_data.Data.begin(), curr_data.Data.end(), seg_start,
                        [](const ImVec2& p, float x) { return p.x < x; });
                    for (; it != curr_data.Data.end() && it->x <= seg_end; ++it) {
                        if (!has_raw) { first_y = it->y; has_raw = true; }
                        last_y = it->y;
                        if (it->y < raw_min_y) raw_min_y = it->y;
                        if (it->y > raw_max_y) raw_max_y = it->y;
                    }
                    if (has_raw) {
                        result.first_y = first_y;
                        result.last_y = last_y;
                        if (!lod_had_data) {
                            result.min_y = raw_min_y;
                            result.max_y = raw_max_y;
                        }
                    }
                }

                if (!prev_has_data && s > 0) {
                    // Wedge at data resumption: pinch to first_y
                    xs.push_back(seg_start);
                    min_ys.push_back(result.first_y);
                    max_ys.push_back(result.first_y);
                }

                xs.push_back(center);
                min_ys.push_back(result.min_y);
                max_ys.push_back(result.max_y);

                prev_result = result;
                prev_has_data = true;
            } else {
                if (prev_has_data) {
                    // Pinch at data end: pinch to prev segment's last_y
                    xs.push_back(seg_start);
                    min_ys.push_back(prev_result.last_y);
                    max_ys.push_back(prev_result.last_y);
                }
                prev_has_data = false;
            }
        }

        if (prev_has_data) {
            // Final pinch at plot right edge
            xs.push_back(plot_x_min + range);
            min_ys.push_back(prev_result.last_y);
            max_ys.push_back(prev_result.last_y);
        }

        if (xs.size() > 0) {
            ImPlot::PushStyleColor(ImPlotCol_Fill, plot_monitor->gui->get_color(curr_data.identifier));
            ImPlot::PushStyleVar(ImPlotStyleVar_FillAlpha, 1.0f);
            ImPlot::PushStyleVar(ImPlotStyleVar_LineWeight, 2.0f);

            std::string band_id = std::string("##") + id + "_band";
            std::string min_id  = std::string("##") + id + "_min";
            std::string max_id  = std::string(id);

            // Single continuous polygon - pinch/wedge handles gap boundaries
            ImPlot::PlotShaded(band_id.c_str(), xs.Data, min_ys.Data, max_ys.Data, xs.size());
            ImPlot::PlotLine(min_id.c_str(), xs.Data, min_ys.Data, xs.size());
            ImPlot::PlotLine(max_id.c_str(), xs.Data, max_ys.Data, xs.size());

            ImPlot::PopStyleVar(2);
            ImPlot::PopStyleColor();
            ImPlot::PopStyleColor();
        } else {
            ImPlot::PopStyleColor();
        }
    }
}

void Plot::add_identifier(char identifier, int y_axis_num){
    bool exists = false;
    // check if it is already there
    for (const auto &i : all_plot_data){
        if (identifier == i) {
            exists = true;
            break;
        }
    }
    
    // if it isnt already there, add it and set y axis to 0 (default)
    if (!exists) all_plot_data.push_back(identifier);
    
    y_axis[identifier] = y_axis_num;
}

void Plot::remove_identifier(char identifier){
    // look for the identifier in the identifiers vector
    for (auto i = all_plot_data.begin(); i != all_plot_data.end(); i++){
        if (*i == identifier) {
            all_plot_data.erase(i);
            break;
        }
    }
    
    // look for the identifier in the y_axis unordered map
    for (auto i = y_axis.begin(); i != y_axis.end(); i++){
        if (i->first == identifier) {
            y_axis.erase(i);
            break;
        }
    }
}

bool Plot::has_identifier(char identifier) const{
    for (const auto &data : all_plot_data){
        if (data == identifier) return true;
    }
    return false;
}

std::optional<std::reference_wrapper<ScrollingData>> Plot::get_data(char identifier){
    return plot_monitor->gui->get_data(identifier);
}

void Plot::update_paused_data(){
    all_plot_paused_data.clear();
    all_plot_paused_data.reserve(all_plot_data.size());
    for (const auto& data : all_plot_data){
        auto data_opt = get_data(data);
        if (data_opt.has_value())
            all_plot_paused_data.push_back(data_opt->get());
    }
    if (other_x_axis) {
        auto x_opt = get_data(x_axis);
        if (x_opt.has_value()) paused_x_axis = x_opt->get();
    }
}

}