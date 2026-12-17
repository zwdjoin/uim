#include "runtime_session.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>

namespace {
using namespace uim::platforms::simulation;

void drain_samples(SimulationRuntimeSession &session, std::size_t devices) {
  TemperatureSample sample{};
  for (std::size_t i = 0U; i < devices; ++i)
    while (session.take_sample(i, &sample)) {}
}

void test_authenticated_query_and_restricted_invoke() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 3U;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.remote_capability_enabled = true;
  config.network_latency_ns = 1U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 1000U;
  config.remote_capability_grants.emplace_back(0U, 1U);
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);

  std::uint64_t query_id = 0U;
  assert(session.remote_capability_query(0U, 1U, 0U, &query_id) == UIM_OK);
  assert(query_id != 0U);
  assert(session.run_until(14U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t query{};
  assert(session.remote_capability_response_next(0U, &query) == UIM_OK);
  assert(query.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1);
  assert(query.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK);
  assert(query.capability_count == 1U && query.next_cursor == 1U);
  assert(query.capabilities[0].capability_kind ==
         UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1);
  assert(query.capabilities[0].operation_kind_count == 1U);
  assert(query.capabilities[0].operation_kinds[0] ==
         UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1);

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

  std::uint64_t rejected_id = 0U;
  uim_remote_capability_reference_v1_t forged = reference;
  ++forged.remote_token;
  assert(session.remote_capability_invoke(0U, &forged,
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
      &rejected_id) == UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE);
  assert(session.remote_capability_invoke(0U, &reference, UINT32_C(99),
      &rejected_id) == UIM_CORE_REMOTE_CAPABILITY_ERR_UNSUPPORTED);

  std::uint64_t invoke_id = 0U;
  assert(session.remote_capability_invoke(0U, &reference,
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
      &invoke_id) == UIM_OK);
  assert(invoke_id != 0U && invoke_id != query_id);
  assert(session.remote_capability_retry(0U, invoke_id) == UIM_OK);
  assert(session.run_until(120U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t invoke{};
  assert(session.remote_capability_response_next(0U, &invoke) == UIM_OK);
  assert(invoke.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1);
  assert(invoke.request_id == invoke_id);
  assert(invoke.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK);
  assert(invoke.operation_kind ==
         UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1);
  assert(invoke.result_size == 4U);
  RuntimeHostMetrics target_metrics{};
  assert(session.device_metrics(1U, &target_metrics));
  assert(target_metrics.provider_requests == 2U);

  std::uint64_t denied_id = 0U;
  assert(session.remote_capability_query(2U, 1U, 0U, &denied_id) == UIM_OK);
  assert(session.run_until(122U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t denied{};
  assert(session.remote_capability_response_next(2U, &denied) == UIM_OK);
  assert(denied.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1);
  assert(denied.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_ACCESS_DENIED);
  assert(denied.capability_count == 0U);

  drain_samples(session, config.device_count);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.remote_capability_query(0U, 1U, 0U, &rejected_id) ==
         UIM_ERR_INVALID_STATE);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == config.device_count);
}

void test_default_deny_and_invalid_grants() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.remote_capability_enabled = true;
  config.remote_capability_grants.emplace_back(1U, 1U);
  assert(session.open(config) == RuntimeSessionStatus::InvalidArgument);
  config.remote_capability_grants.clear();
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);
  std::uint64_t request_id = 0U;
  assert(session.remote_capability_query(0U, 1U, 0U, &request_id) == UIM_OK);
  assert(session.run_until(14U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t response{};
  assert(session.remote_capability_response_next(0U, &response) == UIM_OK);
  assert(response.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_ACCESS_DENIED);
  drain_samples(session, config.device_count);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_timeout_and_stop_drain() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.remote_capability_enabled = true;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 100U;
  config.remote_capability_timeout_ns = 5U;
  config.remote_capability_grants.emplace_back(0U, 1U);
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);
  assert(session.set_link(0U, 1U, false));
  std::uint64_t query_id = 0U;
  assert(session.remote_capability_query(0U, 1U, 0U, &query_id) == UIM_OK);
  assert(session.run_until(18U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t response{};
  assert(session.remote_capability_response_next(0U, &response) == UIM_OK);
  assert(response.request_id == query_id);
  assert(response.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1);
  assert(response.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_TIMEOUT);
  assert(session.set_link(0U, 1U, true));
  drain_samples(session, config.device_count);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_remote_payload_minimum() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.remote_capability_enabled = true;
  config.message_max_payload_bytes =
      UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V1 - 1U;
  assert(session.open(config) == RuntimeSessionStatus::InvalidArgument);
  config.message_max_payload_bytes =
      UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V1;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);
  drain_samples(session, config.device_count);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}
} // namespace

int main() {
  test_authenticated_query_and_restricted_invoke();
  test_default_deny_and_invalid_grants();
  test_timeout_and_stop_drain();
  test_remote_payload_minimum();
  return 0;
}
