cmake_minimum_required(VERSION 3.8)
project(mi_modo_fw)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(px4_msgs REQUIRED)
find_package(px4_ros2_cpp REQUIRED)
find_package(Eigen3 REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)

add_executable(mi_modo_fw_node
  src/main.cpp
  src/mi_modo_fw.cpp
)

target_include_directories(mi_modo_fw_node PRIVATE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_link_libraries(mi_modo_fw_node px4_ros2_cpp::px4_ros2_cpp Eigen3::Eigen)
ament_target_dependencies(mi_modo_fw_node rclcpp px4_msgs std_msgs std_srvs)

install(TARGETS mi_modo_fw_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config DESTINATION share/${PROJECT_NAME})

ament_package()
