#include "my_foxglove_bridge/bridge_config.hpp"
#include "my_foxglove_bridge/bridge_server.hpp"
#include "my_foxglove_bridge/client/ws_client.hpp"
#include "my_foxglove_bridge/ros_message_codec.hpp"
#include "my_foxglove_bridge/ros_type_support_cache.hpp"

#include <rclcpp/executors/multi_threaded_executor.hpp>
#include <rclcpp/rclcpp.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <future>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

inline constexpr double kNanosPerSecond = 1'000'000'000.0;
inline constexpr std::uint8_t kPayloadPatternModulus = 251U;
inline constexpr std::uint32_t kBenchmarkDiscoveryIntervalMs = 250;
inline constexpr double kP95Percentile = 0.95;
inline constexpr double kP99Percentile = 0.99;
inline constexpr double kSingleThreadBottleneckThreshold = 0.60;

struct BenchmarkOptions {
  std::filesystem::path results_path{"benchmark-results.json"};
  std::size_t clients{my_foxglove_bridge::defaults::kMaxClients};
  std::size_t messages_per_client{256};
  std::size_t payload_bytes{512};
};

struct BenchmarkResults {
  double p95_latency_ms{0.0};
  double p99_latency_ms{0.0};
  double throughput_msgs_per_sec{0.0};
  int concurrent_clients{0};
  std::size_t executor_threads{0};
  double max_thread_share{0.0};
  bool single_thread_bottleneck{false};
  std::vector<double> thread_cpu_seconds;
};

void print_usage() {
  std::cout << "Usage: bridge_benchmark [--results-path PATH] [--clients N] "
               "[--messages-per-client N] [--payload-bytes N]\n";
}

auto parse_size(const std::string& value, const char* option_name) -> std::size_t {
  try {
    return static_cast<std::size_t>(std::stoull(value));
  } catch (const std::exception&) {
    throw std::runtime_error(std::string("invalid value for ") + option_name + ": " + value);
  }
}

auto parse_args(int argc, char* argv[]) -> BenchmarkOptions {
  BenchmarkOptions options;
  for (int index = 1; index < argc; ++index) {
    const std::string argument(argv[index]);
    if (argument == "--help") {
      print_usage();
      std::exit(0);
    }
    if (index + 1 >= argc) {
      throw std::runtime_error("missing value after " + argument);
    }

    if (argument == "--results-path") {
      options.results_path = argv[++index];
      continue;
    }
    if (argument == "--clients") {
      options.clients = parse_size(argv[++index], "--clients");
      continue;
    }
    if (argument == "--messages-per-client") {
      options.messages_per_client = parse_size(argv[++index], "--messages-per-client");
      continue;
    }
    if (argument == "--payload-bytes") {
      options.payload_bytes = parse_size(argv[++index], "--payload-bytes");
      continue;
    }

    throw std::runtime_error("unknown argument: " + argument);
  }

  if (options.clients == 0) {
    throw std::runtime_error("--clients must be greater than zero");
  }
  if (options.messages_per_client == 0) {
    throw std::runtime_error("--messages-per-client must be greater than zero");
  }
  if (options.payload_bytes == 0) {
    throw std::runtime_error("--payload-bytes must be greater than zero");
  }
  return options;
}

auto current_thread_cpu_seconds() -> double {
  timespec cpu_time{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &cpu_time) != 0) {
    throw std::runtime_error("failed to read thread CPU time");
  }
  return static_cast<double>(cpu_time.tv_sec) +
         (static_cast<double>(cpu_time.tv_nsec) / kNanosPerSecond);
}

auto percentile_ms(std::vector<double> samples, const double percentile) -> double {
  if (samples.empty()) {
    return 0.0;
  }
  std::sort(samples.begin(), samples.end());
  const auto index =
      static_cast<std::size_t>(std::ceil(percentile * static_cast<double>(samples.size())) - 1.0);
  return samples[std::min(index, samples.size() - 1)];
}

auto make_payload(const std::size_t payload_bytes) -> std::vector<std::uint8_t> {
  std::vector<std::uint8_t> payload(payload_bytes);
  for (std::size_t index = 0; index < payload.size(); ++index) {
    payload[index] = static_cast<std::uint8_t>(index % kPayloadPatternModulus);
  }
  return payload;
}

auto to_string(const rclcpp::CallbackGroupType group_type) -> const char* {
  switch (group_type) {
  case rclcpp::CallbackGroupType::MutuallyExclusive:
    return "mutually_exclusive";
  case rclcpp::CallbackGroupType::Reentrant:
    return "reentrant";
  }
  return "unknown";
}

auto run_benchmark(const BenchmarkOptions& options,
                   const std::shared_ptr<my_foxglove_bridge::BridgeServer>& server)
    -> BenchmarkResults {
  if (!server->started()) {
    server->start();
  }

  rclcpp::executors::MultiThreadedExecutor executor(rclcpp::ExecutorOptions(),
                                                    server->recommended_executor_threads());
  executor.add_node(server);

  std::atomic_bool keep_spinning{true};
  std::thread executor_thread([&executor, &keep_spinning]() {
    while (keep_spinning.load()) {
      executor.spin_some();
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  });

  my_foxglove_bridge::RosTypeSupportCache schema_cache;
  const auto payload = make_payload(options.payload_bytes);
  const std::size_t total_messages = options.clients * options.messages_per_client;

  std::mutex latencies_mutex;
  std::vector<double> latencies_ms;
  latencies_ms.reserve(total_messages);
  std::vector<double> thread_cpu_seconds(options.clients, 0.0);
  std::vector<std::thread> workers;
  workers.reserve(options.clients);
  std::exception_ptr worker_failure;
  std::mutex worker_failure_mutex;

  std::promise<void> start_promise;
  auto start_signal = start_promise.get_future().share();

  for (std::size_t client_index = 0; client_index < options.clients; ++client_index) {
    workers.emplace_back([&, client_index]() {
      try {
        my_foxglove_bridge::RosMessageCodec codec(schema_cache);
        my_foxglove_bridge::WsClient client(
            "ws://127.0.0.1:" + std::to_string(server->config().port) + "/benchmark");
        std::ostringstream sink;
        std::vector<double> local_latencies_ms;
        local_latencies_ms.reserve(options.messages_per_client);

        client.connect(sink);
        start_signal.wait();
        const auto cpu_start = current_thread_cpu_seconds();
        for (std::size_t message_index = 0; message_index < options.messages_per_client;
             ++message_index) {
          const auto operation_start = Clock::now();
          const auto encoded_json = codec.encode_json("std_msgs/msg/String", payload);
          const auto decoded_payload = codec.decode_json("std_msgs/msg/String", encoded_json);
          if (decoded_payload.empty()) {
            throw std::runtime_error("synthetic benchmark decode returned an empty payload");
          }

          const auto should_continue =
              client.execute_command("publish 81 /benchmark std_msgs/msg/String json", sink);
          if (!should_continue) {
            throw std::runtime_error("synthetic benchmark client stopped unexpectedly");
          }

          const auto operation_end = Clock::now();
          local_latencies_ms.push_back(
              std::chrono::duration<double, std::milli>(operation_end - operation_start).count());
        }

        const auto cpu_end = current_thread_cpu_seconds();
        client.disconnect(sink);

        thread_cpu_seconds[client_index] = cpu_end - cpu_start;
        std::lock_guard<std::mutex> lock(latencies_mutex);
        latencies_ms.insert(latencies_ms.end(), local_latencies_ms.begin(),
                            local_latencies_ms.end());
      } catch (...) {
        std::lock_guard<std::mutex> lock(worker_failure_mutex);
        if (!worker_failure) {
          worker_failure = std::current_exception();
        }
      }
    });
  }

  const auto wall_start = Clock::now();
  start_promise.set_value();
  for (auto& worker : workers) {
    worker.join();
  }
  const auto wall_end = Clock::now();

  if (worker_failure) {
    keep_spinning.store(false);
    executor_thread.join();
    server->stop();
    executor.remove_node(server);
    std::rethrow_exception(worker_failure);
  }

  keep_spinning.store(false);
  executor_thread.join();
  server->stop();
  executor.remove_node(server);

  const auto elapsed_seconds = std::chrono::duration<double>(wall_end - wall_start).count();
  const double total_cpu_seconds =
      std::accumulate(thread_cpu_seconds.begin(), thread_cpu_seconds.end(), 0.0);
  const double max_cpu_seconds =
      thread_cpu_seconds.empty()
          ? 0.0
          : *std::max_element(thread_cpu_seconds.begin(), thread_cpu_seconds.end());

  BenchmarkResults results;
  results.p95_latency_ms = percentile_ms(latencies_ms, kP95Percentile);
  results.p99_latency_ms = percentile_ms(latencies_ms, kP99Percentile);
  results.throughput_msgs_per_sec =
      elapsed_seconds <= 0.0 ? 0.0 : static_cast<double>(total_messages) / elapsed_seconds;
  results.concurrent_clients = static_cast<int>(options.clients);
  results.executor_threads = server->recommended_executor_threads();
  results.max_thread_share = total_cpu_seconds <= 0.0 ? 0.0 : max_cpu_seconds / total_cpu_seconds;
  results.single_thread_bottleneck = results.max_thread_share > kSingleThreadBottleneckThreshold;
  results.thread_cpu_seconds = std::move(thread_cpu_seconds);
  return results;
}

void write_results_json(const BenchmarkOptions& options, const BenchmarkResults& results,
                        const my_foxglove_bridge::BridgeServer& server) {
  if (options.results_path.has_parent_path()) {
    std::filesystem::create_directories(options.results_path.parent_path());
  }

  std::ofstream output(options.results_path);
  if (!output) {
    throw std::runtime_error("failed to open benchmark results path: " +
                             options.results_path.string());
  }

  output << std::fixed << std::setprecision(3);
  output << "{\n";
  output << "  \"benchmark_scope\": \"synthetic_codec_command_path\",\n";
  output << "  \"p95_latency_ms\": " << results.p95_latency_ms << ",\n";
  output << "  \"p99_latency_ms\": " << results.p99_latency_ms << ",\n";
  output << "  \"throughput_msgs_per_sec\": " << results.throughput_msgs_per_sec << ",\n";
  output << "  \"concurrent_clients\": " << results.concurrent_clients << ",\n";
  output << "  \"messages_per_client\": " << options.messages_per_client << ",\n";
  output << "  \"payload_bytes\": " << options.payload_bytes << ",\n";
  output << "  \"callback_groups\": {\n";
  output << R"(    "discovery": ")" << to_string(server.discovery_callback_group_type()) << "\",\n";
  output << R"(    "client_io": ")" << to_string(server.client_callback_group_type()) << "\",\n";
  output << "    \"executor_threads\": " << results.executor_threads << "\n";
  output << "  },\n";
  output << "  \"cpu_profile\": {\n";
  output << "    \"sample_type\": \"clock_thread_cputime_id\",\n";
  output << "    \"max_thread_share\": " << results.max_thread_share << ",\n";
  output << "    \"single_thread_bottleneck\": "
         << (results.single_thread_bottleneck ? "true" : "false") << ",\n";
  output << "    \"thread_cpu_seconds\": [";

  for (std::size_t index = 0; index < results.thread_cpu_seconds.size(); ++index) {
    if (index != 0) {
      output << ", ";
    }
    output << results.thread_cpu_seconds[index];
  }

  output << "]\n";
  output << "  }\n";
  output << "}\n";
}

}  // namespace

auto main(int argc, char* argv[]) -> int {
  try {
    const auto options = parse_args(argc, argv);
    rclcpp::init(argc, argv);

    my_foxglove_bridge::BridgeConfig config;
    config.max_clients = static_cast<std::uint32_t>(options.clients);
    config.topic_discovery_interval_ms = kBenchmarkDiscoveryIntervalMs;
    auto server = std::make_shared<my_foxglove_bridge::BridgeServer>(config);
    const auto results = run_benchmark(options, server);
    write_results_json(options, results, *server);

    if (rclcpp::ok()) {
      rclcpp::shutdown();
    }
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "bridge_benchmark failed: " << error.what() << '\n';
  }

  if (rclcpp::ok()) {
    rclcpp::shutdown();
  }
  return 1;
}
