# UIM-S1 最小C ABI / HAL / Provider契约

版本：PROPOSED-0.1.0；RECONSTRUCTED / 未批准。同步、静态生命周期、仅本机仿真。候选符号采用uim_s1_，不修改现有公共ABI，未来稳定ABI不承诺与其二进制兼容。

## 1. 候选头文件

在获批后落到experiments/mvp-s1/include/uim_s1.h；以下是契约声明，不是已完成产品实现。

```c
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
```

## 2. 内存、生命周期、并发

storage由调用者提供且至少满足size与alignment查询。C11实现使用与内部对象有效类型相容的分配存储；C++17宿主可用malloc获得未定类型存储，确认alignment后传入并在deinit后free，禁止把任意已声明类型的对象强转为上下文。若alignment超过宿主malloc保证，宿主须采用匹配的对齐分配。Core不调用malloc/free。

init复制两个回调表；表本身在init后可离开作用域。表中user指向的状态由宿主所有，必须存活到deinit，Core不释放。宿主禁止让两个设备共享可变Provider/HAL状态；只读常量可以共享。storage及所有输出对象不得重叠，输出也不得与Core内部存储重叠。回调只能在调用期间写其输出，返回后不得保留这些指针。

每实例由单个线程顺序调用；不支持并发或重入。回调不能重入Core，不能阻塞等待外部事件，不能抛异常穿越C边界。deinit无异步在途操作，不访问Provider；其后借用关系结束，宿主可释放状态与storage。Core只使用有界栈和固定上下文，不产生后台线程。

## 3. 参数与错误规则

- 空必需指针、device_id=0、capability_id=0、storage未对齐→S1_EINVAL；storage不足→S1_EBUFFER。init版本非1→S1_EUNSUPPORTED；必需回调为空→S1_EINVAL。
- 参数检查先于状态检查，状态检查先于能力查找，再执行HAL及Provider。并列非法参数的内部检查顺序不作承诺。
- init失败时：out非空则写NULL，其他调用者对象不变，不调用HAL/Provider。storage在失败初始化后的内容不作承诺，可重新初始化。
- 活句柄来自成功init；任意伪造、已销毁句柄或指向无效存储的指针不属于可检测输入。
- 除init输出句柄规则外，公开API失败时输出对象保持原值。调用者应先检查状态，再读取输出。
- enumerate/read回调的任何非零结果归一为S1_EPROVIDER；HAL回调非零归一为S1_ECLOCK。回调异常输出不向调用者泄漏。

## 4. 枚举协议

Core在固定容量4的临时数组中调用enumerate，count初始为0；Provider成功时必须填写count。报告count>4时Core返回S1_EBUFFER而不提交；Provider不得越界写out。错误Provider的实际内存越界是协议违约，不能靠count检查保证隔离，需ASan等验证。

成功候选中ID=0或重复→S1_EPROVIDER；type非1→S1_EUNSUPPORTED。先检查count，再检查ID/重复，最后type。成功清单排序后一次提交。容量不足、格式失败及Provider失败均保留READY、空清单及revision=0，可重试。成功包括零项；成功后不再允许枚举。

manifest可在READY查询空清单，DISCOVERED查询已提交清单。只承诺字段值，不承诺结构体padding内容；未使用数组元素各字段输出0。不允许对结构体原始字节做网络传输、持久化或memcmp作为语义一致判据。

## 5. 采样协议

DISCOVERED中能力不存在→S1_ENOENT，不调用HAL/Provider。存在则按02文档时间规则取时，再调用read_temperature；以局部变量接收值，只在成功后写公开样本。HAL只被调用一次，读回调拿到同一时间。Core不把温度样本写入Manifest。

单位、顺序、时间语义不允许实现者静默改变。S1不提供写配置、授权token、取消、重试或异步接口；以后增加这些操作必须新版本提案。

## 6. CLI数据契约

UTF-8 JSONL，键按以下示例顺序输出，每行LF结尾，不含地址、墙钟、耗时或日志混入。uint64字段用无前导零十进制字符串；温度、status、capability_count及type用JSON整数。诊断仅写stderr。成功退出0；Core操作失败退出2；无效场景输入退出3，且不调用Provider。超时退出由测试宿主报告，不能伪装Core结果。

成功示例（能力数组按ID升序）：

```json
{"kind":"manifest","device_id":"1","revision":"1","capability_count":1,"capabilities":[{"capability_id":"11","type":1}]}
{"kind":"sample","device_id":"1","capability_id":"11","time_ns":"0","temperature_mdegc":25000}
{"kind":"sample","device_id":"1","capability_id":"11","time_ns":"1000000000","temperature_mdegc":25100}
```

操作错误行字段固定为kind、operation、status，例：`{"kind":"error","operation":"sample","status":-5}`。输入无效不输出JSONL。温度场景采用分段常量表，Provider按小于等于请求时刻的最后一项取值；首项必须time_ns=0且后续严格递增，不插值、不使用浮点或随机数。
