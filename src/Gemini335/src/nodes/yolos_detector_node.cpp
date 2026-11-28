// Copyright 2024 YOLOs-CPP Team
// SPDX-License-Identifier: AGPL-3.0-only
// ROS1 adaptation of DDerer/ros2_yolos_cpp/src/nodes/detector_node.cpp.
#include "gemini335_camera/DetectImage.h"
#include "gemini335_camera/detector_adapter.hpp"

#include <cv_bridge/cv_bridge.h>
#include <image_transport/image_transport.h>
#include <opencv2/imgproc.hpp>
#include <ros/ros.h>
#include <sensor_msgs/image_encodings.h>
#include <vision_msgs/Detection2DArray.h>

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace gemini335_camera {
namespace {

class YolosDetectorNode {
 public:
  YolosDetectorNode() {
    const auto model = private_nh_.param<std::string>("model_path", "");
    const auto labels = private_nh_.param<std::string>("labels_path", "");
    const auto version = private_nh_.param<std::string>("yolo_version", "v11");
    const bool gpu = private_nh_.param("use_gpu", false);
    const double confidence = private_nh_.param("conf_threshold", 0.4);
    const double nms = private_nh_.param("nms_threshold", 0.45);
    max_frame_age_ = private_nh_.param("max_frame_age_sec", 2.0);
    if (!inRange(confidence) || !inRange(nms) || !std::isfinite(max_frame_age_) || max_frame_age_ <= 0) {
      throw std::invalid_argument("Thresholds must be in [0, 1] and max_frame_age_sec must be positive and finite");
    }
    confidence_ = static_cast<float>(confidence);
    nms_ = static_cast<float>(nms);
    continuous_ = private_nh_.param("continuous", true);
    detector_ = std::make_unique<DetectorAdapter>(model, labels, version, gpu);
    const auto& names = detector_->classNames();
    if (!names.empty()) private_nh_.setParam("class_names", names);
    else if (private_nh_.hasParam("class_names")) private_nh_.deleteParam("class_names");

    detections_pub_ = private_nh_.advertise<vision_msgs::Detection2DArray>("detections", 1);
    if (private_nh_.param("publish_annotated", true)) {
      annotated_pub_ = private_transport_.advertise("image_annotated", 1);
    }
    image_sub_ = transport_.subscribe("image_raw", 1, &YolosDetectorNode::onImage, this,
                                     image_transport::TransportHints("raw", ros::TransportHints().tcpNoDelay(), private_nh_));
    detect_service_ = private_nh_.advertiseService("detect", &YolosDetectorNode::onDetect, this);
    ROS_INFO_STREAM("YOLO model " << model << "; input " << image_sub_.getTopic()
                    << (continuous_ ? " (continuous)" : " (on demand)"));
  }

 private:
  static bool inRange(double x) { return std::isfinite(x) && x >= 0.0 && x <= 1.0; }

  void onImage(const sensor_msgs::ImageConstPtr& image) {
    try {
      latest_ = cv_bridge::toCvShare(image, sensor_msgs::image_encodings::BGR8);
      last_received_ = ros::SteadyTime::now();
      if (continuous_) run(*latest_);
    } catch (const std::exception& error) {
      ROS_WARN_STREAM_THROTTLE(2.0, "YOLO image processing failed: " << error.what());
    }
  }

  bool onDetect(DetectImage::Request&, DetectImage::Response& response) {
    if (!latest_ || (ros::SteadyTime::now() - last_received_).toSec() > max_frame_age_) {
      response.success = false;
      response.message = "No fresh image available";
      return true;
    }
    try {
      response.detections = run(*latest_);
      response.success = true;
      response.message = response.detections.detections.empty() ? "No target detected" : "OK";
    } catch (const std::exception& error) {
      response.success = false;
      response.message = error.what();
    }
    return true;
  }

  vision_msgs::Detection2DArray run(const cv_bridge::CvImage& frame) {
    const auto predictions = detector_->detect(frame.image, confidence_, nms_);
    vision_msgs::Detection2DArray message;
    message.header = frame.header;
    message.detections.reserve(predictions.size());
    const bool draw = annotated_pub_ && annotated_pub_.getNumSubscribers() > 0;
    cv::Mat annotated;
    if (draw) annotated = frame.image.clone();
    const auto& names = detector_->classNames();
    for (const auto& prediction : predictions) {
      const auto& box = prediction.box;
      vision_msgs::Detection2D detection;
      detection.header = frame.header;
      detection.bbox.center.x = box.x + box.width * 0.5;
      detection.bbox.center.y = box.y + box.height * 0.5;
      detection.bbox.size_x = box.width;
      detection.bbox.size_y = box.height;
      detection.results.resize(1);
      auto& result = detection.results.front();
      result.id = prediction.class_id;
      result.score = prediction.confidence;
      result.pose.pose.orientation.w = 1.0;  // 2D only; no 3D pose estimated.
      message.detections.push_back(std::move(detection));
      if (draw) {
        const auto id = static_cast<std::size_t>(prediction.class_id);
        const auto label = (id < names.size() ? names[id] : std::to_string(id)) +
                           " " + cv::format("%.2f", prediction.confidence);
        cv::rectangle(annotated, box, cv::Scalar(0, 220, 0), 2);
        cv::putText(annotated, label, cv::Point(box.x, box.y > 18 ? box.y - 4 : box.y + 16),
                    cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 220, 0), 1, cv::LINE_AA);
      }
    }
    detections_pub_.publish(message);
    if (draw) annotated_pub_.publish(cv_bridge::CvImage(frame.header, "bgr8", annotated).toImageMsg());
    return message;
  }

  ros::NodeHandle nh_;
  ros::NodeHandle private_nh_{"~"};
  image_transport::ImageTransport transport_{nh_};
  image_transport::ImageTransport private_transport_{private_nh_};
  std::unique_ptr<DetectorAdapter> detector_;
  cv_bridge::CvImageConstPtr latest_;
  ros::SteadyTime last_received_;
  float confidence_ = 0.4f;
  float nms_ = 0.45f;
  double max_frame_age_ = 2.0;
  bool continuous_ = true;
  ros::Publisher detections_pub_;
  image_transport::Publisher annotated_pub_;
  image_transport::Subscriber image_sub_;
  ros::ServiceServer detect_service_;
};

}  // namespace
}  // namespace gemini335_camera

int main(int argc, char** argv) {
  ros::init(argc, argv, "yolos_detector");
  try {
    gemini335_camera::YolosDetectorNode node;
    ros::spin();  // Serialize stream and service access to the inference session.
  } catch (const std::exception& error) {
    ROS_FATAL_STREAM("YOLO startup failed: " << error.what());
    return 1;
  }
  return 0;
}
