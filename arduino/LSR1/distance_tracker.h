#pragma once

#include <stdint.h>

namespace lsr1 {

constexpr int kZones = 16;   // VL53L8CX in 4x4 mode
constexpr int kGrid = 4;

// The subset of VL53L8CX_ResultsData needed by the distance finder.
struct Frame {
  int16_t distance_mm[kZones];
  uint8_t target_status[kZones];
  uint8_t nb_target_detected[kZones];
};

struct DistanceConfig {
  int min_mm;
  int max_mm;
  float cluster_mm;
  int min_zones;
};

struct DistanceEstimate {
  bool valid = false;
  float distance_mm = 0.0f;
  int zones = 0;
  int nearest_zone = -1;
};

// Finds the closest connected cluster of valid zones (the body) and returns
// the median distance of that cluster. A cluster smaller than min_zones is
// ignored, so one isolated noisy zone cannot capture the reading.
DistanceEstimate extractDistance(const Frame &frame, const DistanceConfig &cfg);

}  // namespace lsr1
