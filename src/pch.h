#pragma once

// Std
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>
#include <expected>

// Vulkan
#include <volk.h>

// Logging
#include "Utils/Logger.h"
#define COLOR_WHITE "\033[0m"
#define COLOR_YELLOW "\033[33m"
#define COLOR_RED "\033[31m"

#define INTERNAL_LOG(color, format_str, ...) imgmap::Logger::Log(std::filesystem::path(__FILE__).stem().string(), imgmap::Logger::Format(format_str __VA_OPT__(,) __VA_ARGS__), color)
#define LOG(format_str, ...) INTERNAL_LOG(imgmap::Logger::Severity::Info, format_str __VA_OPT__(,) __VA_ARGS__)
#define LOG_WARNING(format_str, ...) INTERNAL_LOG(imgmap::Logger::Severity::Warning, format_str __VA_OPT__(,) __VA_ARGS__)
#define LOG_ERROR(format_str, ...) INTERNAL_LOG(imgmap::Logger::Severity::Error, format_str __VA_OPT__(,) __VA_ARGS__)

// Type aliases
namespace imgmap {

using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;

}
