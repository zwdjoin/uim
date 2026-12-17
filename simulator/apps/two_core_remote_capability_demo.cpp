#include "runtime_session.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

int main() {
  using namespace uim::platforms::simulation;
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.remote_capability_enabled = true;
  config.network_latency_ns = 1U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 1000U;
  config.remote_capability_grants.emplace_back(0U, 1U);
  const auto opened = session.open(config);
  const auto discovered = opened == RuntimeSessionStatus::Ok
      ? session.run_until(12U) : opened;
  if (opened != RuntimeSessionStatus::Ok ||
      discovered != RuntimeSessionStatus::Ok) {
    std::fprintf(stderr, "demo discovery failure open=%d run=%d\n",
                 static_cast<int>(opened), static_cast<int>(discovered));
    (void)session.close();
    return 1;
  }

  std::uint64_t query_id = 0U;
  const auto query_status = session.remote_capability_query(0U, 1U, 0U,
                                                             &query_id);
  const auto query_run = query_status == UIM_OK
      ? session.run_until(14U) : RuntimeSessionStatus::HostError;
  if (query_status != UIM_OK || query_run != RuntimeSessionStatus::Ok) {
    std::fprintf(stderr, "demo query failure status=%d run=%d\n",
                 query_status, static_cast<int>(query_run));
    (void)session.close();
    return 2;
  }
  uim_core_remote_capability_response_v1_t query{};
  if (session.remote_capability_response_next(0U, &query) != UIM_OK ||
      query.status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK ||
      query.response_kind != UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1 ||
      query.capability_count != 1U) {
    std::fprintf(stderr, "demo invalid query response status=%u count=%u\n",
                 query.status, query.capability_count);
    (void)session.close();
    return 3;
  }

  uim_remote_capability_reference_v1_t reference{};
  reference.struct_size = sizeof(reference);
  reference.abi_version = UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
  std::memcpy(reference.device_id, query.source_device_id,
              sizeof(reference.device_id));
  reference.session_generation = query.source_session_generation;
  reference.remote_token = query.capabilities[0].remote_token;
  reference.capability_kind = query.capabilities[0].capability_kind;
  reference.operation_kind_count = query.capabilities[0].operation_kind_count;
  std::memcpy(reference.operation_kinds, query.capabilities[0].operation_kinds,
              sizeof(reference.operation_kinds));
  std::uint64_t invoke_id = 0U;
  if (session.remote_capability_invoke(0U, &reference,
          UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
          &invoke_id) != UIM_OK ||
      session.remote_capability_retry(0U, invoke_id) != UIM_OK ||
      session.run_until(122U) != RuntimeSessionStatus::Ok) {
    std::fprintf(stderr, "demo invoke stage failure\n");
    (void)session.close();
    return 4;
  }

  uim_core_remote_capability_response_v1_t invoke{};
  if (session.remote_capability_response_next(0U, &invoke) != UIM_OK ||
      invoke.response_kind != UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 ||
      invoke.status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK ||
      invoke.request_id != invoke_id || invoke.result_size != 4U) {
    std::fprintf(stderr, "demo invalid invoke response status=%u kind=%u size=%u\n",
                 invoke.status, invoke.response_kind, invoke.result_size);
    (void)session.close();
    return 5;
  }

  RuntimeHostMetrics provider_metrics{};
  if (!session.device_metrics(1U, &provider_metrics) ||
      provider_metrics.provider_requests < 1U) {
    std::fprintf(stderr, "demo no provider request\n");
    (void)session.close();
    return 6;
  }
  TemperatureSample sample{};
  while (session.take_sample(0U, &sample)) {}
  while (session.take_sample(1U, &sample)) {}
  const auto stats = session.stats();
  const auto stopped = session.request_stop();
  const auto closed = stopped == RuntimeSessionStatus::Ok
      ? session.close() : RuntimeSessionStatus::Busy;
  if (stopped != RuntimeSessionStatus::Ok || closed != RuntimeSessionStatus::Ok) {
    std::fprintf(stderr, "demo close failure stop=%d close=%d\n",
                 static_cast<int>(stopped), static_cast<int>(closed));
    return 7;
  }
  std::printf("{\"cores\":2,\"query\":true,\"remote_read_milli_c\":%d,"
              "\"provider_requests\":%llu,\"events_dispatched\":%llu,"
              "\"closed\":true}\n",
              static_cast<std::int32_t>(
                  static_cast<std::uint32_t>(invoke.result[0]) |
                  (static_cast<std::uint32_t>(invoke.result[1]) << 8U) |
                  (static_cast<std::uint32_t>(invoke.result[2]) << 16U) |
                  (static_cast<std::uint32_t>(invoke.result[3]) << 24U)),
              static_cast<unsigned long long>(provider_metrics.provider_requests),
              static_cast<unsigned long long>(stats.events_dispatched));
  return 0;
}
