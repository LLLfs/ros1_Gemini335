// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "gemini335_camera/detector_adapter.hpp"

#include <cstdint>

namespace gemini335_camera {

struct StabilizedDetection {
  cv::Rect2d box;
  float confidence;
  int class_id;
};

struct DetectionFrame {
  std::uint64_t sequence;
  std::uint64_t stamp_ns;
  double received_sec;
  cv::Size size;
  std::string frame_id;
};

// Class-aware, short-lived association for measured boxes only (no predictions).
class BoxStabilizer {
 public:
  BoxStabilizer(double alpha, double match_iou, double max_gap_sec);

  // The result remains valid until the next update. Repeated calls for the
  // same frame return the same result without advancing the filter.
  const std::vector<StabilizedDetection>& update(const std::vector<Detection>& detections,
                                                 const DetectionFrame& frame);

 private:
  struct Track {
    cv::Rect2d measured;
    cv::Rect2d smoothed;
    double seen_sec;
    int class_id;
  };

  double alpha_;
  double match_iou_;
  double max_gap_sec_;
  bool has_frame_ = false;
  DetectionFrame previous_{};
  std::vector<Track> tracks_;
  std::vector<StabilizedDetection> output_;
};

}  // namespace gemini335_camera
