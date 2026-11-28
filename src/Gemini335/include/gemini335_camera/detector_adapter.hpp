// Copyright 2024 YOLOs-CPP Team
// SPDX-License-Identifier: AGPL-3.0-only
// ROS1 adaptation of the detector adapter in DDerer/ros2_yolos_cpp.
#pragma once

#include <opencv2/core.hpp>

#include <memory>
#include <string>
#include <vector>

namespace gemini335_camera {

struct Detection {
  cv::Rect box;
  float confidence;
  int class_id;
};

class DetectorAdapter {
 public:
  DetectorAdapter(const std::string& model, const std::string& labels,
                  const std::string& version, bool use_gpu);
  ~DetectorAdapter();

  std::vector<Detection> detect(const cv::Mat& bgr, float confidence, float nms);
  const std::vector<std::string>& classNames() const;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace gemini335_camera
