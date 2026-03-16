from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description() -> LaunchDescription:
    config = LaunchConfiguration('config')

    return LaunchDescription([
        DeclareLaunchArgument(
            'config',
            default_value=PathJoinSubstitution([
                FindPackageShare('my_foxglove_bridge'),
                'config',
                'bridge_config.yaml',
            ]),
            description='Path to the bridge YAML configuration file.',
        ),
        Node(
            package='my_foxglove_bridge',
            executable='bridge_server',
            name='bridge_server',
            output='screen',
            arguments=['--config', config],
        ),
    ])
