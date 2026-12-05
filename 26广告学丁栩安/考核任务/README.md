# 考核任务（85 分）· 26广告学丁栩安

## 环境

- Ubuntu 22.04.5 LTS + ROS 2 Humble
- 仿真场景由课程包 `wpr_simulation2` 提供（`ros2 launch wpr_simulation2 wpb_simple.launch.py`），本目录只提交自己写的 `week2_topics` 功能包

## 编译

```bash
source /opt/ros/humble/setup.bash
cd ~/222_ws
colcon build --packages-select week2_topics
source install/setup.bash
```

## 各任务对应的节点与启动命令

| 任务 | 节点 | 启动命令 |
| --- | --- | --- |
| 一：发布者 + 订阅者 + launch | test_publisher / test_subscriber | `ros2 launch week2_topics task1.launch.py` |
| 二(1)：六个连贯动作 | move_sequence | `ros2 run week2_topics move_sequence` |
| 二(2)：倒车避障 | rear_avoid_node | `ros2 run week2_topics rear_avoid_node` |
| 三：航向锁定（IMU + P 控制） | imu_heading_node | `ros2 run week2_topics imu_heading_node` |
| 压轴：小陀螺 + 激光避障 | pressure_node | `ros2 run week2_topics pressure_node` |

运行每个节点前都要先开好仿真，并在同一个终端里 source 过 `install/setup.bash`。

## 实现要点

- **任务一**：话题固定 `/test`，类型 `std_msgs/String`；启动先打印一次「发布者启动成功」，等待 2 秒后每 1 秒轮换发送 5 句台词；订阅者逐条打印收到的原文；launch 同时拉起两个节点。
- **任务二(1)**：按「向前 → 向后 → 向左 → 向右 → 逆时针一圈 → 顺时针一圈」顺序发布 `/cmd_vel`，靠 `/cmd_vel` 的线速度/角速度与时序控制完成，无需反馈。
- **任务二(2)**：先用 `/imu/data` 闭环原地旋转 180°（残差 < 0.02 rad），再用 `/scan` 车尾 ±34° 扇区测距倒车接近；距离 ≤ 0.95 m 时比较左右空隙，边倒车边转向绕行 90°，随后继续倒车脱离并停车；留 0.30 m 紧急停车保护。
- **任务三**：订阅 `/imu/data`，由四元数解出 yaw，目标朝向 0 rad，P 控制输出 `angular.z`，误差小于 0.03 rad 时停车。
- **压轴**：关键在于本车底盘给的是**车体系**速度，恒定 `vx` 加恒定 `wz` 只会走圆弧。所以每帧先把「想走的世界方向 φ」按 yaw 旋回车体系：

  ```text
  vx = V · cos(φ − θ)
  vy = V · sin(φ − θ)
  wz = W            （固定，自转不参与避障）
  ```

  激光随车体旋转，所以把每束光的角度加上 yaw 转到世界系，建成 36 格（每格 10°）障碍表；行进方向 φ 前方 ±30° 内 0.9 m 有障碍时，向左右空隙大的一侧偏转，绕开后自动回正。自转与避障完全解耦。

## 已知限制

- 只在 `wpb_simple` 场景（原点正前方 3 m 处一个书架）上验证；
- `planar_move` 为运动学插件，没有加减速过程，参数按仿真调，换实车需要重调。
