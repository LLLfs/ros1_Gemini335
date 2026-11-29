#include <diagnostic_msgs/DiagnosticArray.h>
#include <diagnostic_msgs/DiagnosticStatus.h>
#include <diagnostic_msgs/KeyValue.h>
#include <ros/ros.h>
#include <sensor_msgs/Image.h>

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace gemini335_camera {
using diagnostic_msgs::DiagnosticStatus;

class CameraMonitor {
 public:
  CameraMonitor() {
    private_nh_.param("startup_grace_sec", startup_grace_, 10.0);
    private_nh_.param("frame_timeout_sec", frame_timeout_, 2.0);
    if (!std::isfinite(startup_grace_) || startup_grace_ < 0.0 ||
        !std::isfinite(frame_timeout_) || frame_timeout_ <= 0.0) {
      throw std::invalid_argument("startup_grace_sec must be >= 0 and frame_timeout_sec must be > 0 (both finite)");
    }

    const bool use_driver_config = private_nh_.param("use_driver_config", false);
    const auto& stream_params = use_driver_config ? driver_nh_ : private_nh_;
    stream_params.param("enable_color", color_.enabled, true);
    stream_params.param("enable_depth", depth_.enabled, true);
    stream_params.param("enable_left_ir", left_ir_.enabled, false);
    stream_params.param("enable_right_ir", right_ir_.enabled, false);
    if (!color_.enabled && !depth_.enabled && !left_ir_.enabled && !right_ir_.enabled) {
      ROS_INFO("No video streams enabled; image stream monitor is idle.");
      return;
    }

    status_pub_ = private_nh_.advertise<diagnostic_msgs::DiagnosticArray>("stream_status", 1, true);
    started_at_ = ros::SteadyTime::now();
    subscribe(color_, "color/image_raw");
    subscribe(depth_, "depth/image_raw");
    subscribe(left_ir_, "left_ir/image_raw");
    subscribe(right_ir_, "right_ir/image_raw");
    publishStatus(ros::WallTimerEvent());
    timer_ = nh_.createWallTimer(ros::WallDuration(0.25), &CameraMonitor::publishStatus, this);
  }

 private:
  struct Stream {
    bool enabled = false;
    bool received = false;
    ros::SteadyTime last_frame;
    std::string topic;
    std::string frame_id;
    std::string encoding;
    std::string resolution;
    ros::Subscriber subscription;
  };

  void subscribe(Stream& stream, const std::string& topic) {
    if (!stream.enabled) return;
    stream.topic = nh_.resolveName(topic);
    stream.subscription = nh_.subscribe<sensor_msgs::Image>(
        topic, 1, [&stream](const sensor_msgs::ImageConstPtr& image) {
          if (image->width == 0 || image->height == 0 || image->step == 0 ||
              image->data.size() != static_cast<std::uint64_t>(image->step) * image->height) {
            return;
          }
          stream.received = true;
          stream.last_frame = ros::SteadyTime::now();
          stream.frame_id = image->header.frame_id;
          stream.encoding = image->encoding;
          stream.resolution = std::to_string(image->width) + "x" + std::to_string(image->height);
        }, ros::VoidConstPtr(), ros::TransportHints().tcpNoDelay());
    ROS_INFO_STREAM("Monitoring " << stream.topic);
  }

  static void addValue(DiagnosticStatus& status, const std::string& key, const std::string& value) {
    diagnostic_msgs::KeyValue entry;
    entry.key = key;
    entry.value = value;
    status.values.push_back(entry);
  }

  DiagnosticStatus streamStatus(const Stream& stream, const char* name,
                                const ros::SteadyTime& now) const {
    DiagnosticStatus status;
    status.name = ros::this_node::getName() + ": " + name;
    addValue(status, "topic", stream.topic);
    if (!stream.received) {
      const bool in_grace = (now - started_at_).toSec() < startup_grace_;
      status.level = in_grace ? DiagnosticStatus::WARN : DiagnosticStatus::ERROR;
      status.message = in_grace ? "Waiting for first frame" : "No frames received";
    } else {
      const double age = (now - stream.last_frame).toSec();
      const bool timed_out = age >= frame_timeout_;
      status.level = timed_out ? DiagnosticStatus::STALE : DiagnosticStatus::OK;
      status.message = timed_out ? "Frame timeout" : "Receiving frames";
      addValue(status, "last_frame_age_sec", std::to_string(age));
      addValue(status, "frame_id", stream.frame_id);
      addValue(status, "encoding", stream.encoding);
      addValue(status, "resolution", stream.resolution);
    }
    return status;
  }

  void publishStatus(const ros::WallTimerEvent&) {
    diagnostic_msgs::DiagnosticArray message;
    message.header.stamp = ros::Time::now();
    const auto now = ros::SteadyTime::now();
    if (color_.enabled) message.status.push_back(streamStatus(color_, "color", now));
    if (depth_.enabled) message.status.push_back(streamStatus(depth_, "depth", now));
    if (left_ir_.enabled) message.status.push_back(streamStatus(left_ir_, "left_ir", now));
    if (right_ir_.enabled) message.status.push_back(streamStatus(right_ir_, "right_ir", now));
    status_pub_.publish(message);
  }

  ros::NodeHandle nh_;
  ros::NodeHandle private_nh_{"~"};
  ros::NodeHandle driver_nh_{nh_, "camera"};
  ros::Publisher status_pub_;
  Stream color_;
  Stream depth_;
  Stream left_ir_;
  Stream right_ir_;
  ros::SteadyTime started_at_;
  double startup_grace_ = 10.0;
  double frame_timeout_ = 2.0;
  ros::WallTimer timer_;
};
}  // namespace gemini335_camera

int main(int argc, char** argv) {
  ros::init(argc, argv, "gemini335_camera_node");
  try {
    gemini335_camera::CameraMonitor monitor;
    ros::spin();
  } catch (const std::exception& error) {
    ROS_FATAL_STREAM(error.what());
    return 1;
  }
  return 0;
}
