#include <gtest/gtest.h>
#include <BetterSerialPlotter/DataManager.hpp>

using namespace bsp;

TEST(PlotAutoscale, HandlesMissingDataInYAxis) {
    DataManager dm;
    std::vector<ImVec4> colors = {ImVec4(1,0,0,1)};
    dm.append_data({42.0f}, 0.5f, colors);
    dm.sync();

    std::unordered_map<char, int> y_axis = {{0, 0}, {4, 0}};

    for (auto it = y_axis.begin(); it != y_axis.end(); it++) {
        auto data_opt = dm.get_data(it->first);
        ASSERT_NO_THROW({
            if (data_opt != std::nullopt) {
                EXPECT_FALSE(data_opt->get().Data.empty());
            }
        });
    }
}

TEST(PlotAutoscale, YAxisAllMissingDoesNotCrash) {
    DataManager dm;
    dm.sync();

    std::unordered_map<char, int> y_axis = {{1, 0}, {2, 0}, {3, 0}};

    for (auto it = y_axis.begin(); it != y_axis.end(); it++) {
        auto data_opt = dm.get_data(it->first);
        EXPECT_EQ(data_opt, std::nullopt);
    }
}

TEST(PlotAutoscale, XAxisMissingDoesNotCrash) {
    DataManager dm;
    std::vector<ImVec4> colors = {ImVec4(1,0,0,1)};
    dm.append_data({1.0f}, 0.5f, colors);
    dm.sync();

    char x_axis = 99;

    auto x_data_opt = dm.get_data(x_axis);
    EXPECT_EQ(x_data_opt, std::nullopt);
}
