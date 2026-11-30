# UIM-S1 首批验收场景与开发任务

版本：PROPOSED-0.1.0；RECONSTRUCTED / 未批准。仅在01提案获批且02/03具备明确版本依据后执行产品实现。以下均为待实现判据，未运行产品测试。

## 1. 场景输入与运行

CLI候选名uim-s1-cli，命令：`uim-s1-cli --scenario <file.json>`。输入仅接收下列字段，拒绝未知字段、重复JSON键、错类型、越界或额外内容。uint64字符串格式为0或非零开头的数字，数值不超过18446744073709551615；ID不得0。samples_ns允许相等但不可递减，最多1024项。Provider points最多1024项，温度为int32；capabilities最多4项，按03验证ID和类型。只有一个温度实例11；多个实例和故障注入在组件测试中验证，不扩展本场景文件。

```json
{
  "scenario_version": 1,
  "device_id": "1",
  "capabilities": [{"capability_id": "11", "type": 1}],
  "temperature_points": [
    {"time_ns": "0", "temperature_mdegc": 25000},
    {"time_ns": "1000000000", "temperature_mdegc": 25100}
  ],
  "samples_ns": ["0", "1000000000"]
}
```

CLI先完整验证输入，再创建宿主、Core和回调。C++运行时使用虚拟事件队列，按(time_ns,input_index)升序执行采样事件；相同时刻按输入顺序。宿主只把当前时刻与Provider表通过回调暴露给Core，Core不读取场景JSON或环境全表。样本输出由Core结果生成，不能直接打印temperature_points伪装结果。

依赖选型先检查工程现有库；如缺JSON库，可提议复用成熟、许可兼容且锁定版本的库。不得运行时联网拉取，不因本提案增加未批准许可证风险；具体库记录在执行计划，获批前不擅自扩依赖。

## 2. 验收场景

|测试|场景及精确判据|需求|
|S1-TC-01|上述输入成功，stdout恰为03的三行JSONL，stderr为空，退出0|02、04、08|
|S1-TC-02|Provider枚举0项：清单count=0/revision=1；请求11返回ENOENT，HAL/read调用次数0|02、03、06|
|S1-TC-03|枚举返回重复ID、0ID、未知type、count=5：分别EPROVIDER、EPROVIDER、EUNSUPPORTED、EBUFFER；revision仍0，允许重试成功|03、05、06|
|S1-TC-04|Provider枚举非零失败，之后修正重试；只在成功时提交清单；再次discover返回ESTATE且回调次数不增|03、06|
|S1-TC-05|read失败返回EPROVIDER；公开sample哨兵字段不变，Manifest不变；后续合法读取成功|04、06、08|
|S1-TC-06|READY采样→ESTATE；NULL输出、0能力ID→EINVAL；已发现但未知ID→ENOENT；这些调用不访问HAL/read|06|
|S1-TC-07|HAL依次返回100、失败、99、100；首次sample成功，随后ECLOCK、ECLOCK、成功；失败两次不调用read|04、06、07|
|S1-TC-08|HAL成功200但read失败；HAL下一次199必须ECLOCK，再200可成功，验证失败读取后的时间高水位|04、06|
|S1-TC-09|两个Core分别读25000和-5000，设备ID不同、能力ID相同；交错运行，销毁A后B仍正常；无串扰|01、07|
|S1-TC-10|storage不足、未对齐、版本错误、空回调均按03报错；失败句柄NULL，回调次数0|05、06|
|S1-TC-11|同场景独立运行3次，stdout与独立黄金文本逐字一致；同刻两个事件保持输入顺序|07、08|
|S1-TC-12|数值上限+1、负时间、非规范十进制、重复JSON键、未知字段、超过1024点/事件、逆序时间、非零首点、错类型输入退出3；无stdout及Provider调用|05、06|
|S1-TC-13|Core目标不链接Simulator/CLI/JSON库；源码无OS/真实时钟/heap调用；运行链接拦截或等价审计验证Core调用期间无动态分配|01、05|
|S1-TC-14|有效空sample列表只输出Manifest；两个有效同刻事件各输出一次；负温度及int32上下界正确往返|04、07、08|

表中需求数字指S1-REQ后缀。功能预期由评审后的03和固定黄金数据定义，不从被测实现生成期望值。两实例测试不代表百实例验收。销毁后使用无效句柄不作为错误恢复测试。

## 3. 开发任务及依赖

|任务|输入/前提|交付|允许路径|验收|
|S1-DOC-00|四件套、实际Git状态、适用规则|差异审查、摘要、审批及执行方式记录|engineering/recovery/mvp-s1/**|G1～G5及独立评审可追溯|
|S1-CT-01|DOC-00批准|候选头文件、生命周期/布局说明、C11与C++17编译探针|experiments/mvp-s1/**|头文件声明一致，TC-10接口部分|
|S1-CORE-02|CT-01|有界Context、枚举/Manifest、采样与错误语义|experiments/mvp-s1/**|TC-02～10、13|
|S1-SIM-03|CT-01|虚拟时钟、事件运行时、分段温度Provider|experiments/mvp-s1/**|TC-07～09、11及独立Provider测试|
|S1-CLI-04|CORE-02、SIM-03|场景解析、CLI、JSONL及黄金文件|experiments/mvp-s1/**|TC-01、11、12、14|
|S1-TEST-05|CT-01起可写独立用例；完整执行依赖CLI-04|独立断言、负面测试、ASan/UBSan及构建记录|experiments/mvp-s1/**；engineering/reports/mvp-s1/**|14场景完整结果|
|S1-REVIEW-06|TEST-05及实际实现SHA|独立评审、问题处置、文档及证据|engineering/reports/mvp-s1/**|无未处理阻断问题，审批状态准确|
|S1-PR-07|REVIEW-06|独立PR、HANDOVER增量草稿|engineering/recovery/mvp-s1/**|不合并main；下一阶段依赖明确|

产品任务依现有MAEF流程领取；若G4明确允许人工例外，只保存局部任务执行记录，不复制MAEF状态数据库。任何目录越界先停该修改并报告，其他独立任务可继续。

## 4. 构建、证据与结论

计划命令（目标尚待实现，禁止把下面文字当执行结果）：

```sh
cmake -S experiments/mvp-s1 -B build/mvp-s1 -DCMAKE_BUILD_TYPE=Debug
cmake --build build/mvp-s1
ctest --test-dir build/mvp-s1 --output-on-failure
```

Sanitizer另建构建目录，不混用对象。目标环境为Codex实际可访问的macOS；Linux如可用则增补验证，未执行必须标明NOT_RUN，不能虚报跨平台通过。性能不设置未经讨论的时延或能耗阈值；挂起由宿主测试超时记录失败。

证据包括：输入文件/黄金文件摘要、实现SHA与基线SHA、编译器与依赖版本、命令、退出码、stdout/stderr、用例结果、失败复现、独立评审角色及结论。测试必须在准确实现SHA的干净工作树执行；随后单独提交证据并引用该SHA，不能要求证据提交自包含自身SHA。

Definition of Done：获批范围内构建与全部适用测试通过；没有以NOT_RUN计为PASS；无空实现或从实现派生黄金值；运行结果确由Core生成；无未处理阻断评审；独立PR包含范围、版本与限制。结论只能是S1局部验证，不宣布M0整体或百节点MVP验收通过。

## 5. Codex执行入口

先读取适用AGENTS、当前HANDOVER和四件套；核对真实HEAD及未提交改动。在未取得具体批准前只执行S1-DOC-00的归档、冲突核对与评审准备，不开始Core实现。批准后按任务依赖在隔离worktree执行，保留现有文件；完成测试、修复、独立评审和独立PR，不自动合并、不强推。若本地已有同范围实现先复用核对，不重复开发。
