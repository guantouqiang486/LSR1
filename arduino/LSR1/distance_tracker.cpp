#include "distance_tracker.h"

namespace lsr1 {
namespace {

// ST's ULD documentation: 5 = valid, 6 = first-time/50% confidence,
// 9 = merged/large-pulse target (also usable). All others are invalid.
inline bool statusUsable(uint8_t s) {
  return s == 5 || s == 6 || s == 9;
}

inline float median(float *values, int count) {
  // Insertion sort; at most 16 entries.
  for (int i = 1; i < count; ++i) {
    const float v = values[i];
    int j = i - 1;
    while (j >= 0 && values[j] > v) {
      values[j + 1] = values[j];
      --j;
    }
    values[j + 1] = v;
  }
  if (count & 1) return values[count / 2];
  return 0.5f * (values[count / 2 - 1] + values[count / 2]);
}

}  // namespace

DistanceEstimate extractDistance(const Frame &frame, const DistanceConfig &cfg) {
  DistanceEstimate out;

  bool valid[kZones] = {};
  int distances[kZones] = {};
  int valid_count = 0;

  for (int i = 0; i < kZones; ++i) {
    if (frame.nb_target_detected[i] == 0) continue;
    if (!statusUsable(frame.target_status[i])) continue;
    const int d = static_cast<int>(frame.distance_mm[i]);
    if (d < cfg.min_mm || d > cfg.max_mm) continue;
    valid[i] = true;
    distances[i] = d;
    ++valid_count;
  }

  if (valid_count < cfg.min_zones) return out;

  bool used[kZones] = {};

  // Try clusters in increasing order of their closest member. A single
  // noisy zone (or a 1-zone cluster) is skipped; the next closest cluster
  // with enough zones wins. This is the body.
  for (;;) {
    int seed = -1;
    int seed_mm = 0x7FFF;
    for (int i = 0; i < kZones; ++i) {
      if (!valid[i] || used[i]) continue;
      if (distances[i] < seed_mm) {
        seed_mm = distances[i];
        seed = i;
      }
    }
    if (seed < 0) return out;

    bool visited[kZones] = {};
    uint8_t stack[kZones];
    uint8_t members[kZones];
    int top = 0;
    int member_count = 0;

    stack[top++] = static_cast<uint8_t>(seed);
    visited[seed] = true;

    while (top > 0) {
      const int i = stack[--top];
      members[member_count++] = static_cast<uint8_t>(i);

      const int r = i / kGrid;
      const int c = i % kGrid;
      for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
          if (dr == 0 && dc == 0) continue;
          const int nr = r + dr;
          const int nc = c + dc;
          if (nr < 0 || nr >= kGrid || nc < 0 || nc >= kGrid) continue;

          const int j = nr * kGrid + nc;
          if (visited[j] || used[j] || !valid[j]) continue;

          int diff = distances[j] - seed_mm;
          if (diff < 0) diff = -diff;
          if (static_cast<float>(diff) > cfg.cluster_mm) continue;

          visited[j] = true;
          stack[top++] = static_cast<uint8_t>(j);
        }
      }
    }

    for (int k = 0; k < member_count; ++k) used[members[k]] = true;
    if (member_count < cfg.min_zones) continue;

    float values[kZones];
    for (int k = 0; k < member_count; ++k) {
      values[k] = static_cast<float>(distances[members[k]]);
    }

    out.valid = true;
    out.distance_mm = median(values, member_count);
    out.zones = member_count;
    out.nearest_zone = seed;
    return out;
  }
}

}  // namespace lsr1
