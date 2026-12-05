cmake_minimum_required(VERSION 3.8)
project(week2_topics)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(nav_msgs REQUIRED)

add_executable(test_subscriber src/test_subscriber.cpp)
target_include_directories(test_subscriber PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
target_compile_features(test_subscriber PUBLIC c_std_99 cxx_std_17)  # Require C99 and C++17
ament_target_dependencies(
  test_subscriber
  "rclcpp" std_msgs
)

install(TARGETS test_subscriber
  DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  find_package(sensor_msgs REQUIRED)
  # the following line skips the linter which checks for copyrights
  # comment the line when a copyright and license is added to all source files
  set(ament_cmake_copyright_FOUND TRUE)
  # the following line skips cpplint (only works in a git repo)
  # comment the line when this package is in a git repo and when
  # a copyright and license is added to all source files
  set(ament_cmake_cpplint_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
endif()

add_executable(test_publisher src/test_publisher.cpp)

ament_target_dependencies(
  test_publisher
  "rclcpp"
  "std_msgs"
)

install(TARGETS test_publisher
  DESTINATION lib/${PROJECT_NAME}
)
install(DIRECTORY launch
  DESTINATION share/${PROJECT_NAME}
)
add_executable(move_sequence src/move_sequence.cpp)

ament_target_dependencies(
  move_sequence
  "rclcpp"
  "geometry_msgs"
)

install(TARGETS move_sequence
  DESTINATION lib/${PROJECT_NAME}
)
add_executable(rear_scan_reader src/rear_scan_reader.cpp)

ament_target_dependencies(
  rear_scan_reader
  "rclcpp"
  "sensor_msgs"
)

install(TARGETS rear_scan_reader
  DESTINATION lib/${PROJECT_NAME}
)
add_executable(rear_avoid_node src/rear_avoid_node.cpp)

ament_target_dependencies(
  rear_avoid_node
  "rclcpp"
  "geometry_msgs"
  "sensor_msgs"
)

install(TARGETS rear_avoid_node
  DESTINATION lib/${PROJECT_NAME}
)
add_executable(imu_heading_node src/imu_heading_node.cpp)

ament_target_dependencies(
  imu_heading_node
  "rclcpp"
  "geometry_msgs"
  "sensor_msgs"
)

install(TARGETS imu_heading_node
  DESTINATION lib/${PROJECT_NAME}
)

add_executable(pressure_node src/pressure_node.cpp)

ament_target_dependencies(
  pressure_node
  "rclcpp"
  "geometry_msgs"
  "nav_msgs"
  "sensor_msgs"
)

install(TARGETS pressure_node
  DESTINATION lib/${PROJECT_NAME})
ament_package()
