#include <algorithm>
#include <cmath>
#include <memory>
#include <chrono>

#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/imu.hpp"

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  auto node = std::make_shared<rclcpp::Node>("imu_heading_node");
  auto logger = node->get_logger();
  auto clock = node->get_clock();

  auto publisher =
    node->create_publisher<geometry_msgs::msg::Twist>("/cmd_vel", 10);

  constexpr double target_yaw = 0.0;
  constexpr double proportional_gain = 0.8;
  constexpr double max_turn_speed = 0.35;
  constexpr double alignment_tolerance = 0.03;

  double current_yaw = 0.0;
  bool imu_received = false;
  bool aligned = false;

  auto subscription = node->create_subscription<sensor_msgs::msg::Imu>(
    "/imu/data",
    rclcpp::SensorDataQoS(),
    [&](sensor_msgs::msg::Imu::ConstSharedPtr message) {
      const auto & q = message->orientation;

      const double sin_yaw =
        2.0 * (q.w * q.z + q.x * q.y);
      const double cos_yaw =
        1.0 - 2.0 * (q.y * q.y + q.z * q.z);

      current_yaw = std::atan2(sin_yaw, cos_yaw);
      imu_received = true;
    });

  auto timer = node->create_wall_timer(
    std::chrono::milliseconds(100),
    [&]() {
      geometry_msgs::msg::Twist command;

      if (!imu_received) {
        publisher->publish(command);
        RCLCPP_INFO_THROTTLE(
          logger, *clock, 2000, "等待 IMU 朝向数据");
        return;
      }

      const double raw_error = target_yaw - current_yaw;
      const double error = std::atan2(
        std::sin(raw_error), std::cos(raw_error));

      if (std::abs(error) <= alignment_tolerance) {
        publisher->publish(command);

        if (!aligned) {
          RCLCPP_INFO(
            logger, "已到达目标朝向，当前 yaw = %.3f 弧度", current_yaw);
          aligned = true;
        }
        return;
      }

      aligned = false;
      command.angular.z = std::clamp(
        proportional_gain * error,
        -max_turn_speed,
        max_turn_speed);

      publisher->publish(command);

      RCLCPP_INFO_THROTTLE(
        logger, *clock, 1000,
        "当前 yaw = %.3f，目标 yaw = %.3f，误差 = %.3f，转向速度 = %.3f",
        current_yaw, target_yaw, error, command.angular.z);
    });

  RCLCPP_INFO(logger, "航向修正节点已启动，目标朝向为 0 弧度");
  rclcpp::spin(node);
  rclcpp::shutdown();

  return 0;
}
