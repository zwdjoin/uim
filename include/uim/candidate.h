#ifndef UIM_CANDIDATE_H
#define UIM_CANDIDATE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* UNFROZEN: type-only compile probe, not the final public ABI. */
typedef struct { uint8_t bytes[16]; } uim_id128_t;
typedef uint64_t uim_time_ns_t;
typedef uint64_t uim_energy_uj_t;
typedef struct uim_device uim_device_t;
typedef struct { uint64_t timestamp_ns; uint32_t delta_cycle; uint32_t priority; uim_id128_t source_id; uint64_t source_sequence; } uim_event_key_candidate_t;
#ifdef __cplusplus
}
#endif
#endif
