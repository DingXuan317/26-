// 任务二(2) 倒车避障节点
//
// 流程：
//   1. 原地旋转 180°（用 /imu/data 的 yaw 闭环），让车尾对准障碍物
//   2. 保持朝向倒车接近障碍物，同时用 /scan 的车尾扇区测距
//   3. 车尾距离小于阈值时，一边倒车一边转向，从障碍物旁边绕过去
//   4. 绕开后继续倒车拉开距离，最后停车
//
// 话题：订阅 /scan、/imu/data，发布 /cmd_vel

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>

#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/imu.hpp"
#include "sensor_msgs/msg/laser_scan.hpp"

namespace
{
constexpr double kPi = 3.141592653589793;

// 车尾扇区（以正后方为中心，左右各 34°）
constexpr double kRearWindow = 0.6;
// 左右侧向扇区，用于判断往哪边绕
constexpr double kSideWindow = 0.6;

// 触发绕行的车尾距离
constexpr double kAvoidDistance = 0.95;
// 安全距离，再近就直接停车
constexpr double kEmergencyDistance = 0.30;

// 旋转目标误差
constexpr double kRotateTolerance = 0.02;

double wrap_angle(double angle)
{
  return std::atan2(std::sin(angle), std::cos(angle));
}

double clamp_value(double value, double lower, double upper)
{
  return std::max(lower, std::min(upper, value));
}

enum class Phase
{
  WAIT_FOR_DATA,
  ROTATE_180,
  BACK_UP,
  ARC_AROUND,
  DRIVE_AWAY,
  FINISHED
};
}  // namespace

int main(int argc, char * argv[])
{
  using namespace std::chrono_literals;

  rclcpp::init(argc, argv);

  auto node = std::make_shared<rclcpp::Node>("rear_avoid_node");
  auto logger = node->get_logger();
  auto clock = node->get_clock();

  auto publisher =
    node->create_publisher<geometry_msgs::msg::Twist>("/cmd_vel", 10);

  // ---------- 传感器数据 ----------
  double rear_distance = std::numeric_limits<double>::infinity();
  double left_distance = std::numeric_limits<double>::infinity();
  double right_distance = std::numeric_limits<double>::infinity();
  bool scan_received = false;

  double current_yaw = 0.0;
  bool imu_received = false;

  auto scan_subscription = node->create_subscription<sensor_msgs::msg::LaserScan>(
    "/scan",
    rclcpp::SensorDataQoS(),
    [&](sensor_msgs::msg::LaserScan::ConstSharedPtr scan) {
      double rear = std::numeric_limits<double>::infinity();
      double left = std::numeric_limits<double>::infinity();
      double right = std::numeric_limits<double>::infinity();

      for (std::size_t i = 0; i < scan->ranges.size(); ++i) {
        const double distance = scan->ranges[i];
        if (!std::isfinite(distance) ||
          distance < scan->range_min ||
          distance > scan->range_max)
        {
          continue;
        }

        const double angle = wrap_angle(
          scan->angle_min + static_cast<double>(i) * scan->angle_increment);

        if (std::abs(angle) > kPi - kRearWindow) {
          rear = std::min(rear, distance);
        } else if (std::abs(angle - kPi / 2.0) < kSideWindow) {
          left = std::min(left, distance);
        } else if (std::abs(angle + kPi / 2.0) < kSideWindow) {
          right = std::min(right, distance);
        }
      }

      rear_distance = rear;
      left_distance = left;
      right_distance = right;
      scan_received = true;
    });

  auto imu_subscription = node->create_subscription<sensor_msgs::msg::Imu>(
    "/imu/data",
    rclcpp::SensorDataQoS(),
    [&](sensor_msgs::msg::Imu::ConstSharedPtr message) {
      const auto & q = message->orientation;

      const double sin_yaw = 2.0 * (q.w * q.z + q.x * q.y);
      const double cos_yaw = 1.0 - 2.0 * (q.y * q.y + q.z * q.z);

      current_yaw = std::atan2(sin_yaw, cos_yaw);
      imu_received = true;
    });

  // ---------- 状态机 ----------
  Phase phase = Phase::WAIT_FOR_DATA;
  bool sequence_started = false;
  double target_yaw = 0.0;
  double arc_start_yaw = 0.0;
  double arc_end_yaw = 0.0;
  double turn_sign = 1.0;
  std::chrono::steady_clock::time_point phase_start =
    std::chrono::steady_clock::now();

  auto timer = node->create_wall_timer(
    std::chrono::milliseconds(50),
    [&]() {
      geometry_msgs::msg::Twist command;

      if (!scan_received || !imu_received) {
        publisher->publish(command);
        RCLCPP_INFO_THROTTLE(
          logger, *clock, 2000, "等待 /scan 和 /imu/data 数据");
        return;
      }

      if (!sequence_started) {
        sequence_started = true;
        target_yaw = wrap_angle(current_yaw + kPi);
        phase = Phase::ROTATE_180;
        phase_start = std::chrono::steady_clock::now();
        RCLCPP_INFO(
          logger,
          "当前 yaw = %.3f，目标 yaw = %.3f，开始原地旋转 180°",
          current_yaw, target_yaw);
      }

      const auto now = std::chrono::steady_clock::now();
      const double elapsed =
        std::chrono::duration<double>(now - phase_start).count();

      switch (phase) {
        case Phase::ROTATE_180: {
            const double error = wrap_angle(target_yaw - current_yaw);

            if (std::abs(error) < kRotateTolerance || elapsed > 15.0) {
              publisher->publish(command);
              RCLCPP_INFO(
                logger,
                "原地旋转完成，yaw = %.3f（残差 %.3f 弧度），车尾已对准障碍物",
                current_yaw, error);
              phase = Phase::BACK_UP;
              phase_start = now;
              return;
            }

            command.angular.z = clamp_value(1.2 * error, -0.65, 0.65);
            publisher->publish(command);

            RCLCPP_INFO_THROTTLE(
              logger, *clock, 1000,
              "旋转中，yaw = %.3f，剩余误差 %.3f 弧度", current_yaw, error);
            return;
          }

        case Phase::BACK_UP: {
            const double error = wrap_angle(target_yaw - current_yaw);

            if (rear_distance < kEmergencyDistance) {
              publisher->publish(geometry_msgs::msg::Twist());
              RCLCPP_ERROR(
                logger, "车尾距离 %.2f 米，紧急停车", rear_distance);
              phase = Phase::FINISHED;
              phase_start = now;
              return;
            }

            if (rear_distance <= kAvoidDistance) {
              publisher->publish(geometry_msgs::msg::Twist());
              turn_sign = (right_distance >= left_distance) ? 1.0 : -1.0;
              arc_start_yaw = current_yaw;
              phase = Phase::ARC_AROUND;
              phase_start = now;
              RCLCPP_INFO(
                logger,
                "车尾障碍物 %.2f 米（左侧 %.2f 米 / 右侧 %.2f 米），向%s侧倒车绕行",
                rear_distance, left_distance, right_distance,
                turn_sign > 0.0 ? "右" : "左");
              return;
            }

            if (elapsed > 20.0) {
              publisher->publish(geometry_msgs::msg::Twist());
              RCLCPP_WARN(
                logger, "倒车 20 秒仍未在车尾发现障碍物，结束");
              phase = Phase::FINISHED;
              phase_start = now;
              return;
            }

            command.linear.x = -0.22;
            command.angular.z = clamp_value(0.6 * error, -0.2, 0.2);
            publisher->publish(command);

            if (std::isfinite(rear_distance)) {
              RCLCPP_INFO_THROTTLE(
                logger, *clock, 1000,
                "倒车中，车尾最近障碍物 %.2f 米", rear_distance);
            } else {
              RCLCPP_INFO_THROTTLE(
                logger, *clock, 2000, "倒车中，车尾扇区暂无有效读数");
            }
            return;
          }

        case Phase::ARC_AROUND: {
            const double turned = std::abs(wrap_angle(current_yaw - arc_start_yaw));

            if (rear_distance < kEmergencyDistance) {
              publisher->publish(geometry_msgs::msg::Twist());
              RCLCPP_ERROR(
                logger, "绕行时车尾距离 %.2f 米，紧急停车", rear_distance);
              phase = Phase::FINISHED;
              phase_start = now;
              return;
            }

            if (turned >= 1.57 || elapsed > 7.0) {
              publisher->publish(command);
              arc_end_yaw = current_yaw;
              phase = Phase::DRIVE_AWAY;
              phase_start = now;
              RCLCPP_INFO(
                logger,
                "绕行完成，已转过 %.2f 弧度，继续倒车脱离障碍物", turned);
              return;
            }

            command.linear.x = -0.10;
            command.angular.z = turn_sign * 0.5;
            publisher->publish(command);

            RCLCPP_INFO_THROTTLE(
              logger, *clock, 1000,
              "绕行中，已转过 %.2f 弧度，车尾距离 %.2f 米",
              turned, rear_distance);
            return;
          }

        case Phase::DRIVE_AWAY: {
            if (elapsed > 7.0) {
              publisher->publish(geometry_msgs::msg::Twist());
              RCLCPP_INFO(logger, "倒车避障完成，机器人停止");
              phase = Phase::FINISHED;
              phase_start = now;
              return;
            }

            const double error = wrap_angle(arc_end_yaw - current_yaw);
            command.linear.x = -0.13;
            command.angular.z = clamp_value(0.8 * error, -0.25, 0.25);
            publisher->publish(command);
            return;
          }

        case Phase::WAIT_FOR_DATA:
        case Phase::FINISHED:
        default:
          publisher->publish(command);
          return;
      }
    });

  RCLCPP_INFO(logger, "倒车避障程序启动：旋转 180° -> 倒车接近 -> 绕行避障");
  rclcpp::spin(node);

  publisher->publish(geometry_msgs::msg::Twist());
  rclcpp::shutdown();

  return 0;
}
