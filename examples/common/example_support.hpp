#pragma once

#include <NoGraphicsAPI/NoGraphicsAPI.hpp>

// Free the returned buffer after creating the PSO that uses it.
gpu::Span<byte> read_shader(const char* path) noexcept;
void read_binary_file(const char* path, gpu::Span<byte> data) noexcept;

double example_time_seconds() noexcept;

void* open_example_window(const char* title, uint32 width, uint32 height) noexcept;
bool pump_example_window(void* window) noexcept;
void close_example_window(void*& window) noexcept;

#if defined(__linux__) && !defined(__ANDROID__)
void* get_example_window(void* window);
void* get_example_display(void* window);
gpu::uint32x2 get_example_window_size(void* window);
#endif
