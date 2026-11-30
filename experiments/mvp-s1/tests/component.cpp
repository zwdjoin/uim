#include "runtime.hpp"
#include "uim_s1.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #x);                     \
      std::exit(1);                                                            \
    }                                                                          \
  } while (0)
struct State {
  uint32_t count = 1;
  uim_s1_capability_t caps[4] = {{11, 1}, {2, 1}, {3, 1}, {4, 1}};
  int en = 0, rd = 0, tm = 0;
  int es = 0, rs = 0, hs = 0;
  uint64_t time = 0;
  int32_t value = 25000;
};
static int32_t now(void *p, uint64_t *out) {
  auto &s = *static_cast<State *>(p);
  ++s.tm;
  *out = s.time;
  return s.hs;
}
static int32_t en(void *p, uim_s1_capability_t *out, uint32_t cap,
                  uint32_t *n) {
  auto &s = *static_cast<State *>(p);
  ++s.en;
  CHECK(cap == 4);
  for (uint32_t i = 0; i < s.count && i < 4; ++i)
    out[i] = s.caps[i];
  *n = s.count;
  return s.es;
}
static int32_t rd(void *p, uint64_t id, uint64_t time, int32_t *out) {
  auto &s = *static_cast<State *>(p);
  ++s.rd;
  CHECK(id != 0);
  CHECK(time == s.time);
  *out = s.value;
  return s.rs;
}
struct Device {
  State s;
  void *mem;
  uim_s1_device_t *d = nullptr;
  Device(uint64_t id = 1) {
    mem = std::malloc(uim_s1_storage_size());
    CHECK(mem);
    uim_s1_hal_t h{1, &s, now};
    uim_s1_provider_t p{1, &s, en, rd};
    CHECK(uim_s1_init(mem, uim_s1_storage_size(), id, &h, &p, &d) == 0);
  }
  ~Device() {
    if (d)
      uim_s1_deinit(d);
    std::free(mem);
  }
};
static uim_s1_manifest_t manifest(Device &x) {
  uim_s1_manifest_t m{};
  CHECK(uim_s1_manifest(x.d, &m) == 0);
  return m;
}
static void discovery() {
  for (int kind = 0; kind < 4; ++kind) {
    Device x;
    if (kind == 0) {
      x.s.count = 2;
      x.s.caps[1] = x.s.caps[0];
    }
    if (kind == 1)
      x.s.caps[0].capability_id = 0;
    if (kind == 2)
      x.s.caps[0].type = 9;
    if (kind == 3)
      x.s.count = 5;
    CHECK(uim_s1_discover(x.d) == (kind == 2   ? S1_EUNSUPPORTED
                                   : kind == 3 ? S1_EBUFFER
                                               : S1_EPROVIDER));
    CHECK(manifest(x).revision == 0);
    x.s.count = 1;
    x.s.caps[0] = {11, 1};
    CHECK(uim_s1_discover(x.d) == 0);
    int n = x.s.en;
    CHECK(uim_s1_discover(x.d) == S1_ESTATE);
    CHECK(n == x.s.en);
  }
  for (uint32_t count : {0u, 1u, 4u}) {
    Device x;
    x.s.count = count;
    CHECK(uim_s1_discover(x.d) == 0);
    auto m = manifest(x);
    CHECK(m.revision == 1 && m.capability_count == count);
    if (count == 4) {
      const uint64_t expected[] = {2, 3, 4, 11};
      for (unsigned i = 0; i < 4; ++i)
        CHECK(m.capabilities[i].capability_id == expected[i] &&
              m.capabilities[i].type == 1);
    }
    if (count == 1)
      CHECK(m.capabilities[0].capability_id == 11 &&
            m.capabilities[0].type == 1);
    for (uint32_t i = 1; i < count; ++i)
      CHECK(m.capabilities[i - 1].capability_id <
            m.capabilities[i].capability_id);
    for (uint32_t i = count; i < 4; ++i)
      CHECK(m.capabilities[i].capability_id == 0 &&
            m.capabilities[i].type == 0);
    m.capabilities[0].capability_id = 999;
    CHECK(manifest(x).capabilities[0].capability_id != 999);
  }
  Device x;
  x.s.es = 3;
  CHECK(uim_s1_discover(x.d) == S1_EPROVIDER);
  CHECK(manifest(x).revision == 0);
  x.s.es = 0;
  CHECK(uim_s1_discover(x.d) == 0);
}
static void sample() {
  Device x;
  uim_s1_sample_t out{77, 88, 99, -33};
  CHECK(uim_s1_sample(x.d, 11, &out) == S1_ESTATE);
  CHECK(out.device_id == 77);
  CHECK(uim_s1_sample(x.d, 0, &out) == S1_EINVAL);
  CHECK(uim_s1_sample(x.d, 11, nullptr) == S1_EINVAL);
  CHECK(x.s.tm == 0 && x.s.rd == 0);
  CHECK(uim_s1_discover(x.d) == 0);
  CHECK(uim_s1_sample(x.d, 99, &out) == S1_ENOENT);
  CHECK(x.s.tm == 0);
  x.s.time = 100;
  CHECK(uim_s1_sample(x.d, 11, &out) == 0);
  CHECK(out.device_id == 1 && out.time_ns == 100 &&
        out.temperature_mdegc == 25000);
  x.s.hs = 1;
  CHECK(uim_s1_sample(x.d, 11, &out) == S1_ECLOCK);
  x.s.hs = 0;
  x.s.time = 99;
  CHECK(uim_s1_sample(x.d, 11, &out) == S1_ECLOCK);
  CHECK(x.s.rd == 1);
  x.s.time = 100;
  CHECK(uim_s1_sample(x.d, 11, &out) == 0);
  x.s.time = 200;
  x.s.rs = 1;
  auto old = out;
  CHECK(uim_s1_sample(x.d, 11, &out) == S1_EPROVIDER);
  CHECK(out.time_ns == old.time_ns &&
        out.temperature_mdegc == old.temperature_mdegc);
  x.s.rs = 0;
  x.s.time = 199;
  CHECK(uim_s1_sample(x.d, 11, &out) == S1_ECLOCK);
  x.s.time = 200;
  CHECK(uim_s1_sample(x.d, 11, &out) == 0);
}
static void lifecycle() {
  Device a(1), b(2);
  b.s.value = -5000;
  CHECK(uim_s1_discover(a.d) == 0 && uim_s1_discover(b.d) == 0);
  uim_s1_sample_t o{};
  CHECK(uim_s1_sample(b.d, 11, &o) == 0 && o.device_id == 2 &&
        o.temperature_mdegc == -5000);
  a.s.time = 500;
  CHECK(uim_s1_sample(a.d, 11, &o) == 0);
  uim_s1_deinit(a.d);
  a.d = nullptr;
  CHECK(uim_s1_sample(b.d, 11, &o) == 0);
  uim_s1_hal_t h{1, &a.s, now};
  uim_s1_provider_t p{1, &a.s, en, rd};
  CHECK(uim_s1_init(a.mem, uim_s1_storage_size(), 1, &h, &p, &a.d) == 0);
  CHECK(manifest(a).revision == 0);
  a.s.time = 0;
  CHECK(uim_s1_discover(a.d) == 0 && uim_s1_sample(a.d, 11, &o) == 0);
  void *mem = std::malloc(uim_s1_storage_size() + uim_s1_storage_alignment());
  uim_s1_device_t *d = reinterpret_cast<uim_s1_device_t *>(1);
  CHECK(uim_s1_init(mem, 0, 1, &h, &p, &d) == S1_EBUFFER && d == nullptr);
  h.abi_version = 2;
  CHECK(uim_s1_init(mem, uim_s1_storage_size(), 1, &h, &p, &d) ==
            S1_EUNSUPPORTED &&
        d == nullptr);
  h.abi_version = 1;
  h.now_ns = nullptr;
  CHECK(uim_s1_init(mem, uim_s1_storage_size(), 1, &h, &p, &d) == S1_EINVAL &&
        d == nullptr);
  h.now_ns = now;
  if (uim_s1_storage_alignment() > 1)
    CHECK(uim_s1_init(static_cast<char *>(mem) + 1, uim_s1_storage_size(), 1,
                      &h, &p, &d) == S1_EINVAL &&
          d == nullptr);
  CHECK(uim_s1_init(mem, uim_s1_storage_size(), 0, &h, &p, &d) == S1_EINVAL &&
        d == nullptr);
  CHECK(uim_s1_init(mem, uim_s1_storage_size(), 1, nullptr, &p, &d) ==
            S1_EINVAL &&
        d == nullptr);
  CHECK(uim_s1_manifest(nullptr, nullptr) == S1_EINVAL);
  CHECK(uim_s1_discover(nullptr) == S1_EINVAL);
  std::free(mem);
}
static void sim_clock() {
  using namespace uim_s1;
  Runtime r({{0, 25000}, {10, -5000}});
  auto h = r.hal();
  auto p = r.provider();
  uint64_t t = 999;
  CHECK(h.now_ns(h.user, &t) == 0 && t == 0);
  r.set_time(10);
  int32_t v = 0;
  CHECK(p.read_temperature(p.user, 11, 10, &v) == 0 && v == -5000);
}
static void sim_order() {
  using namespace uim_s1;
  Runtime r({{0, 25000}, {10, -5000}});
  std::vector<Event> got;
  r.run(
      {{10, 2}, {0, 0}, {10, 1}},
      [](void *u, const Event &e) {
        static_cast<std::vector<Event> *>(u)->push_back(e);
      },
      &got);
  CHECK(got.size() == 3 && got[0].input_index == 0 && got[1].input_index == 1 &&
        got[2].input_index == 2);
}
int main(int argc, char **argv) {
  CHECK(argc == 2);
  std::string s = argv[1];
  if (s == "discovery")
    discovery();
  else if (s == "sample")
    sample();
  else if (s == "lifecycle")
    lifecycle();
  else if (s == "sim_clock")
    sim_clock();
  else if (s == "sim_order")
    sim_order();
  else
    return 2;
  return 0;
}
