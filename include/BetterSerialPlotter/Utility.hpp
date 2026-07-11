#pragma once

#include <string>
#include <sstream>
#include <vector>
#include <iterator>
#include <istream>
#include <algorithm>
#include <functional>
#include <cfloat>
#include <Mahi/Gui.hpp>
#include <imgui.h>

namespace bsp{

struct LODEntry {
    float x_min, x_max;
    float y_min, y_max;
};

struct RangeQueryResult {
    bool has_data = false;
    float min_y = FLT_MAX;
    float max_y = -FLT_MAX;
    float first_y = 0.0f;
    float last_y = 0.0f;
};

// data structure to handle a single variable coming in from serial
struct ScrollingData {
      char identifier = 0;   // unique identifier that can be used to pull this data
      int MaxSize = 50000000; // max data points (~400MB at 8 bytes/point)
      ImVector<ImVec2> Data;
     ImVector<LODEntry> lods[8];
     int pending_count = 0;
     float pending_x_min = 0, pending_x_max = 0;
     float pending_y_min = 0, pending_y_max = 0;
     
     /// default constructor
      ScrollingData(){

      }

     /// add a point to this variable instance. Adds a variable to the Data vector
     /// and updates the LOD hierarchy
      void AddPoint(float x, float y) {
           Data.push_back(ImVec2(x, y));

           if (Data.size() > MaxSize) {
               int remove = MaxSize / 4;
               int new_size = Data.size() - remove;
               for (int i = 0; i < new_size; i++)
                   Data[i] = Data[i + remove];
               Data.resize(new_size);
               rebuild_lods();
               return;
           }

          if (pending_count == 0) {
               pending_x_min = x;
               pending_y_min = y;
               pending_y_max = y;
          } else {
               if (y < pending_y_min) pending_y_min = y;
               if (y > pending_y_max) pending_y_max = y;
          }
          pending_x_max = x;
          pending_count++;

          if (pending_count == 32) {
               LODEntry e{pending_x_min, pending_x_max, pending_y_min, pending_y_max};
               lods[0].push_back(e);
               pending_count = 0;

               for (int level = 0; level < 7; level++) {
                    int sz = lods[level].size();
                    if (sz >= 32 && sz % 32 == 0) {
                         int start = sz - 32;
                         LODEntry agg;
                         agg.x_min = lods[level][start].x_min;
                         agg.x_max = lods[level][sz - 1].x_max;
                         agg.y_min = lods[level][start].y_min;
                         agg.y_max = lods[level][start].y_max;
                         for (int j = start + 1; j < sz; j++) {
                              if (lods[level][j].y_min < agg.y_min) agg.y_min = lods[level][j].y_min;
                              if (lods[level][j].y_max > agg.y_max) agg.y_max = lods[level][j].y_max;
                         }
                         lods[level + 1].push_back(agg);
                    } else break;
               }
          }
     }

     /// rebuild all LOD levels from raw Data
     void rebuild_lods() {
          for (auto& lv : lods) lv.clear();
          pending_count = 0;
          int n = Data.size();
          for (int i = 0; i < n; i++) {
               float x = Data[i].x;
               float y = Data[i].y;
               if (pending_count == 0) {
                    pending_x_min = x;
                    pending_y_min = y;
                    pending_y_max = y;
               } else {
                    if (y < pending_y_min) pending_y_min = y;
                    if (y > pending_y_max) pending_y_max = y;
               }
               pending_x_max = x;
               pending_count++;
               if (pending_count == 32) {
                    LODEntry e{pending_x_min, pending_x_max, pending_y_min, pending_y_max};
                    lods[0].push_back(e);
                    pending_count = 0;
                    for (int level = 0; level < 7; level++) {
                         int sz = lods[level].size();
                         if (sz >= 32 && sz % 32 == 0) {
                              int start = sz - 32;
                              LODEntry agg;
                              agg.x_min = lods[level][start].x_min;
                              agg.x_max = lods[level][sz - 1].x_max;
                              agg.y_min = lods[level][start].y_min;
                              agg.y_max = lods[level][start].y_max;
                              for (int j = start + 1; j < sz; j++) {
                                   if (lods[level][j].y_min < agg.y_min) agg.y_min = lods[level][j].y_min;
                                   if (lods[level][j].y_max > agg.y_max) agg.y_max = lods[level][j].y_max;
                              }
                              lods[level + 1].push_back(agg);
                         } else break;
                    }
               }
          }
          if (pending_count > 0) {
               LODEntry e{pending_x_min, pending_x_max, pending_y_min, pending_y_max};
               lods[0].push_back(e);
               pending_count = 0;
          }
     }

     /// returns the most recent data point received from serial
     const ImVec2& get_back() const {
          return Data.back();
     }
      ImVec2& get_back() {
           return Data.back();
      }

     /// returns vector of x-data (not fixed for offset)
     ImVector<float> get_x(){
          ImVector<float> x_data;
          for (const auto &i : Data) x_data.push_back(i.x);
          return x_data;
     }

     /// returns vector of all y-data (not fixed for offset)
     ImVector<float> get_y(){
          ImVector<float> y_data;
          for (const auto &i : Data) y_data.push_back(i.y);
          return y_data;
     }

     /// set the identifier
     void set_identifier(char identifier){identifier = identifier;}

     RangeQueryResult query_range(float x_start, float x_end) const {
         RangeQueryResult r;
         int top_level = 7;
         while (top_level >= 0 && lods[top_level].empty()) top_level--;
         if (top_level < 0) {
             // No LOD data - scan raw Data directly
             for (const auto& pt : Data) {
                 if (pt.x >= x_start && pt.x <= x_end) {
                     if (!r.has_data) { r.has_data = true; r.first_y = pt.y; }
                     if (pt.y < r.min_y) r.min_y = pt.y;
                     if (pt.y > r.max_y) r.max_y = pt.y;
                     r.last_y = pt.y;
                 }
             }
             return r;
         }

         std::function<void(int, int, int)> query_level;
         query_level = [&](int level, int entry_begin, int entry_end) {
             const auto& entries = lods[level];
             int end = std::min(entry_end, (int)entries.size());
             if (end <= entry_begin) return;

             auto it = std::lower_bound(entries.begin() + entry_begin, entries.begin() + end, x_start,
                 [](const LODEntry& e, float x) { return e.x_max < x; });
             for (; it != entries.begin() + end && it->x_min < x_end; ++it) {
                 if (it->x_max <= x_start) continue;
                 if (it->x_min >= x_start && it->x_max <= x_end) {
                     r.has_data = true;
                     if (it->y_min < r.min_y) r.min_y = it->y_min;
                     if (it->y_max > r.max_y) r.max_y = it->y_max;
                 } else if (level > 0) {
                     int idx = (int)(it - entries.begin());
                     query_level(level - 1, idx * 32, idx * 32 + 32);
                 } else {
                     int idx = (int)(it - lods[0].begin());
                     int di_start = idx * 32;
                     int di_end = std::min(di_start + 32, (int)Data.size());
                     for (int i = di_start; i < di_end; i++) {
                         if (Data[i].x >= x_start && Data[i].x <= x_end) {
                             if (!r.has_data) { r.has_data = true; r.first_y = Data[i].y; }
                             if (Data[i].y < r.min_y) r.min_y = Data[i].y;
                             if (Data[i].y > r.max_y) r.max_y = Data[i].y;
                             r.last_y = Data[i].y;
                         }
                     }
                 }
             }
         };
         query_level(top_level, 0, (int)lods[top_level].size());

         if (r.has_data) {
             // Determine first_y/last_y by scanning Data boundaries
             auto first_it = std::lower_bound(Data.begin(), Data.end(), x_start,
                 [](const ImVec2& p, float x) { return p.x < x; });
             if (first_it != Data.end() && first_it->x <= x_end) {
                 r.first_y = first_it->y;
                 auto last_it = std::upper_bound(Data.begin(), Data.end(), x_end,
                     [](float x, const ImVec2& p) { return x < p.x; });
                 if (last_it != Data.begin()) {
                     r.last_y = (last_it - 1)->y;
                 }
             }
         }
         return r;
     }
};

struct DataInfo {
     // char identifier = 0;
     std::string name;
     ImVec4 color;
     
     /// set the unique identifier of the variable
     void set_name(std::string name_){name = name_;}
     void set_identifier(char identifier){identifier = identifier;}
};

// void plot_data(const ScrollingData &data, int i);
#ifdef __APPLE__
std::vector<std::string> get_serial_ports();
#else 
std::vector<int> get_serial_ports();
#endif

#ifdef _WIN32
std::string get_com_port_friendly_name(int port_num);
#endif

} // namespace bsp