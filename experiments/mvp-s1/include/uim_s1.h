#ifndef UIM_S1_H
#define UIM_S1_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define UIM_S1_ABI_VERSION UINT32_C(1)
#define UIM_S1_CAPACITY 4u
#define UIM_S1_CAP_TEMPERATURE UINT32_C(1)
typedef int32_t uim_s1_status_t;
#define S1_OK       INT32_C(0)
#define S1_EINVAL   (-INT32_C(1))
#define S1_EBUFFER  (-INT32_C(2))
#define S1_ESTATE   (-INT32_C(3))
#define S1_ENOENT   (-INT32_C(4))
#define S1_EPROVIDER (-INT32_C(5))
#define S1_ECLOCK   (-INT32_C(6))
#define S1_EUNSUPPORTED (-INT32_C(7))
typedef struct uim_s1_device uim_s1_device_t;
typedef struct {
    uint64_t capability_id;
    uint32_t type;
} uim_s1_capability_t;
typedef struct {
    uint64_t device_id;
    uint64_t revision;
    uint32_t capability_count;
    uim_s1_capability_t capabilities[UIM_S1_CAPACITY];
} uim_s1_manifest_t;
typedef struct {
    uint64_t device_id;
    uint64_t capability_id;
    uint64_t time_ns;
    int32_t temperature_mdegc;
} uim_s1_sample_t;
typedef struct {
    uint32_t abi_version;
    void *user;
    uim_s1_status_t (*now_ns)(void *user, uint64_t *out);
} uim_s1_hal_t;
typedef struct {
    uint32_t abi_version;
    void *user;
    uim_s1_status_t (*enumerate)(void *user,
        uim_s1_capability_t *out, uint32_t capacity, uint32_t *count);
    uim_s1_status_t (*read_temperature)(void *user,
        uint64_t capability_id, uint64_t time_ns, int32_t *out_mdegc);
} uim_s1_provider_t;
size_t uim_s1_storage_size(void);
size_t uim_s1_storage_alignment(void);
uim_s1_status_t uim_s1_init(void *storage, size_t storage_size,
    uint64_t device_id, const uim_s1_hal_t *hal,
    const uim_s1_provider_t *provider, uim_s1_device_t **out);
uim_s1_status_t uim_s1_discover(uim_s1_device_t *device);
uim_s1_status_t uim_s1_manifest(const uim_s1_device_t *device,
    uim_s1_manifest_t *out);
uim_s1_status_t uim_s1_sample(uim_s1_device_t *device,
    uint64_t capability_id, uim_s1_sample_t *out);
void uim_s1_deinit(uim_s1_device_t *device);
#ifdef __cplusplus
}
#endif
#endif
