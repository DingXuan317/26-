#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"

struct Action
{
  std::string name;
  double x;
  double y;
  double turn;
  std::chrono::milliseconds duration;
};

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  auto node = std::make_shared<rclcpp::Node>("move_sequence");
  auto logger = node->get_logger();

  auto publisher =
    node->create_publisher<geometry_msgs::msg::Twist>("/cmd_vel", 10);

  const double speed = 0.1;
  const double turn_speed = 0.3;
  const auto move_time = std::chrono::seconds(2);

  const auto full_turn_time = std::chrono::milliseconds(
    static_cast<int>(2.0 * 3.1415926 / turn_speed * 1000.0));

  const std::vector<Action> actions = {
    {"向前", speed, 0.0, 0.0, move_time},
    {"向后", -speed, 0.0, 0.0, move_time},
    {"向左", 0.0, speed, 0.0, move_time},
    {"向右", 0.0, -speed, 0.0, move_time},
    {"逆时针转一圈", 0.0, 0.0, turn_speed, full_turn_time},
    {"顺时针转一圈", 0.0, 0.0, -turn_speed, full_turn_time}
  };

  std::size_t action_index = 0;
  bool action_started = false;
  bool sequence_finished = false;
  auto action_start_time = std::chrono::steady_clock::now();

  auto timer = node->create_wall_timer(
    std::chrono::milliseconds(100),
    [&]() {
      if (sequence_finished) {
        return;
      }

      if (action_index >= actions.size()) {
        publisher->publish(geometry_msgs::msg::Twist());
        RCLCPP_INFO(logger, "动作序列完成，机器人已停止");
        sequence_finished = true;
        return;
      }

      const auto & action = actions[action_index];

      if (!action_started) {
        RCLCPP_INFO(logger, "开始动作：%s", action.name.c_str());
        action_start_time = std::chrono::steady_clock::now();
        action_started = true;
      }

      const auto now = std::chrono::steady_clock::now();
      if (now - action_start_time >= action.duration) {
        publisher->publish(geometry_msgs::msg::Twist());
        RCLCPP_INFO(logger, "完成动作：%s", action.name.c_str());
        ++action_index;
        action_started = false;
        return;
      }

      geometry_msgs::msg::Twist command;
      command.linear.x = action.x;
      command.linear.y = action.y;
      command.angular.z = action.turn;
      publisher->publish(command);
    });

  RCLCPP_INFO(logger, "动作程序已启动");
  rclcpp::spin(node);
  rclcpp::shutdown();

  return 0;
}
