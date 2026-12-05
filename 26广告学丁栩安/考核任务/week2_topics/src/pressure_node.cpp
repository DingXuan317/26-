// 压轴题：小陀螺（自转 + 世界系直线）+ 激光避障
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>

#include "geometry_msgs/msg/twist.hpp"
#include "nav_msgs/msg/odometry.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/laser_scan.hpp"

namespace
{
constexpr int kBins = 36;                 // 世界系障碍表：36 格，每格 10°
constexpr double kPi = 3.141592653589793;

double wrap_angle(double a) { return std::atan2(std::sin(a), std::cos(a)); }

int bin_of(double a)
{
  int b = static_cast<int>(std::floor((a + kPi) / (2.0 * kPi) * kBins));
  return (b % kBins + kBins) % kBins;
}
}  // namespace

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("pressure_node");
  auto logger = node->get_logger();
  auto clock = node->get_clock();
  auto pub = node->create_publisher<geometry_msgs::msg::Twist>("/cmd_vel", 10);

  double theta = 0.0;                     // 车体朝向
  double world_dist[kBins];               // 世界系每个方向最近障碍距离
  std::fill(world_dist, world_dist + kBins, 10.0);

  // 1) 从 /odom 拿车体朝向
  auto odom_sub = node->create_subscription<nav_msgs::msg::Odometry>(
    "/odom", 10,
    [&theta](nav_msgs::msg::Odometry::ConstSharedPtr msg) {
      const auto & q = msg->pose.pose.orientation;
      theta = std::atan2(2.0 * (q.w * q.z + q.x * q.y),
        1.0 - 2.0 * (q.y * q.y + q.z * q.z));
    });

  // 2) 每帧激光转到世界系，填进 36 格障碍表
  auto scan_sub = node->create_subscription<sensor_msgs::msg::LaserScan>(
    "/scan", rclcpp::SensorDataQoS(),
    [&theta, &world_dist](sensor_msgs::msg::LaserScan::ConstSharedPtr scan) {
      for (int i = 0; i < kBins; ++i) {
        world_dist[i] = 10.0;             // 360° 雷达，一帧就能扫遍全向
      }
      for (std::size_t i = 0; i < scan->ranges.size(); ++i) {
        const double d = scan->ranges[i];
        if (!std::isfinite(d) || d < scan->range_min || d > 4.0) {
          continue;
        }
        const double a = theta + scan->angle_min +
          static_cast<double>(i) * scan->angle_increment;
        const int b = bin_of(a);
        world_dist[b] = std::min(world_dist[b], d);
      }
    });

  const double V = 0.15;                  // 世界系前进速度
  const double W = 1.0;                   // 自转角速度
  const double phi0 = 0.0;                // 想去的世界方向
  double phi = phi0;                      // 当前行进方向
  double clear_time = 0.0;
  const double dt = 0.02;

  auto timer = node->create_wall_timer(
    std::chrono::milliseconds(20),
    [&]() {
      // 前方 ±30° 内最近的障碍
      double nearest = 10.0;
      for (int k = -3; k <= 3; ++k) {
        nearest = std::min(nearest, world_dist[bin_of(phi + k * 0.1745)]);
      }

      // 左右各 30°~90° 的空隙
      double left = 10.0;
      double right = 10.0;
      for (int k = 3; k <= 9; ++k) {
        left = std::min(left, world_dist[bin_of(phi + k * 0.1745)]);
        right = std::min(right, world_dist[bin_of(phi - k * 0.1745)]);
      }

      if (nearest < 0.90) {               // 太近，往空的一侧绕
        clear_time = 0.0;
        phi = wrap_angle(phi + (left > right ? 1.2 : -1.2) * dt);
        RCLCPP_INFO_THROTTLE(logger, *clock, 1000,
          "前方 %.2f 米有障碍，向%s绕", nearest, left > right ? "左" : "右");
      } else {
        clear_time += dt;
        if (clear_time > 1.0) {           // 空了一阵，慢慢回到原方向
          const double diff = wrap_angle(phi0 - phi);
          if (std::abs(diff) > 0.02) {
            phi = wrap_angle(phi + (diff > 0 ? 1.0 : -1.0) * 0.20 * dt);
          }
        }
      }

      const double v = (nearest < 0.35) ? 0.0 : V;

      // 3) 核心：世界系速度按 yaw 转回车体系，再叠加自转
      geometry_msgs::msg::Twist cmd;
      cmd.linear.x = v * std::cos(phi - theta);
      cmd.linear.y = v * std::sin(phi - theta);
      cmd.angular.z = W;
      pub->publish(cmd);
    });

  RCLCPP_INFO(logger, "小陀螺+避障启动");
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
