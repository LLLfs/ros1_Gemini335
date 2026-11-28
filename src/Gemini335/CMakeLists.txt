cmake_minimum_required(VERSION 3.10)
project(gemini335_camera)

find_package(catkin REQUIRED COMPONENTS diagnostic_msgs roscpp sensor_msgs)
catkin_package()

add_executable(gemini335_camera_node src/nodes/camera_node.cpp)
target_compile_features(gemini335_camera_node PRIVATE cxx_std_14)
target_include_directories(gemini335_camera_node PRIVATE ${catkin_INCLUDE_DIRS})
target_link_libraries(gemini335_camera_node ${catkin_LIBRARIES})
add_dependencies(gemini335_camera_node ${catkin_EXPORTED_TARGETS})

install(TARGETS gemini335_camera_node RUNTIME DESTINATION ${CATKIN_PACKAGE_BIN_DESTINATION})
install(DIRECTORY config launch DESTINATION ${CATKIN_PACKAGE_SHARE_DESTINATION})

if(CATKIN_ENABLE_TESTING)
  find_package(rostest REQUIRED)
  catkin_install_python(PROGRAMS test/test_camera_health.py DESTINATION ${CATKIN_PACKAGE_BIN_DESTINATION})
  add_rostest(test/camera_health.test DEPENDENCIES gemini335_camera_node)
endif()
