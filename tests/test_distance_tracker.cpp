// Host-side sanity test for the body-distance finder.
//
// Build and run (any C++11 compiler; no Arduino/ESP32 required):
//   g++ -std=c++11 tests/test_distance_tracker.cpp src/distance_tracker.cpp -o test_distance
//   ./test_distance
//
// Synthetic 4x4 frames are used, not real VL53L8CX data.

#include <cmath>
#include <cstdio>

#include "../src/distance_tracker.h"

using lsr1::DistanceConfig;
using lsr1::DistanceEstimate;
using lsr1::Frame;

namespace {

int g_failures = 0;

void expect(bool condition, const char *name) {
  if (condition) {
    std::printf("PASS  %s\n", name);
  } else {
    std::printf("FAIL  %s\n", name);
    ++g_failures;
  }
}

bool near(float actual, float expected, float tolerance) {
  return std::fabs(actual - expected) <= tolerance;
}

Frame makeFrame(int distance_mm) {
  Frame frame{};
  for (int i = 0; i < lsr1::kZones; ++i) {
    frame.distance_mm[i] = static_cast<int16_t>(distance_mm);
    frame.target_status[i] = 5;
    frame.nb_target_detected[i] = 1;
  }
  return frame;
}

void setZone(Frame &frame, int zone, int distance_mm) {
  frame.distance_mm[zone] = static_cast<int16_t>(distance_mm);
  frame.target_status[zone] = 5;
  frame.nb_target_detected[zone] = 1;
}

void setBackground(Frame &frame, int distance_mm, int skip_zone = -1) {
  for (int i = 0; i < lsr1::kZones; ++i) {
    if (i == skip_zone) continue;
    frame.distance_mm[i] = static_cast<int16_t>(distance_mm);
    frame.target_status[i] = 5;
    frame.nb_target_detected[i] = 1;
  }
}

}  // namespace

int main() {
  const DistanceConfig cfg = {
      30,     // min_mm
      450,    // max_mm
      80.0f,  // cluster_mm
      2,      // min_zones
  };

  {
    const DistanceEstimate e = lsr1::extractDistance(makeFrame(200), cfg);
    expect(e.valid, "full 4x4 body frame is valid");
    expect(near(e.distance_mm, 200, 0.1f), "full frame distance is 200 mm");
    expect(e.zones == 16, "full frame uses all 16 zones");
  }

  {
    Frame f = makeFrame(900);
    for (int zone = 4; zone < 12; ++zone) setZone(f, zone, 250);
    const DistanceEstimate e = lsr1::extractDistance(f, cfg);
    expect(e.valid, "body patch in front of background is valid");
    expect(near(e.distance_mm, 250, 0.1f), "body patch distance is 250 mm");
    expect(e.zones == 8, "body patch has 8 zones");
  }

  {
    Frame f{};
    for (int i = 0; i < lsr1::kZones; ++i) {
      f.distance_mm[i] = static_cast<int16_t>(200 + 2 * i);
      f.target_status[i] = 5;
      f.nb_target_detected[i] = 1;
    }
    const DistanceEstimate e = lsr1::extractDistance(f, cfg);
    expect(e.valid && near(e.distance_mm, 215, 0.1f),
           "median is robust to a depth gradient (215 mm)");
  }

  {
    Frame f = makeFrame(900);
    for (int zone = 0; zone < 8; ++zone) setZone(f, zone, 120);
    const DistanceEstimate e = lsr1::extractDistance(f, cfg);
    expect(e.valid && near(e.distance_mm, 120, 0.1f),
           "near body at 120 mm is measured");
  }

  {
    Frame f = makeFrame(900);
    // One isolated close zone: must not capture the reading.
    setZone(f, 0, 80);
    for (int zone = 4; zone < 12; ++zone) setZone(f, zone, 200);
    const DistanceEstimate e = lsr1::extractDistance(f, cfg);
    expect(e.valid && near(e.distance_mm, 200, 0.1f),
           "one isolated close zone is skipped in favour of the body");
  }

  {
    const DistanceEstimate e = lsr1::extractDistance(makeFrame(900), cfg);
    expect(!e.valid, "far background (900 mm) is rejected");
  }

  {
    const DistanceEstimate e = lsr1::extractDistance(makeFrame(500), cfg);
    expect(!e.valid, "background beyond DIST_MAX_MM is rejected");
  }

  {
    const DistanceEstimate e = lsr1::extractDistance(makeFrame(450), cfg);
    expect(e.valid && near(e.distance_mm, 450, 0.1f),
           "distance at DIST_MAX_MM is accepted");
  }

  {
    const DistanceEstimate e = lsr1::extractDistance(makeFrame(30), cfg);
    expect(e.valid && near(e.distance_mm, 30, 0.1f),
           "distance at DIST_MIN_MM is accepted");
  }

  {
    const DistanceEstimate e = lsr1::extractDistance(makeFrame(29), cfg);
    expect(!e.valid, "distance below DIST_MIN_MM is rejected");
  }

  {
    Frame f = makeFrame(900);
    setZone(f, 5, 200);
    setZone(f, 6, 202);
    const DistanceEstimate e = lsr1::extractDistance(f, cfg);
    expect(e.valid && e.zones == 2 && near(e.distance_mm, 201, 0.1f),
           "a two-zone body cluster is accepted");
  }

  {
    Frame f = makeFrame(900);
    setZone(f, 5, 200);  // one zone only
    const DistanceEstimate e = lsr1::extractDistance(f, cfg);
    expect(!e.valid, "single zone is rejected with min_zones=2");

    DistanceConfig one_zone = cfg;
    one_zone.min_zones = 1;
    const DistanceEstimate e1 = lsr1::extractDistance(f, one_zone);
    expect(e1.valid && near(e1.distance_mm, 200, 0.1f),
           "min_zones=1 accepts a single zone");
  }

  {
    Frame f = makeFrame(200);
    for (int i = 0; i < lsr1::kZones; ++i) f.target_status[i] = 1;
    expect(!lsr1::extractDistance(f, cfg).valid,
           "invalid target status is rejected");
  }

  {
    Frame f = makeFrame(200);
    for (int i = 0; i < lsr1::kZones; ++i) f.nb_target_detected[i] = 0;
    expect(!lsr1::extractDistance(f, cfg).valid,
           "nb_target_detected=0 is rejected");
  }

  {
    // A body cluster (200 mm) plus a farther surface that is still within
    // the distance window; the closer cluster must win.
    Frame f = makeFrame(300);
    for (int zone = 4; zone < 12; ++zone) setZone(f, zone, 200);
    const DistanceEstimate e = lsr1::extractDistance(f, cfg);
    expect(e.valid && near(e.distance_mm, 200, 0.1f),
           "the closest body cluster wins over a farther surface");
  }

  if (g_failures == 0) {
    std::printf("\nAll distance-tracker tests passed.\n");
    return 0;
  }
  std::printf("\n%d test(s) failed.\n", g_failures);
  return 1;
}
