#include <BetterSerialPlotter/DataManager.hpp>

namespace bsp {

std::optional<std::reference_wrapper<ScrollingData>> DataManager::get_data(char identifier) {
    for (auto &data : all_data) {
        if (data.identifier == identifier) return data;
    }
    return std::nullopt;
}

std::string DataManager::get_name(char identifier) const {
    auto found_it = all_data_info.find(identifier);
    return (found_it != all_data_info.end()) ? found_it->second.name : "";
}

ImVec4 DataManager::get_color(char identifier) const {
    auto found_it = all_data_info.find(identifier);
    return (found_it != all_data_info.end()) ? found_it->second.color : ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
}

std::vector<ScrollingData>& DataManager::get_all_data() { return all_data; }
const std::vector<ScrollingData>& DataManager::get_all_data() const { return all_data; }
std::vector<ScrollingData>& DataManager::get_mutexed_all_data() { return mutexed_all_data; }

std::unordered_map<char, DataInfo>& DataManager::get_all_data_info() { return all_data_info; }
const std::unordered_map<char, DataInfo>& DataManager::get_all_data_info() const { return all_data_info; }

void DataManager::append_data(const std::vector<float>& values,
                               float curr_time,
                               const std::vector<ImVec4>& plot_colors) {
    auto old_size = mutexed_all_data.size();
    if (old_size != values.size()) {
        if (old_size < values.size()) {
            for (auto i = old_size; i < values.size(); i++) {
                mutexed_all_data.emplace_back();
                mutexed_all_data[i].identifier = static_cast<char>(i);
                if (all_data_info.find(mutexed_all_data[i].identifier) == all_data_info.end()) {
                    all_data_info[mutexed_all_data[i].identifier].set_name("data " + std::to_string(i));
                    all_data_info[mutexed_all_data[i].identifier].color = plot_colors[i % plot_colors.size()];
                }
            }
        } else {
            mutexed_all_data.resize(values.size());
        }
    }

    for (auto i = 0; i < values.size(); i++) {
        mutexed_all_data[i].AddPoint(curr_time, values[i]);
    }
}

void DataManager::sync() {
    all_data = mutexed_all_data;
}

void DataManager::clear() {
    all_data.clear();
    mutexed_all_data.clear();
}

void DataManager::replace_all(const std::vector<ScrollingData>& data) {
    all_data = data;
    mutexed_all_data = data;
}

void DataManager::replace_info(const std::unordered_map<char, DataInfo>& info) {
    all_data_info = info;
}

} // namespace bsp
