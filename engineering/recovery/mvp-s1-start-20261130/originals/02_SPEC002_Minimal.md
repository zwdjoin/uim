# UIM-SPEC-002-S1 最小设备能力规范

版本：PROPOSED-0.1.0；RECONSTRUCTED / 未批准 / 未冻结。依赖01_CR_MVP_S1_Scope.md批准。本文件不替代完整SPEC-002。

## 1. 身份与范围

设备ID为本机测试域非零uint64，Core初始化时指定，在生命周期内不变。能力ID为设备内非零uint64；定位键为(device_id, capability_id)。Provider返回能力ID，Core检查唯一性；相同能力ID可出现在不同设备。S1只有能力类型1：温度，单位固定milli-degC，无外部设备身份或认证承诺。

## 2. 需求与不变量

|编号|必须行为|来源性质|
|S1-REQ-01|每设备独立上下文，Core不得依赖Simulator、OS、宿主时钟或全局状态|D4/D5与既有候选架构细化|
|S1-REQ-02|Core经Provider枚举实际能力，CLI不能把预期配置直接写成Manifest|D2细化|
|S1-REQ-03|发现结果原子提交；失败保留旧Manifest|本轮重建|
|S1-REQ-04|采样只读、同步、幂等，返回采样虚拟时刻与固定单位值|D7及本轮细化|
|S1-REQ-05|资源有界；能力容量4；Core无堆分配|候选架构及本轮容量提案|
|S1-REQ-06|不支持的操作、无能力、Provider错误和时间错误均有明确结果|本轮重建|
|S1-REQ-07|固定场景可确定性复现，多个设备不串扰|既有候选架构细化|
|S1-REQ-08|Manifest和CLI输出反映真实Core执行，失败不伪装成功|既有候选架构细化|

INV-01：失败不得提交部分能力清单。INV-02：成功样本必须归属于当前设备和清单内能力。INV-03：错误不返回有效样本，调用者输出对象保持原值。INV-04：一个设备的生命周期操作不影响另一设备。INV-05：Core从HAL取得时间，不调用真实时钟。INV-06：Provider无法绕过Core直接产生“发现成功”的CLI结果。

## 3. 运行状态

|当前状态|操作及条件|结果|新状态|
|未初始化|init参数合法且空间足够|成功，Manifest空、revision=0|READY|
|READY|discover：数量1～4、ID唯一、类型支持|清单按capability_id升序原子替换，revision=1|DISCOVERED|
|READY|discover：数量0|成功空清单、revision=1|DISCOVERED|
|READY|discover失败|错误，revision及清单不变|READY|
|DISCOVERED|再次discover|S1_ESTATE，禁止热刷新|DISCOVERED|
|READY|sample|S1_ESTATE|READY|
|DISCOVERED|sample：能力存在、HAL与Provider成功|有效样本|DISCOVERED|
|DISCOVERED|sample失败|错误，Manifest不变|DISCOVERED|
|READY或DISCOVERED|deinit|释放借用关系，句柄失效|结束|

无故障重试计数器、热插拔、取消或异步操作。Provider故障不会被解释成能力已被移除。初始化失败不产生句柄；结束后重复deinit或继续使用句柄属于调用者违反生命周期，不承诺返回特定错误。

## 4. 最小Manifest

包含device_id、revision、capability_count及按ID升序的能力数组。每个能力仅含capability_id、type。清单有无表示本次实际发现事实；不伪造完整六维状态模型。Supported/Present/Available/Desired/Active/DataQuality的完整模型延后另行评审；S1不设Desired，不声称发现即永久可用。

从Core查询Manifest只能读出已提交事实。能力数组与Manifest复制给调用者；不得暴露内部可写指针。空Manifest是有效结果，不自动补出温度传感器。

## 5. 时间与采样

时间为本实例一个epoch内从0开始的uint64纳秒，来源于HAL。本阶段不支持时钟域转换、墙钟或跨重启时间。每次sample只调用一次HAL取得时间，再将该值传给Provider；样本时间与请求传入Provider的时间完全相同。

Core比较本次时间与最近一次HAL成功返回的时间；允许相等，禁止回退。HAL成功值即提交为最近已观测时间，即使随后Provider失败，也不能接受比该值更早的时间。HAL失败及回退错误不调用Provider；回退错误不更新最近时间。Provider温度为有符号int32，Core不猜测物理可信范围。

## 6. 验证与追踪

详见04_Acceptance_Tasks.md。初步对应：S1-REQ-01→REC-REQ-001/002；02→003；03→本轮新细化；04→014；05→候选有界资源架构；06→本轮新细化；07→017/019的局部验证；08→020。REC-REQ来自恢复文档，不能据此自动更改MVP-REQ。
