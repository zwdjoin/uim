#include "uim_s1.h"

struct uim_s1_device {
    uim_s1_hal_t hal;
    uim_s1_provider_t provider;
    uim_s1_manifest_t manifest;
    uint64_t last_time;
    unsigned discovered;
    unsigned has_time;
};

size_t uim_s1_storage_size(void) { return sizeof(uim_s1_device_t); }
size_t uim_s1_storage_alignment(void) { return _Alignof(uim_s1_device_t); }

uim_s1_status_t uim_s1_init(void *storage, size_t size, uint64_t id,
                           const uim_s1_hal_t *hal,
                           const uim_s1_provider_t *provider,
                           uim_s1_device_t **out) {
    if (out) *out = NULL;
    if (!out || !storage || !hal || !provider || !id ||
        (uintptr_t)storage % _Alignof(uim_s1_device_t) != 0)
        return S1_EINVAL;
    if (size < sizeof(uim_s1_device_t)) return S1_EBUFFER;
    if (hal->abi_version != UIM_S1_ABI_VERSION ||
        provider->abi_version != UIM_S1_ABI_VERSION) return S1_EUNSUPPORTED;
    if (!hal->now_ns || !provider->enumerate || !provider->read_temperature)
        return S1_EINVAL;
    uim_s1_device_t initial = {0};
    initial.hal = *hal;
    initial.provider = *provider;
    initial.manifest.device_id = id;
    /* Store through the effective context type into caller-owned allocation. */
    uim_s1_device_t *device = storage;
    *device = initial;
    *out = device;
    return S1_OK;
}

uim_s1_status_t uim_s1_discover(uim_s1_device_t *device) {
    if (!device) return S1_EINVAL;
    if (device->discovered) return S1_ESTATE;
    uim_s1_capability_t candidates[UIM_S1_CAPACITY] = {{0}};
    uint32_t count = 0;
    if (device->provider.enumerate(device->provider.user, candidates,
                                  UIM_S1_CAPACITY, &count) != S1_OK)
        return S1_EPROVIDER;
    if (count > UIM_S1_CAPACITY) return S1_EBUFFER;
    for (uint32_t i = 0; i < count; ++i) {
        if (!candidates[i].capability_id) return S1_EPROVIDER;
        for (uint32_t j = 0; j < i; ++j)
            if (candidates[i].capability_id == candidates[j].capability_id)
                return S1_EPROVIDER;
    }
    for (uint32_t i = 0; i < count; ++i)
        if (candidates[i].type != UIM_S1_CAP_TEMPERATURE)
            return S1_EUNSUPPORTED;
    for (uint32_t i = 1; i < count; ++i) {
        uim_s1_capability_t item = candidates[i];
        uint32_t j = i;
        while (j && candidates[j - 1].capability_id > item.capability_id) {
            candidates[j] = candidates[j - 1];
            --j;
        }
        candidates[j] = item;
    }
    uim_s1_manifest_t next = {0};
    next.device_id = device->manifest.device_id;
    next.revision = 1;
    next.capability_count = count;
    for (uint32_t i = 0; i < count; ++i) next.capabilities[i] = candidates[i];
    device->manifest = next;
    device->discovered = 1;
    return S1_OK;
}

uim_s1_status_t uim_s1_manifest(const uim_s1_device_t *device,
                               uim_s1_manifest_t *out) {
    if (!device || !out) return S1_EINVAL;
    *out = device->manifest;
    return S1_OK;
}

uim_s1_status_t uim_s1_sample(uim_s1_device_t *device, uint64_t id,
                             uim_s1_sample_t *out) {
    if (!device || !out || !id) return S1_EINVAL;
    if (!device->discovered) return S1_ESTATE;
    uint32_t i = 0;
    while (i < device->manifest.capability_count &&
           device->manifest.capabilities[i].capability_id != id) ++i;
    if (i == device->manifest.capability_count) return S1_ENOENT;
    uint64_t time = 0;
    if (device->hal.now_ns(device->hal.user, &time) != S1_OK) return S1_ECLOCK;
    if (device->has_time && time < device->last_time) return S1_ECLOCK;
    device->last_time = time;
    device->has_time = 1;
    int32_t value = 0;
    if (device->provider.read_temperature(device->provider.user, id, time,
                                          &value) != S1_OK)
        return S1_EPROVIDER;
    uim_s1_sample_t result = {device->manifest.device_id, id, time, value};
    *out = result;
    return S1_OK;
}

void uim_s1_deinit(uim_s1_device_t *device) {
    if (device) {
        uim_s1_device_t cleared = {0};
        *device = cleared;
    }
}
