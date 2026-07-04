#pragma once

#include <BetterSerialPlotter/Utility.hpp>
#include <imgui.h>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace bsp {

class DataManager {
public:
    // ── Data queries ──
    std::optional<std::reference_wrapper<ScrollingData>> get_data(char identifier);
    std::string  get_name(char identifier) const;
    ImVec4       get_color(char identifier) const;

    // ── Vault access ──
    std::vector<ScrollingData>&       get_all_data();
    const std::vector<ScrollingData>& get_all_data() const;
    std::vector<ScrollingData>&       get_mutexed_all_data();
    std::unordered_map<char, DataInfo>&       get_all_data_info();
    const std::unordered_map<char, DataInfo>& get_all_data_info() const;

    // ── Thread-safe writing (caller must hold serial mutex) ──
    void append_data(const std::vector<float>& values,
                     float curr_time,
                     const std::vector<ImVec4>& plot_colors);

    // ── Frame sync (main thread, under lock) ──
    void sync();

    // ── Reset ──
    void clear();
    void replace_all(const std::vector<ScrollingData>& data);
    void replace_info(const std::unordered_map<char, DataInfo>& info);

private:
    std::vector<ScrollingData>          all_data;
    std::vector<ScrollingData>          mutexed_all_data;
    std::unordered_map<char, DataInfo>  all_data_info;
};

} // namespace bsp
