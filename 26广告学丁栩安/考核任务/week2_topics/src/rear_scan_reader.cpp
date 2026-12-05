#include <cmath>
#include <limits>
#include <memory>
#include <algorithm>
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/laser_scan.hpp"

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  auto node = std::make_shared<rclcpp::Node>("rear_scan_reader");
  auto logger = node->get_logger();
  auto clock = node->get_clock();

  auto subscription = node->create_subscription<sensor_msgs::msg::LaserScan>(
    "/scan",
    rclcpp::SensorDataQoS(),
    [logger, clock](sensor_msgs::msg::LaserScan::ConstSharedPtr scan) {
      constexpr double pi = 3.141592653589793;
      constexpr double rear_window = 0.35;

      double closest_distance = std::numeric_limits<double>::infinity();
      double closest_angle = 0.0;

      for (std::size_t i = 0; i < scan->ranges.size(); ++i) {
        const double angle =
          scan->angle_min + static_cast<double>(i) * scan->angle_increment;
        const bool points_backward =
  angle <= -pi + rear_window || angle >= pi - rear_window;

        if (!points_backward) {
          continue;
        }

        const double distance = scan->ranges[i];
        if (std::isfinite(distance) &&
          distance >= scan->range_min &&
          distance <= scan->range_max)
        {
          if (distance < closest_distance) {
  closest_distance = distance;
  closest_angle = angle;
}
        }
      }

      if (std::isfinite(closest_distance)) {
        RCLCPP_INFO_THROTTLE(
          logger, *clock, 1000,
          "整圈最近障碍物：%.2f 米，方向：%.2f 弧度",
closest_distance, closest_angle);
      } else {
        RCLCPP_INFO_THROTTLE(
          logger, *clock, 1000,
          "车尾扫描区域暂时没有有效距离读数");
      }
    });

  RCLCPP_INFO(logger, "开始读取车尾附近的激光雷达数据");
  rclcpp::spin(node);
  rclcpp::shutdown();

  return 0;
}
