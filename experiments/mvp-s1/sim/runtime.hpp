#ifndef UIM_S1_RUNTIME_HPP
#define UIM_S1_RUNTIME_HPP
#include <uim_s1.h>
#include <cstddef>
#include <cstdint>
#include <vector>
namespace uim_s1 {
struct Point { std::uint64_t time_ns; std::int32_t temperature_mdegc; };
struct Event { std::uint64_t time_ns; std::size_t input_index; };
class Runtime {
public:
 explicit Runtime(std::vector<Point> points);
 uim_s1_hal_t hal();
 uim_s1_provider_t provider();
 void set_time(std::uint64_t value) noexcept;
 void run(std::vector<Event> events, void (*callback)(void*, const Event&), void *user);
 std::uint64_t current_time() const noexcept { return time_; }
private:
 std::vector<Point> points_;
 std::uint64_t time_ = 0;
 static uim_s1_status_t now(void*, std::uint64_t*);
 static uim_s1_status_t enumerate(void*, uim_s1_capability_t*, std::uint32_t, std::uint32_t*);
 static uim_s1_status_t read(void*, std::uint64_t, std::uint64_t, std::int32_t*);
};
}
#endif
