#include <gtest/gtest.h>
#include <BetterSerialPlotter/Utility.hpp>
#include <cfloat>

TEST(LOD, ThreeLevels) {
    bsp::ScrollingData sd;
    for (int i = 0; i < 32768; i++) {
        sd.AddPoint((float)i, (float)(i % 100));
    }
    EXPECT_EQ(sd.Data.size(), 32768);
    EXPECT_EQ(sd.lods[0].size(), 1024);   // 32768/32
    EXPECT_EQ(sd.lods[1].size(), 32);     // 1024/32
    EXPECT_EQ(sd.lods[2].size(), 1);      // 32/32

    float min_y = FLT_MAX, max_y = -FLT_MAX;
    for (int i = 0; i < sd.lods[0].size(); i++) {
        if (sd.lods[0][i].y_min < min_y) min_y = sd.lods[0][i].y_min;
        if (sd.lods[0][i].y_max > max_y) max_y = sd.lods[0][i].y_max;
    }
    EXPECT_EQ(min_y, 0);
    EXPECT_EQ(max_y, 99);
}

TEST(LOD, QueryRange_NoData) {
    bsp::ScrollingData sd;
    auto r = sd.query_range(0, 10);
    EXPECT_FALSE(r.has_data);
}

TEST(LOD, QueryRange_SinglePoint) {
    bsp::ScrollingData sd;
    sd.AddPoint(5.0f, 42.0f);
    auto r = sd.query_range(0, 10);
    EXPECT_TRUE(r.has_data);
    EXPECT_FLOAT_EQ(r.min_y, 42.0f);
    EXPECT_FLOAT_EQ(r.max_y, 42.0f);
    EXPECT_FLOAT_EQ(r.first_y, 42.0f);
    EXPECT_FLOAT_EQ(r.last_y, 42.0f);
}

TEST(LOD, QueryRange_PartialRange) {
    bsp::ScrollingData sd;
    for (int i = 0; i < 100; i++) sd.AddPoint((float)i, (float)(i % 10));
    auto r = sd.query_range(5, 15);
    EXPECT_TRUE(r.has_data);
    EXPECT_FLOAT_EQ(r.min_y, 0.0f);
    EXPECT_FLOAT_EQ(r.max_y, 9.0f);
    EXPECT_FLOAT_EQ(r.first_y, 5.0f);
    EXPECT_FLOAT_EQ(r.last_y, 5.0f);
}

TEST(LOD, QueryRange_Gap) {
    bsp::ScrollingData sd;
    for (int i = 0; i < 50; i++) sd.AddPoint((float)i, (float)i);
    for (int i = 100; i < 150; i++) sd.AddPoint((float)i, (float)i);
    auto r = sd.query_range(60, 90);
    EXPECT_FALSE(r.has_data);
}

TEST(LOD, QueryRange_BoundaryExact) {
    bsp::ScrollingData sd;
    for (int i = 0; i < 100; i++) sd.AddPoint((float)i * 0.5f, (float)i);
    auto r = sd.query_range(5.0f, 10.0f);
    EXPECT_TRUE(r.has_data);
    EXPECT_FLOAT_EQ(r.first_y, 10.0f);
    EXPECT_FLOAT_EQ(r.last_y, 20.0f);
}

TEST(LOD, RebuildFromData) {
    bsp::ScrollingData sd;
    for (int i = 0; i < 1000; i++) {
        sd.AddPoint((float)i, (float)i);
    }
    int lod0_size_as_built = sd.lods[0].size(); // 31 full batches of 32

    bsp::ScrollingData sd2;
    for (int i = 0; i < 1000; i++) {
        sd2.Data.push_back(ImVec2((float)i, (float)i));
    }
    sd2.rebuild_lods();

    // rebuild_lods flushes the partial batch, so it has one more entry
    EXPECT_EQ(sd2.lods[0].size(), lod0_size_as_built + 1);
    EXPECT_EQ(sd2.lods[0][0].y_min, 0);
    EXPECT_EQ(sd2.lods[0][0].y_max, 31);
    // Last entry is the partial batch (points 992-999)
    EXPECT_EQ(sd2.lods[0].back().x_min, 992);
    EXPECT_EQ(sd2.lods[0].back().x_max, 999);
    EXPECT_EQ(sd2.lods[0].back().y_min, 992);
    EXPECT_EQ(sd2.lods[0].back().y_max, 999);
}
