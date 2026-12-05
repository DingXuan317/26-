#include <array>
#include <chrono>
#include <cstddef>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  auto node = std::make_shared<rclcpp::Node>("test_publisher");
  auto logger = node->get_logger();

  auto publisher =
    node->create_publisher<std_msgs::msg::String>("/test", 10);

  const std::array<std::string, 5> texts = {
    "哈基米",
    "南北绿豆",
    "啊系噶，嗨呀库",
    "叮咚鸡",
    "欧码子里，曼波"
  };

  std::size_t next_index = 0;

    auto send_one = [publisher, logger, &texts, &next_index]() {
    std_msgs::msg::String message;
    message.data = texts[next_index];

    publisher->publish(message);
    RCLCPP_INFO(logger, "发送消息「%s」", message.data.c_str());

    next_index = (next_index + 1) % texts.size();
  };

  RCLCPP_INFO(logger, "发布者启动成功");

  if (rclcpp::sleep_for(std::chrono::seconds(2))) {
    send_one();
    auto timer = node->create_wall_timer(std::chrono::seconds(1), send_one);
    rclcpp::spin(node);
  }
  rclcpp::shutdown();

  return 0;
}
