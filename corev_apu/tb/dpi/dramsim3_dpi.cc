#include <svdpi.h>

#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>

// 260313: Added a small DPI wrapper so the Verilator testharness can drive
// DRAMsim3 at runtime while keeping the existing RTL/test flow unchanged.
#if defined(CVA6_DRAMSIM3_LINKED) && __has_include("dramsim3.h")
#include "dramsim3.h"
#define CVA6_DRAMSIM3_AVAILABLE 1
#else
#define CVA6_DRAMSIM3_AVAILABLE 0
#endif

namespace {

#if CVA6_DRAMSIM3_AVAILABLE
std::unique_ptr<dramsim3::MemorySystem> g_memory_system;
std::deque<uint64_t> g_read_done;
std::deque<uint64_t> g_write_done;
std::string g_config_file;
std::string g_output_dir;
uint64_t g_clock_ticks = 0;
uint64_t g_read_transactions = 0;
uint64_t g_write_transactions = 0;
uint64_t g_read_completions = 0;
uint64_t g_write_completions = 0;

void read_done_callback(uint64_t addr) {
  g_read_completions++;
  g_read_done.push_back(addr);
}

void write_done_callback(uint64_t addr) {
  g_write_completions++;
  g_write_done.push_back(addr);
}

std::filesystem::path StatsTextPath() {
  return std::filesystem::path(g_output_dir) / "dramsim3.txt";
}

void WriteFallbackStatsFile(const std::string& reason) {
  // 260313: Always leave a human-readable DRAMsim3 text report behind even when
  // the upstream library does not emit dramsim3.txt for short/special runs.
  std::ofstream out(StatsTextPath(), std::ofstream::out | std::ofstream::trunc);
  if (!out.is_open()) {
    return;
  }

  out << "DRAMsim3 fallback report\n";
  out << "reason = " << reason << "\n";
  out << "config_file = " << g_config_file << "\n";
  out << "output_dir = " << g_output_dir << "\n";
  out << "clock_ticks = " << g_clock_ticks << "\n";
  out << "read_transactions = " << g_read_transactions << "\n";
  out << "write_transactions = " << g_write_transactions << "\n";
  out << "read_completions = " << g_read_completions << "\n";
  out << "write_completions = " << g_write_completions << "\n";
}
#endif

}  // namespace

extern "C" int dramsim3_init(const char* config_file, const char* output_dir) {
#if CVA6_DRAMSIM3_AVAILABLE
  try {
    g_config_file = config_file ? config_file : "";
    g_output_dir = output_dir ? output_dir : ".";
    std::filesystem::create_directories(g_output_dir);
    g_read_done.clear();
    g_write_done.clear();
    g_clock_ticks = 0;
    g_read_transactions = 0;
    g_write_transactions = 0;
    g_read_completions = 0;
    g_write_completions = 0;
    g_memory_system = std::make_unique<dramsim3::MemorySystem>(
        g_config_file, g_output_dir, read_done_callback, write_done_callback);
    return 1;
  } catch (...) {
    g_memory_system.reset();
    return 0;
  }
#else
  (void)config_file;
  (void)output_dir;
  return 0;
#endif
}

extern "C" int dramsim3_can_accept(unsigned long long addr, svBit is_write) {
#if CVA6_DRAMSIM3_AVAILABLE
  if (!g_memory_system) {
    return 0;
  }
  return g_memory_system->WillAcceptTransaction(addr, is_write != 0) ? 1 : 0;
#else
  (void)addr;
  (void)is_write;
  return 0;
#endif
}

extern "C" int dramsim3_add_transaction(unsigned long long addr, svBit is_write) {
#if CVA6_DRAMSIM3_AVAILABLE
  if (!g_memory_system) {
    return 0;
  }
  if (!g_memory_system->AddTransaction(addr, is_write != 0)) {
    return 0;
  }
  if (is_write != 0) {
    g_write_transactions++;
  } else {
    g_read_transactions++;
  }
  return 1;
#else
  (void)addr;
  (void)is_write;
  return 0;
#endif
}

extern "C" void dramsim3_tick() {
#if CVA6_DRAMSIM3_AVAILABLE
  if (g_memory_system) {
    g_clock_ticks++;
    g_memory_system->ClockTick();
  }
#endif
}

extern "C" int dramsim3_poll_read_done(unsigned long long* addr) {
#if CVA6_DRAMSIM3_AVAILABLE
  if (!g_memory_system || g_read_done.empty()) {
    return 0;
  }
  if (addr != nullptr) {
    *addr = g_read_done.front();
  }
  g_read_done.pop_front();
  return 1;
#else
  (void)addr;
  return 0;
#endif
}

extern "C" int dramsim3_poll_write_done(unsigned long long* addr) {
#if CVA6_DRAMSIM3_AVAILABLE
  if (!g_memory_system || g_write_done.empty()) {
    return 0;
  }
  if (addr != nullptr) {
    *addr = g_write_done.front();
  }
  g_write_done.pop_front();
  return 1;
#else
  (void)addr;
  return 0;
#endif
}

extern "C" void dramsim3_print_stats() {
#if CVA6_DRAMSIM3_AVAILABLE
  if (g_memory_system) {
    try {
      g_memory_system->PrintStats();
    } catch (...) {
      WriteFallbackStatsFile("dramsim3 PrintStats() threw an exception");
      return;
    }

    const auto stats_path = StatsTextPath();
    std::error_code ec;
    const bool stats_missing =
        !std::filesystem::exists(stats_path, ec) ||
        std::filesystem::file_size(stats_path, ec) == 0;
    if (stats_missing) {
      WriteFallbackStatsFile(
          "upstream DRAMsim3 did not emit dramsim3.txt; wrote fallback summary");
    }
  }
#endif
}
