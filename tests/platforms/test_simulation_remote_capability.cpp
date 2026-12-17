#include "runtime_session.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

namespace {
using namespace uim::platforms::simulation;

void drain_samples(SimulationRuntimeSession &session, std::size_t devices) {
  TemperatureSample sample{};
  for (std::size_t i = 0U; i < devices; ++i)
    while (session.take_sample(i, &sample)) {}
}

void write_u32_be(std::uint8_t *out, std::uint32_t value) {
  out[0] = static_cast<std::uint8_t>(value >> 24U);
  out[1] = static_cast<std::uint8_t>(value >> 16U);
  out[2] = static_cast<std::uint8_t>(value >> 8U);
  out[3] = static_cast<std::uint8_t>(value);
}

void write_u64_be(std::uint8_t *out, std::uint64_t value) {
  for (std::size_t i = 0U; i < 8U; ++i)
    out[i] = static_cast<std::uint8_t>(value >> (56U - 8U * i));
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
  std::array<std::uint8_t, 48U> stale_direct_reply{};
  write_u32_be(stale_direct_reply.data(), 2U);
  write_u64_be(stale_direct_reply.data() + 4U, invoke_id);
  write_u64_be(stale_direct_reply.data() + 12U,
      config.network_session_generation);
  write_u32_be(stale_direct_reply.data() + 20U,
      UIM_CORE_REMOTE_CAPABILITY_STATUS_FAILED);
  write_u32_be(stale_direct_reply.data() + 24U,
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1);
  write_u32_be(stale_direct_reply.data() + 28U, UINT32_C(0xdeadbeef));
  write_u64_be(stale_direct_reply.data() + 40U,
      config.network_session_generation + 1U);
  assert(session.send_message(1U, 0U,
      UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_RESULT_V2,
      stale_direct_reply.data(), stale_direct_reply.size()) ==
      RuntimeSessionStatus::Ok);
  assert(session.run_until(120U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t invoke{};
  assert(session.remote_capability_response_next(0U, &invoke) == UIM_OK);
  assert(invoke.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1);
  assert(invoke.request_id == invoke_id);
  assert(invoke.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK);
  assert(invoke.operation_kind ==
         UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1);
  assert(invoke.result_size == 4U);
  assert(invoke.result_code != UINT32_C(0xdeadbeef));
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
  config.identity_hello_interval_ns = 1000U;
  config.identity_neighbor_lease_ns = 5000U;
  config.remote_capability_timeout_ns = 150U;
  config.remote_capability_grants.emplace_back(0U, 1U);
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);
  assert(session.set_link(0U, 1U, false));
  std::uint64_t query_id = 0U;
  assert(session.remote_capability_query(0U, 1U, 0U, &query_id) == UIM_OK);
  assert(session.run_until(170U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t response{};
  assert(session.remote_capability_response_next(0U, &response) == UIM_OK);
  assert(response.request_id == query_id);
  assert(response.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1);
  assert(response.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_TIMEOUT);
  assert(session.set_link(0U, 1U, true));
  assert(session.run_until(182U) == RuntimeSessionStatus::Ok);
  std::uint64_t recovered_query_id = 0U;
  assert(session.remote_capability_query(0U, 1U, 0U,
      &recovered_query_id) == UIM_OK);
  assert(session.run_until(185U) == RuntimeSessionStatus::Ok);
  assert(session.remote_capability_response_next(0U, &response) == UIM_OK);
  assert(response.request_id == recovered_query_id &&
         response.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
         response.capability_count == 1U);
  uim_remote_capability_reference_v1_t reference{};
  reference.struct_size = sizeof(reference);
  reference.abi_version = UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
  std::memcpy(reference.device_id, response.source_device_id,
              sizeof(reference.device_id));
  reference.session_generation = response.source_session_generation;
  reference.remote_token = response.capabilities[0].remote_token;
  reference.capability_kind = response.capabilities[0].capability_kind;
  reference.operation_kind_count = response.capabilities[0].operation_kind_count;
  std::memcpy(reference.operation_kinds,
              response.capabilities[0].operation_kinds,
              sizeof(reference.operation_kinds));
  std::uint64_t recovered_invoke_id = 0U;
  assert(session.remote_capability_invoke(0U, &reference,
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
      &recovered_invoke_id) == UIM_OK);
  assert(session.run_until(220U) == RuntimeSessionStatus::Ok);
  assert(session.remote_capability_response_next(0U, &response) == UIM_OK);
  assert(response.request_id == recovered_invoke_id &&
         response.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 &&
         response.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK);
  assert(session.run_until(310U) == RuntimeSessionStatus::Ok);
  drain_samples(session, config.device_count);
  RuntimeSessionStatus stop = session.request_stop();
  for (std::uint32_t attempt = 0U;
       stop == RuntimeSessionStatus::Busy && attempt < 20U; ++attempt) {
    assert(session.run_until(session.now_ns() + 1U) == RuntimeSessionStatus::Ok);
    stop = session.request_stop();
  }
  assert(stop == RuntimeSessionStatus::Ok);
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
      UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V2 - 1U;
  assert(session.open(config) == RuntimeSessionStatus::InvalidArgument);
  config.message_max_payload_bytes =
      UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V2;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);
  drain_samples(session, config.device_count);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_task_autonomous_remote_assignment() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.remote_capability_enabled = true;
  config.resource_management_enabled = true;
  config.task_management_enabled = true;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 1000U;
  config.remote_capability_timeout_ns = 1000U;
  config.resource_request_timeout_ns = 1000U;
  config.resource_cache_ttl_ns = 500U;
  config.remote_capability_grants.emplace_back(0U, 1U);
  config.resource_query_grants.emplace_back(0U, 1U);
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);

  std::uint64_t query_id = 0U, resource_id = 0U;
  assert(session.remote_capability_query(0U, 1U, 0U, &query_id) == UIM_OK);
  assert(session.resource_query(0U, 1U, &resource_id) == UIM_OK);
  assert(session.run_until(16U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t query{};
  assert(session.remote_capability_response_next(0U, &query) == UIM_OK);
  assert(query.request_id == query_id && query.status ==
      UIM_CORE_REMOTE_CAPABILITY_STATUS_OK);
  uim_core_resource_response_v1_t resource{};
  assert(session.resource_response_next(0U, &resource) == UIM_OK);
  assert(resource.request_id == resource_id && resource.status ==
      UIM_CORE_RESOURCE_STATUS_OK);

  uim_task_descriptor_v1_t descriptor{};
  descriptor.struct_size = sizeof(descriptor);
  descriptor.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  descriptor.task_kind = 1U;
  descriptor.required_capability_kind =
      UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1;
  descriptor.operation_kind =
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1;
  descriptor.flags = UIM_CORE_TASK_FLAG_DEADLINE_VALID;
  descriptor.deadline.struct_size = sizeof(descriptor.deadline);
  descriptor.deadline.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  descriptor.deadline.time_domain_id = config.time_domain_id;
  descriptor.deadline.epoch_id = config.epoch_id;
  descriptor.deadline.nanoseconds = 560U;
  uim_task_id_v1_t task_id{};
  assert(session.task_submit(0U, &descriptor, &task_id) == UIM_OK);
  uim_task_assignment_v1_t assignment{};
  assignment.struct_size = sizeof(assignment);
  assignment.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  assert(session.run_until(520U) == RuntimeSessionStatus::Ok);
  assert(session.task_assign_remote(0U, &task_id, &assignment) ==
      UIM_CORE_TASK_ERR_NO_ELIGIBLE_PEER);
  uim_task_view_v1_t task{};
  task.struct_size = sizeof(task);
  task.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  assert(session.task_query(0U, &task_id, &task) == UIM_OK);
  assert(task.state == UIM_CORE_TASK_STATE_QUEUED);
  assert(session.resource_query(0U, 1U, &resource_id) == UIM_OK);
  assert(session.run_until(524U) == RuntimeSessionStatus::Ok);
  resource = {};
  assert(session.resource_response_next(0U, &resource) == UIM_OK);
  assert(resource.request_id == resource_id && resource.status ==
      UIM_CORE_RESOURCE_STATUS_OK);
  assert(session.task_assign_remote(0U, &task_id, &assignment) == UIM_OK);
  assert(assignment.state == UIM_CORE_TASK_STATE_SUBMITTED);
  assert(assignment.remote_request_id != 0U);
  assert(std::memcmp(assignment.device_id, query.source_device_id,
                     sizeof(assignment.device_id)) == 0);
  assert(session.task_cancel(0U, &task_id) == UIM_ERR_BUSY);

  /* The remote RPC cannot be cancelled locally: no remote cancel handshake
     exists, so cancellation must preserve the request and assignment. */
  task = {};
  task.struct_size = sizeof(task);
  task.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  assert(session.task_query(0U, &task_id, &task) == UIM_OK);
  assert(task.state == UIM_CORE_TASK_STATE_SUBMITTED);
  assert(session.run_until(570U) == RuntimeSessionStatus::Ok);
  task = {};
  task.struct_size = sizeof(task);
  task.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  assert(session.task_query(0U, &task_id, &task) == UIM_OK);
  assert(task.state == UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN);
  assert(session.task_release(0U, &task_id) == UIM_ERR_BUSY);

  assert(session.run_until(650U) == RuntimeSessionStatus::Ok);
  /* Task-owned completion is synchronized during Runtime Poll; callers need
     not drain the generic remote-response ring to advance task state. */
  task = {};
  task.struct_size = sizeof(task);
  task.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  assert(session.task_query(0U, &task_id, &task) == UIM_OK);
  assert(task.state == UIM_CORE_TASK_STATE_SUCCEEDED);
  std::array<std::uint8_t, 4U> result{};
  std::uint64_t required = 0U;
  assert(session.task_result_consume(0U, &task_id, result.data(),
      result.size(), &required) == UIM_OK);
  assert(required == result.size());
  assert(session.task_assignment_query(0U, &task_id, &assignment) == UIM_OK);
  assert(assignment.state == UIM_CORE_TASK_STATE_SUCCEEDED);
  assert(session.task_release(0U, &task_id) == UIM_OK);
  drain_samples(session, config.device_count);
  RuntimeSessionStatus stop = session.request_stop();
  for (std::uint32_t attempt = 0U;
       stop == RuntimeSessionStatus::Busy && attempt < 20U; ++attempt) {
    assert(session.run_until(session.now_ns() + 1U) == RuntimeSessionStatus::Ok);
    drain_samples(session, config.device_count);
    stop = session.request_stop();
  }
  assert(stop == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 2U);
}

void test_multihop_capability_query_and_invoke() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 3U;
  config.topology = RuntimeTopologyKind::Chain;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.remote_capability_enabled = true;
  config.resource_management_enabled = true;
  config.task_management_enabled = true;
  config.network_latency_ns = 1U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 100U;
  config.remote_capability_grants.emplace_back(0U, 2U);
  config.resource_query_grants.emplace_back(0U, 2U);
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(20U) == RuntimeSessionStatus::Ok);

  std::uint64_t local_count = 0U;
  assert(session.capability_count(2U, &local_count) == UIM_OK &&
         local_count == 1U);
  uim_capability_id_v1_t local_id{};
  uim_capability_view_v1_t local_capability{};
  local_capability.struct_size = sizeof(local_capability);
  local_capability.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
  assert(session.capability_at(2U, 0U, &local_id, &local_capability) == UIM_OK);
  assert(local_id.opaque[0] != 0U && local_id.opaque[1] != 0U &&
         local_capability.capability_kind ==
             UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1);

  std::uint64_t query_id = 0U;
  assert(session.remote_capability_query(0U, 2U, 0U, &query_id) == UIM_OK);
  std::uint64_t resource_id = 0U;
  assert(session.resource_query(0U, 2U, &resource_id) == UIM_OK);
  assert(session.run_until(120U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t query{};
  assert(session.remote_capability_response_next(0U, &query) == UIM_OK);
  assert(query.request_id == query_id &&
         query.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1 &&
         query.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
         query.capability_count == 1U);
  uim_core_resource_response_v1_t resource{};
  assert(session.resource_response_next(0U, &resource) == UIM_OK);
  assert(resource.request_id == resource_id && resource.status ==
      UIM_CORE_RESOURCE_STATUS_OK);

  std::uint64_t cache_count = 0U;
  assert(session.remote_capability_cache_count(0U, &cache_count) == UIM_OK &&
         cache_count == 1U);
  uim_core_remote_capability_cache_entry_v1_t cached{};
  cached.struct_size = sizeof(cached);
  cached.abi_version = UIM_CORE_REMOTE_CAPABILITY_CACHE_ABI_VERSION_1;
  assert(session.remote_capability_cache_at(0U, 0U, &cached) == UIM_OK);
  assert(cached.availability ==
             UIM_CORE_REMOTE_CAPABILITY_AVAILABILITY_LAST_CONFIRMED_V1 &&
         cached.observed_at_ns <= session.now_ns() &&
         cached.expires_at_ns > session.now_ns() &&
         cached.reference.session_generation ==
             query.source_session_generation &&
         cached.reference.remote_token == query.capabilities[0].remote_token);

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
  assert(session.remote_capability_invoke(0U, &reference,
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
      &invoke_id) == UIM_OK);
  /* This is correctly authenticated as the provider, but carries the prior
     requester-session generation. It must not complete the live request. */
  std::array<std::uint8_t, 48U> stale_reply{};
  write_u32_be(stale_reply.data(), 2U);
  write_u64_be(stale_reply.data() + 4U, invoke_id);
  write_u64_be(stale_reply.data() + 12U, config.network_session_generation);
  write_u32_be(stale_reply.data() + 20U,
      UIM_CORE_REMOTE_CAPABILITY_STATUS_FAILED);
  write_u32_be(stale_reply.data() + 24U,
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1);
  write_u32_be(stale_reply.data() + 28U, UINT32_C(0xdeadbeef));
  write_u32_be(stale_reply.data() + 32U, 0U);
  write_u64_be(stale_reply.data() + 40U,
      config.network_session_generation + 1U);
  assert(session.send_message(2U, 0U,
      UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_RESULT_V2,
      stale_reply.data(), stale_reply.size()) == RuntimeSessionStatus::Ok);
  assert(session.run_until(250U) == RuntimeSessionStatus::Ok);
  uim_core_remote_capability_response_v1_t invoke{};
  const auto invoke_response_status = session.remote_capability_response_next(0U, &invoke);
  assert(invoke_response_status == UIM_OK);
  assert(invoke.request_id == invoke_id &&
         invoke.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 &&
         invoke.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
         invoke.result_size == 4U &&
         invoke.result_code != UINT32_C(0xdeadbeef));

  /* Leave ordinary query responses in the generic response ring. A later
     task-owned Invoke completion is synchronized independently. */
  for (std::uint32_t i = 0U; i < 3U; ++i) {
    std::uint64_t query_request = 0U;
    assert(session.remote_capability_query(0U, 2U, 0U, &query_request) == UIM_OK);
    assert(session.run_until(session.now_ns() + 10U) == RuntimeSessionStatus::Ok);
  }

  uim_task_descriptor_v1_t task_descriptor{};
  task_descriptor.struct_size = sizeof(task_descriptor);
  task_descriptor.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  task_descriptor.task_kind = 1U;
  task_descriptor.required_capability_kind =
      UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1;
  task_descriptor.operation_kind =
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1;
  uim_task_id_v1_t task_id{};
  assert(session.task_submit(0U, &task_descriptor, &task_id) == UIM_OK);
  uim_task_assignment_v1_t assignment{};
  assignment.struct_size = sizeof(assignment);
  assignment.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  assert(session.task_assign_remote(0U, &task_id, &assignment) == UIM_OK);
  assert(std::memcmp(assignment.device_id, query.source_device_id,
                     sizeof(assignment.device_id)) == 0);
  assert(session.run_until(450U) == RuntimeSessionStatus::Ok);
  uim_task_view_v1_t task_view{};
  task_view.struct_size = sizeof(task_view);
  task_view.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  assert(session.task_query(0U, &task_id, &task_view) == UIM_OK);
  assert(task_view.state == UIM_CORE_TASK_STATE_SUCCEEDED);
  std::array<std::uint8_t, 4U> task_result{};
  std::uint64_t task_result_size = 0U;
  assert(session.task_result_consume(0U, &task_id, task_result.data(),
      task_result.size(), &task_result_size) == UIM_OK);
  assert(task_result_size == task_result.size());
  assert(session.task_release(0U, &task_id) == UIM_OK);
  for (std::uint32_t i = 0U; i < 3U; ++i) {
    uim_core_remote_capability_response_v1_t query_response{};
    assert(session.remote_capability_response_next(0U, &query_response) == UIM_OK);
    assert(query_response.response_kind ==
           UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1);
  }

  cached = {};
  cached.struct_size = sizeof(cached);
  cached.abi_version = UIM_CORE_REMOTE_CAPABILITY_CACHE_ABI_VERSION_1;
  assert(session.remote_capability_cache_at(0U, 0U, &cached) == UIM_OK);
  assert(cached.expires_at_ns < UINT64_MAX);
  assert(session.run_until(cached.expires_at_ns - 1U) ==
         RuntimeSessionStatus::Ok);
  assert(session.remote_capability_cache_count(0U, &cache_count) == UIM_OK &&
         cache_count == 1U);
  assert(session.run_until(cached.expires_at_ns) == RuntimeSessionStatus::Ok);
  assert(session.remote_capability_cache_count(0U, &cache_count) == UIM_OK &&
         cache_count == 0U);
  assert(session.remote_capability_cache_at(0U, 0U, &cached) ==
         UIM_CORE_REMOTE_CAPABILITY_ERR_NOT_FOUND);
  drain_samples(session, config.device_count);
  RuntimeSessionStatus stop = session.request_stop();
  for (std::uint32_t attempt = 0U;
       stop == RuntimeSessionStatus::Busy && attempt < 20U; ++attempt) {
    assert(session.run_until(session.now_ns() + 1U) == RuntimeSessionStatus::Ok);
    stop = session.request_stop();
  }
  assert(stop == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == config.device_count);
}

void test_concurrent_callers_providers_and_bounded_inflight() {
  constexpr std::size_t kCallers = 2U;
  constexpr std::size_t kCallerStride = 50U;
  constexpr std::size_t kProvidersPerCaller = 5U;
  constexpr std::size_t kAcceptedPerCaller = 4U;
  struct Call {
    std::size_t caller = 0U;
    std::uint64_t request_id = 0U;
    uim_remote_capability_reference_v1_t reference{};
  };

  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 100U;
  config.period_ns = 1000000U;
  config.sample_capacity_per_device = 8U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.remote_capability_enabled = true;
  config.identity_hello_interval_ns = 1000000U;
  config.identity_neighbor_lease_ns = 5000000U;
  config.remote_capability_timeout_ns = 2000000U;
  config.network_latency_ns = 1U;
  config.network_packet_capacity = 10100U;
  for (std::size_t caller_group = 0U; caller_group < kCallers;
       ++caller_group) {
    const std::size_t caller = caller_group * kCallerStride;
    for (std::size_t n = 1U; n <= kProvidersPerCaller; ++n)
      config.remote_capability_grants.emplace_back(caller, caller + n);
  }
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(2U) == RuntimeSessionStatus::Ok);

  std::array<Call, kCallers * kProvidersPerCaller> calls{};
  for (std::size_t caller_group = 0U; caller_group < kCallers;
       ++caller_group) {
    const std::size_t caller = caller_group * kCallerStride;
    for (std::size_t n = 0U; n < kProvidersPerCaller; ++n) {
      Call &call = calls[caller_group * kProvidersPerCaller + n];
      call.caller = caller;
      const std::size_t provider = caller + n + 1U;
      std::uint64_t query_id = 0U;
      assert(session.remote_capability_query(caller, provider, 0U,
                                             &query_id) == UIM_OK);
      assert(session.run_until(session.now_ns() + 5U) ==
             RuntimeSessionStatus::Ok);
      uim_core_remote_capability_response_v1_t query{};
      assert(session.remote_capability_response_next(caller, &query) == UIM_OK);
      assert(query.request_id == query_id &&
             query.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1 &&
             query.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
             query.capability_count == 1U);
      call.reference.struct_size = sizeof(call.reference);
      call.reference.abi_version = UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
      std::memcpy(call.reference.device_id, query.source_device_id,
                  sizeof(call.reference.device_id));
      call.reference.session_generation = query.source_session_generation;
      call.reference.remote_token = query.capabilities[0].remote_token;
      call.reference.capability_kind = query.capabilities[0].capability_kind;
      call.reference.operation_kind_count =
          query.capabilities[0].operation_kind_count;
      std::memcpy(call.reference.operation_kinds,
                  query.capabilities[0].operation_kinds,
                  sizeof(call.reference.operation_kinds));
    }
  }

  /* RuntimeHost configures each Core remote manager for max_in_flight=4 and
     response_capacity=8. Each real caller starts four operations to distinct
     providers before time advances; the fifth is bounded queue-full. */
  for (std::size_t caller_group = 0U; caller_group < kCallers;
       ++caller_group) {
    for (std::size_t n = 0U; n < kAcceptedPerCaller; ++n) {
      Call &call = calls[caller_group * kProvidersPerCaller + n];
      assert(session.remote_capability_invoke(call.caller, &call.reference,
          UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
          &call.request_id) == UIM_OK);
      assert(call.request_id != 0U);
    }
    Call &bounded = calls[caller_group * kProvidersPerCaller +
                          kAcceptedPerCaller];
    assert(session.remote_capability_invoke(bounded.caller,
        &bounded.reference, UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
        &bounded.request_id) == UIM_CORE_RUNTIME_ERR_QUEUE_FULL);
  }

  assert(session.run_until(session.now_ns() + 1000000U) ==
         RuntimeSessionStatus::Ok);
  for (std::size_t caller_group = 0U; caller_group < kCallers;
       ++caller_group) {
    const std::size_t caller = caller_group * kCallerStride;
    std::array<unsigned char, kAcceptedPerCaller> completed{};
    for (std::size_t n = 0U; n < kAcceptedPerCaller; ++n) {
      uim_core_remote_capability_response_v1_t response{};
      assert(session.remote_capability_response_next(caller, &response) ==
             UIM_OK);
      assert(response.response_kind ==
                 UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 &&
             response.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
             response.result_size == UIM_CORE_REMOTE_CAPABILITY_RESULT_BYTES_V1);
      bool matched = false;
      for (std::size_t call_index = 0U; call_index < kAcceptedPerCaller;
           ++call_index) {
        const Call &call = calls[caller_group * kProvidersPerCaller + call_index];
        if (call.request_id != response.request_id) continue;
        assert(completed[call_index] == 0U);
        completed[call_index] = 1U;
        matched = true;
        break;
      }
      assert(matched);
    }
    for (const unsigned char is_completed : completed) assert(is_completed == 1U);
    Call &released = calls[caller_group * kProvidersPerCaller +
                           kAcceptedPerCaller];
    assert(session.remote_capability_invoke(released.caller,
        &released.reference, UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
        &released.request_id) == UIM_OK);
  }

  assert(session.run_until(session.now_ns() + 1000000U) ==
         RuntimeSessionStatus::Ok);
  for (std::size_t caller_group = 0U; caller_group < kCallers;
       ++caller_group) {
    const std::size_t caller = caller_group * kCallerStride;
    const Call &released = calls[caller_group * kProvidersPerCaller +
                                 kAcceptedPerCaller];
    uim_core_remote_capability_response_v1_t response{};
    assert(session.remote_capability_response_next(caller, &response) == UIM_OK);
    assert(response.request_id == released.request_id &&
           response.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK);
  }

  const RuntimeSessionStats before_close = session.stats();
  assert(before_close.provider_requests == before_close.provider_responses);
  assert(before_close.internal_completions_consumed ==
         kCallers * kProvidersPerCaller);
  assert(before_close.external_completions_consumed +
         before_close.internal_completions_consumed ==
         before_close.provider_responses);
  drain_samples(session, config.device_count);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  const RuntimeSessionStats closed = session.stats();
  assert(closed.cores_closed == config.device_count);
  assert(closed.network.frames_pending == 0U);
  assert(closed.internal_completions_consumed ==
         kCallers * kProvidersPerCaller);
  std::cout << "{\"type\":\"concurrent_remote_capability\","
            << "\"cores_created\":" << closed.cores_created
            << ",\"cores_closed\":" << closed.cores_closed
            << ",\"callers\":" << kCallers
            << ",\"distinct_providers\":"
            << kCallers * kProvidersPerCaller
            << ",\"accepted_initial_in_flight\":"
            << kCallers * kAcceptedPerCaller
            << ",\"queue_full_rejections\":" << kCallers
            << ",\"accepted_after_response_consumption\":" << kCallers
            << ",\"provider_requests\":" << closed.provider_requests
            << ",\"provider_responses\":" << closed.provider_responses
            << ",\"internal_completions_consumed\":"
            << closed.internal_completions_consumed
            << ",\"external_completions_consumed\":"
            << closed.external_completions_consumed
            << ",\"frames_dropped\":" << closed.network.frames_dropped
            << ",\"frames_pending_after_close\":"
            << closed.network.frames_pending << ",\"close\":\"ok\"}\n";
}
} // namespace

int main() {
  test_authenticated_query_and_restricted_invoke();
  test_default_deny_and_invalid_grants();
  test_timeout_and_stop_drain();
  test_remote_payload_minimum();
  test_task_autonomous_remote_assignment();
  test_multihop_capability_query_and_invoke();
  test_concurrent_callers_providers_and_bounded_inflight();
  return 0;
}
