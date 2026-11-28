# ros1_Gemini335

ROS1 (Noetic) + Orbbec Gemini 335 深度相机 + YOLO 目标检测工作空间。

## 环境

| 项目 | 版本 |
| --- | --- |
| 系统 | Ubuntu 22.04 (WSL2) |
| ROS | Noetic (`fishros2/ros:noetic-desktop-full`) |
| 相机 | Orbbec Gemini 335 |
| 相机 SDK | OrbbecSDK v2.8.7 |

## 目录结构

```
yolo/                      # catkin 工作空间根目录
├── src/
│   ├── Gemini335/         # gemini335_camera：ROS1 相机启动与图像流监测
│   └── OrbbecSDK_ROS1/    # 官方驱动，单独下载，不纳入版本管理
├── build/                 # 编译产物(不纳入版本管理)
└── devel/                 # 环境脚本(不纳入版本管理)
```

## 依赖与编译

在 Linux ROS1 Noetic 环境执行；使用 WSL 或 JetPack 6 时可在 Noetic 容器内编译和运行，容器需能访问相机 USB 设备。首次安装驱动时执行 `git clone`；已安装 `OrbbecSDK_ROS1` 时跳过该行。

```bash
source /opt/ros/noetic/setup.bash
cd ~/yolo
# 若容器内不是该仓库的所有者 home，改用 cd /home/ros/yolo
git clone -b v2-main https://github.com/orbbec/OrbbecSDK_ROS1.git src/OrbbecSDK_ROS1
rosdep install --from-paths src --ignore-src --rosdistro noetic -r -y
catkin_make -j4
source devel/setup.bash
```

驱动系统依赖和 udev 权限参见 [Orbbec ROS1 官方说明](https://github.com/orbbec/OrbbecSDK_ROS1/tree/v2-main)。WSL2 中先确认 `lsusb` 能看到相机；容器连接不通时分别检查 WSL 的 USB 附加和容器的设备访问权限。

## 启动与验收

```bash
roslaunch gemini335_camera camera.launch
```

默认开启 RGB 和深度，深度对齐到 RGB，保留帧同步与 TF，关闭点云。分辨率和帧率默认由 SDK 选择；可用 `color_width`、`color_height`、`color_fps` 和对应 `depth_*` 参数指定设备支持的组合。`serial_number` 或 `usb_port` 可指定相机；`camera_name` 可改命名空间。开发时可用 `start_camera:=false` 监测外部图像流，依靠 `color_topic` / `depth_topic` 重映射。无需健康监测时，使用 `monitor_streams:=false`，避免节点额外订阅全量图像。

另开终端并加载同一个工作空间后检查：

```bash
rostopic hz /camera/color/image_raw
rostopic hz /camera/depth/image_raw
rostopic echo -n 1 /camera/color/camera_info
rostopic echo -n 1 /camera/depth/camera_info
rostopic echo -n 1 /camera/gemini335_camera_node/stream_status
```

图像与标定由 `orbbec_camera` 发布；本包的 roscpp 节点只订阅图像和发布 `diagnostic_msgs/DiagnosticArray`，不复制发布图像。诊断初始为 `WARN`，启动宽限后仍无帧为 `ERROR`，收帧为 `OK`，曾收到帧而超时为 `STALE`。超时与宽限可通过 `monitor_config` 指定的 ROS1 私有参数 YAML 调整。YOLO 推理不属于本包；使用已有推理脚本时，选择 `--source ros`，避免重复打开相机。

无需相机的测试：

```bash
catkin_make run_tests_gemini335_camera
catkin_test_results build/test_results/gemini335_camera
```

目录布局和可选启动相机的方式参考 [ros2_yolos_cpp](https://github.com/DDerer/ros2_yolos_cpp)，未引入其检测代码和 ROS2 依赖。

## 许可

MIT
