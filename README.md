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
│   └── Gemini335/         # 功能包:相机驱动 + YOLO 检测节点
├── build/                 # 编译产物(不纳入版本管理)
└── devel/                 # 环境脚本(不纳入版本管理)
```

## 编译

```bash
cd ~/yolo
catkin_make
source devel/setup.bash
```

## 运行

```bash
# 相机
roslaunch Gemini335 camera.launch

# YOLO 检测
roslaunch Gemini335 yolo.launch
```

> 功能包代码待补充,当前仓库为初始骨架。

## 许可

MIT
