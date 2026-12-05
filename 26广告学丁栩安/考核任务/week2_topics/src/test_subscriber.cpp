#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("test_subscriber");
  auto logger = node->get_logger();

  auto subscription = node->create_subscription<std_msgs::msg::String>(
    "/test", 10,
    [logger](const std_msgs::msg::String & message) {
      RCLCPP_INFO(logger, "收到消息「%s」", message.data.c_str());
    });

  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
