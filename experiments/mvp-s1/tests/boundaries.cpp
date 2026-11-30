#include "runtime.hpp"
#include "uim_s1.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      std::fprintf(stderr, "%d: %s\n", __LINE__, #x);                          \
      std::exit(1);                                                            \
    }                                                                          \
  } while (0)
struct Fixture {
  unsigned hal_calls = 0, reads = 0;
  int hal_error = 0, read_error = 0;
  uint64_t time = 0;
};
static int32_t now(void *p, uint64_t *out) {
  auto &f = *static_cast<Fixture *>(p);
  ++f.hal_calls;
  *out = f.time;
  return f.hal_error;
}
static int32_t empty(void *, uim_s1_capability_t *, uint32_t, uint32_t *n) {
  *n = 0;
  return 0;
}
static int32_t one(void *, uim_s1_capability_t *out, uint32_t, uint32_t *n) {
  *n = 1;
  out[0] = {11, 1};
  return 0;
}
static int32_t read(void *p, uint64_t, uint64_t, int32_t *out) {
  auto &f = *static_cast<Fixture *>(p);
  ++f.reads;
  *out = std::numeric_limits<int32_t>::min();
  return f.read_error;
}
static bool same(const uim_s1_sample_t &a, const uim_s1_sample_t &b) {
  return a.device_id == b.device_id && a.capability_id == b.capability_id &&
         a.time_ns == b.time_ns && a.temperature_mdegc == b.temperature_mdegc;
}
static bool same(const uim_s1_manifest_t &a, const uim_s1_manifest_t &b) {
  if (a.device_id != b.device_id || a.revision != b.revision ||
      a.capability_count != b.capability_count)
    return false;
  for (unsigned i = 0; i < 4; ++i)
    if (a.capabilities[i].capability_id != b.capabilities[i].capability_id ||
        a.capabilities[i].type != b.capabilities[i].type)
      return false;
  return true;
}
static void errors() {
  Fixture f;
  void *storage = std::malloc(uim_s1_storage_size());
  CHECK(storage);
  uim_s1_hal_t h{1, &f, now};
  uim_s1_provider_t p{1, &f, empty, read};
  uim_s1_device_t *d = nullptr;
  CHECK(uim_s1_init(storage, uim_s1_storage_size(), 7, &h, &p, &d) == 0);
  CHECK(uim_s1_discover(d) == 0);
  uim_s1_sample_t sentinel{17, 19, 23, -31}, out = sentinel;
  CHECK(uim_s1_sample(d, 11, &out) == S1_ENOENT);
  CHECK(same(out, sentinel) && f.hal_calls == 0 && f.reads == 0);
  uim_s1_deinit(d);
  p.enumerate = one;
  CHECK(uim_s1_init(storage, uim_s1_storage_size(), 7, &h, &p, &d) == 0);
  CHECK(uim_s1_discover(d) == 0);
  uim_s1_manifest_t before{}, after{};
  CHECK(uim_s1_manifest(d, &before) == 0);
  f.hal_error = 9;
  CHECK(uim_s1_sample(d, 11, &out) == S1_ECLOCK);
  CHECK(same(out, sentinel) && f.reads == 0);
  CHECK(uim_s1_manifest(d, &after) == 0 && same(before, after));
  f.hal_error = 0;
  f.read_error = 9;
  f.time = 100;
  CHECK(uim_s1_sample(d, 11, &out) == S1_EPROVIDER);
  CHECK(same(out, sentinel));
  CHECK(uim_s1_manifest(d, &after) == 0 && same(before, after));
  f.read_error = 0;
  f.time = 99;
  unsigned reads = f.reads;
  CHECK(uim_s1_sample(d, 11, &out) == S1_ECLOCK);
  CHECK(same(out, sentinel) && f.reads == reads);
  CHECK(uim_s1_manifest(d, &after) == 0 && same(before, after));
  uim_s1_deinit(d);
  unsigned calls = f.hal_calls + f.reads;
  for (unsigned kind = 0; kind < 6; ++kind) {
    h = {1, &f, now};
    p = {1, &f, one, read};
    d = reinterpret_cast<uim_s1_device_t *>(1);
    if (kind == 0)
      p.enumerate = nullptr;
    if (kind == 1)
      p.read_temperature = nullptr;
    if (kind == 2)
      p.abi_version = 2;
    int result =
        uim_s1_init(kind == 3 ? nullptr : storage, uim_s1_storage_size(), 7,
                    kind == 4 ? nullptr : &h, kind == 5 ? nullptr : &p, &d);
    CHECK(result == (kind == 2 ? S1_EUNSUPPORTED : S1_EINVAL) && d == nullptr);
    CHECK(f.hal_calls + f.reads == calls);
  }
  std::free(storage);
}
template <class F> static void invalid(F action) {
  bool caught = false;
  try {
    action();
  } catch (const std::invalid_argument &) {
    caught = true;
  }
  CHECK(caught);
}
static void sim_boundaries() {
  using namespace uim_s1;
  invalid([] { Runtime r({}); });
  invalid([] { Runtime r({{1, 0}}); });
  invalid([] { Runtime r({{0, 0}, {0, 1}}); });
  invalid([] { Runtime r({{0, 0}, {2, 0}, {1, 0}}); });
  invalid([] {
    std::vector<Point> p(1025);
    Runtime r(p);
  });
  Runtime r({{0, std::numeric_limits<int32_t>::min()},
             {10, std::numeric_limits<int32_t>::max()}});
  auto p = r.provider();
  int32_t value = 33;
  CHECK(p.read_temperature(p.user, 11, 9, &value) == 0 &&
        value == std::numeric_limits<int32_t>::min());
  CHECK(p.read_temperature(p.user, 11, 10, &value) == 0 &&
        value == std::numeric_limits<int32_t>::max());
  value = 33;
  CHECK(p.read_temperature(p.user, 99, 10, &value) == S1_ENOENT && value == 33);
  uint32_t count = 9;
  uim_s1_capability_t cap{99, 99};
  CHECK(p.enumerate(p.user, &cap, 0, &count) == S1_EBUFFER &&
        cap.capability_id == 99 && count == 9);
  unsigned calls = 0;
  auto cb = [](void *u, const Event &) { ++*static_cast<unsigned *>(u); };
  r.run({}, cb, &calls);
  CHECK(calls == 0);
  invalid([&] { r.run({}, nullptr, &calls); });
  invalid([&] { r.run(std::vector<Event>(1025), cb, &calls); });
  CHECK(calls == 0);
}
static void integrated() {
  using namespace uim_s1;
  Runtime r({{0, 25000}, {10, -5000}});
  auto h = r.hal();
  auto p = r.provider();
  void *storage = std::malloc(uim_s1_storage_size());
  CHECK(storage);
  uim_s1_device_t *d = nullptr;
  CHECK(uim_s1_init(storage, uim_s1_storage_size(), 42, &h, &p, &d) == 0);
  CHECK(uim_s1_discover(d) == 0);
  struct Trace {
    uim_s1_device_t *d;
    std::vector<uim_s1_sample_t> samples;
    std::vector<size_t> indices;
  };
  Trace t{d, {}, {}};
  r.run(
      {{10, 2}, {0, 0}, {10, 1}},
      [](void *u, const Event &e) {
        auto &t = *static_cast<Trace *>(u);
        uim_s1_sample_t s{};
        CHECK(uim_s1_sample(t.d, 11, &s) == 0);
        t.samples.push_back(s);
        t.indices.push_back(e.input_index);
      },
      &t);
  CHECK(t.indices == std::vector<size_t>({0, 1, 2}));
  CHECK(t.samples.size() == 3);
  CHECK(t.samples[0].time_ns == 0 && t.samples[0].temperature_mdegc == 25000);
  for (size_t i = 1; i < 3; ++i)
    CHECK(t.samples[i].device_id == 42 && t.samples[i].capability_id == 11 &&
          t.samples[i].time_ns == 10 &&
          t.samples[i].temperature_mdegc == -5000);
  uim_s1_deinit(d);
  std::free(storage);
}
int main(int argc, char **argv) {
  CHECK(argc == 2);
  std::string name = argv[1];
  if (name == "errors")
    errors();
  else if (name == "sim")
    sim_boundaries();
  else if (name == "integrated")
    integrated();
  else
    return 2;
  return 0;
}
