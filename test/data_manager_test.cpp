#include <gtest/gtest.h>
#include <BetterSerialPlotter/DataManager.hpp>

using namespace bsp;

TEST(DataManager, AppendDataCreatesEntries) {
    DataManager dm;
    std::vector<ImVec4> colors = {ImVec4(1,0,0,1), ImVec4(0,1,0,1)};
    dm.append_data({1.0f, 2.0f}, 0.5f, colors);
    dm.sync();

    ASSERT_EQ(dm.get_all_data().size(), 2);
    auto data0 = dm.get_data(0);
    ASSERT_TRUE(data0.has_value());
    EXPECT_FLOAT_EQ(data0->get().Data.back().y, 1.0f);
    EXPECT_FLOAT_EQ(data0->get().Data.back().x, 0.5f);
    auto data1 = dm.get_data(1);
    ASSERT_TRUE(data1.has_value());
    EXPECT_FLOAT_EQ(data1->get().Data.back().y, 2.0f);
}

TEST(DataManager, GetNameReturnsEmptyForMissing) {
    DataManager dm;
    EXPECT_EQ(dm.get_name(99), "");
}

TEST(DataManager, GetDataReturnsNulloptForMissing) {
    DataManager dm;
    auto result = dm.get_data(99);
    EXPECT_FALSE(result.has_value());
}

TEST(DataManager, SyncCopiesMutexedToMain) {
    DataManager dm;
    std::vector<ImVec4> colors = {ImVec4(1,0,0,1)};
    dm.append_data({42.0f}, 1.0f, colors);

    EXPECT_TRUE(dm.get_all_data().empty());

    dm.sync();

    ASSERT_EQ(dm.get_all_data().size(), 1);
    EXPECT_FLOAT_EQ(dm.get_all_data()[0].Data.back().y, 42.0f);
}

TEST(DataManager, ClearResetsEverything) {
    DataManager dm;
    std::vector<ImVec4> colors = {ImVec4(1,0,0,1)};
    dm.append_data({1.0f}, 1.0f, colors);
    dm.sync();
    ASSERT_FALSE(dm.get_all_data().empty());

    dm.clear();

    EXPECT_TRUE(dm.get_all_data().empty());

    dm.sync();
    EXPECT_TRUE(dm.get_all_data().empty());
}

TEST(DataManager, ReplaceAllSetsMainAndMutexedData) {
    DataManager dm;
    ScrollingData sd;
    sd.identifier = 5;
    sd.AddPoint(1.0f, 2.0f);

    dm.replace_all({sd});

    ASSERT_EQ(dm.get_all_data().size(), 1);
    EXPECT_EQ(dm.get_all_data()[0].identifier, 5);

    dm.sync();
    ASSERT_EQ(dm.get_all_data().size(), 1);
    EXPECT_EQ(dm.get_all_data()[0].identifier, 5);
}

TEST(DataManager, ReplaceInfoSetsMetadata) {
    DataManager dm;
    DataInfo info;
    info.set_name("test_var");

    dm.replace_info({{'a', info}});

    EXPECT_EQ(dm.get_name('a'), "test_var");
}

TEST(DataManager, GetColorReturnsDefaultForMissing) {
    DataManager dm;
    ImVec4 color = dm.get_color(99);
    EXPECT_FLOAT_EQ(color.x, 0.0f);
    EXPECT_FLOAT_EQ(color.y, 0.0f);
    EXPECT_FLOAT_EQ(color.z, 0.0f);
    EXPECT_FLOAT_EQ(color.w, 1.0f);
}

TEST(DataManager, AppendEmptyValuesDoesNotCrash) {
    DataManager dm;
    std::vector<ImVec4> colors = {ImVec4(1,0,0,1)};
    dm.append_data({}, 1.0f, colors);
    EXPECT_TRUE(dm.get_all_data().empty());
    dm.sync();
    EXPECT_TRUE(dm.get_all_data().empty());
}

TEST(DataManager, AppendFewerValuesPreservesExisting) {
    DataManager dm;
    std::vector<ImVec4> colors = {ImVec4(1,0,0,1), ImVec4(0,1,0,1), ImVec4(0,0,1,1)};
    dm.append_data({1.0f, 2.0f, 3.0f}, 1.0f, colors);
    dm.sync();
    ASSERT_EQ(dm.get_all_data().size(), 3);

    dm.append_data({4.0f, 5.0f}, 2.0f, colors);
    dm.sync();

    // fewer values should not destroy existing sources
    EXPECT_EQ(dm.get_all_data().size(), 3);
    // existing data at index 2 should be preserved
    EXPECT_GT(dm.get_all_data()[2].Data.size(), 0);
}
