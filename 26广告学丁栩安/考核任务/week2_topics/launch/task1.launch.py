from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        Node(
            package="week2_topics",
            executable="test_subscriber",
            output="screen",
        ),
        Node(
            package="week2_topics",
            executable="test_publisher",
            output="screen",
        ),
    ])
