# S1 CLI 后批批准包

PROPOSED / RECONSTRUCTED；2026-11-30。本轮仅设计，全部CLI测试NOT_RUN。

## 当前事实与批准边界
基线fa3c403cc3ccb7b87622dc3125471a1754ad98ce，组件被测实现7b44b24792d755e838dd2e6ce07bde19fec4f697。两提交的experiments/mvp-s1树无差异。首批APPROVAL_RECORD明确以首批组件独立PR交付提前结束，且排除CLI、JSON依赖及完整S1验收；PR5已交付合并，授权已结束，不延伸G1–G5。
组件ROOT_REVIEW记录debug/ASan/UBSan各11/11；这是历史证据，不是本轮重跑。Git受控树未找到verification-7b44b24.json及三配置原始日志，当前只能核实受控评审结论；原始证据须由首批执行者提供并核验摘要，未取得前阻塞完整S1验收。保留旧失败及LeakSanitizer不支持限制。全局M0仍BLOCKED，完整S1未验收，百节点MVP未完成。

## 依赖决策 D-CLI-JSON（请求批准）
当前独立CMake仅链接Core/Runtime，无JSON依赖。建议nlohmann/json准确版本3.11.3，MIT；官方源https://github.com/nlohmann/json/releases/tag/v3.11.3 ，单头https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp 。官方公布单头SHA256为9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6。来源于本轮官方发布页查询，不主张这是最新版。批准后在联网供应阶段校验该摘要、获取同tag LICENSE.MIT并记录许可证摘要；离线vendor到experiments/mvp-s1/third_party/nlohmann/3.11.3/，保留来源及许可，不用FetchContent、不在构建或运行时联网。当前未下载、安装或引入。
使用严格SAX解析而非默认DOM覆盖键：每对象维护解码后键集合，含转义等价重复键即拒绝；栈按上下文白名单和结束时必需集合验证；禁止bool/float冒充整数；整数回调先检查符号与范围再窄化，所有float回调拒绝。uint64字符串逐ASCII字符检查并用(value > (MAX-digit)/10)拒绝溢出。SAX strict=true、comments=false，根只能一个对象，拒绝额外token、尾逗号、注释、NaN；预检UTF-8/BOM。最多1MiB输入、嵌套深度8，超限退出3；深度8是新增候选资源限额，需本批批准。SAX拒绝返回值必须传播为输入错误，不能忽略。

## CLI契约（与v0.2一致，补充必须另批）
命令仅uim-s1-cli --scenario FILE；参数缺失/重复/未知、文件不可读/过大、语法和语义错误均退出3，stdout为空，stderr诊断；不创建Runtime/Core或调用Provider。先完整验证到类型化场景，再构造宿主。JSON输入对象字段顺序任意，键区分大小写。
顶层恰五字段scenario_version/device_id/capabilities/temperature_points/samples_ns，全部必需。scenario_version整数1（拒绝1.0/1e0/true/null）。device_id非零uint64规范十进制字符串。capabilities必须恰一项，对象恰capability_id="11",type整数1；空/多项/其他ID均拒绝。此约束是CLI子集，Core仍支持0–4项。
temperature_points为1–1024项，对象恰time_ns（uint64字符串）、temperature_mdegc（int32整数），首时刻0且严格递增；空表拒绝。samples_ns为0–1024项uint64字符串，非递减、允许重复，空数组仅Manifest。拒绝缺失、null、未知字段、重复键、错类型、越界；规范数字字符串拒绝前导零（除0）、正负号、非ASCII数字及空白。所有嵌套对象同样严格。
Runtime接收Point向量，构造器已校验表；provider()固定发现能力11/type1；hal()暴露虚拟时间。每sample转换Event{time,index}交给run，回调只调用uim_s1_sample(handle,11,&out)，不得直接查表打印。Core由对齐分配存储调用init→discover→manifest→sample→deinit；回调user和storage活到deinit，回调内捕获异常不得穿越C。不改uim_s1.h、Core或Runtime实现。
成功stdout严格沿用原稿03第6节字段顺序、紧凑JSON、LF，uint64字符串、其他整数字段，无日志；stderr空，退出0。样本输出必须来自Core结果。操作错误追加原稿固定error行（kind/operation/status），保留此前成功行，退出2并停止后续采样；operation限定init/discover/manifest/sample。内存/输出I/O/未预期宿主异常退出4，stderr诊断，不能伪装Core状态；这是新增候选宿主错误约定，待批。输出I/O失败可能有部分stdout，不承诺回滚。时间上限不加一、不用浮点或宿主时钟。

## 任务、独占路径及验收（复用既有ID）
S1-CLI-04作者独占experiments/mvp-s1/cli/**和experiments/mvp-s1/third_party/nlohmann/3.11.3/**；集成者独占experiments/mvp-s1/CMakeLists.txt，仅注册CLI目标，Core不链接JSON。
S1-TEST-05后批由不同于CLI作者的测试角色独占experiments/mvp-s1/tests/cli/**、experiments/mvp-s1/tests/fixtures/cli/**、experiments/mvp-s1/tests/CMakeLists.txt（仅追加注册，保留旧测试）。黄金值按原稿03和本契约手写并先提交摘要，不运行被测程序生成期望。
S1-REVIEW-06独立Reviewer只读稳定实现和黄金提交；S1-PR-07本批仅准备交付，不自动推送/合并。主Agent独占engineering/recovery/s1-cli-20261130/**和engineering/reports/s1-cli-20261130/**。其他路径禁止；既有Core/Runtime/头/组件测试/根CMake/CI/正式源清单/基线/门禁不得修改，发现需要改先停并提变更。
依赖顺序：明确批准本包及JSON许可→供应校验→CLI接口稳定；独立测试可先按契约写黄金，运行须等准确实现提交；集成→debug/ASan/UBSan→独立审查。没有新的正式任务状态数据库。
验收TC01：原稿输入三行精确字节；TC11：三个独立进程对独立黄金逐字比较，同刻index顺序由既有TC17 trace组件证据验证，不能靠两个相同输出证明；TC12：每项负例独立输入/退出3/无stdout，并覆盖解码等价重复键、嵌套未知字段、缺失、BOM/无效UTF8、尾内容、float/bool/null、uint64 MAX+1、int32越界、数组1025、逆序/首点非零/深度9/1MiB+1；用可审计宿主构造计数测试钩子证明解析失败未创建Core/Provider，不扩公共ABI。TC14：空sample、重复同刻、负温、int32两端、uint64 MAX时间。另覆盖操作错误退出2和宿主错误4；合法固定Provider无法自然失败时用CLI内部可替换执行适配测试，不加生产故障注入命令。
必须保留现有11项组件CTest全量及明确新增s1_cli_golden/invalid/edges/error测试，不能用总测试数推断覆盖。
临时目录仅新建/tmp/uim-s1-cli-<run-id>/{debug,asan,ubsan}，拒绝已有他人目录。命令cmake -S experiments/mvp-s1 -B <root>/debug -DCMAKE_BUILD_TYPE=Debug；cmake --build <root>/debug；ctest --test-dir <root>/debug --output-on-failure。asan/ubsan分别配置-DS1_SANITIZER=address/undefined并同样build/ctest；macOS ASAN_OPTIONS=detect_leaks=0明确非泄漏检测。CLI单例10秒，总10分钟。当前均NOT_RUN。
每次运行在准确干净实现SHA保存展开命令、工具版本、exit、stdout/stderr、输入/黄金/依赖摘要、失败原件；失败复跑新run-id，不覆盖。范围/依赖/接口变化、批准撤销/到期、组件回归失败、证据不足、同问题5轮或任务60分钟即停相关任务。

## 待批准清单与执行方式
批准A1：仅CLI后批局部例外，延续隔离uim_s1_实验语义，不放行全局M0/M1；A2：上述JSON版本/MIT/固定摘要离线vendor；A3：上述精确契约含新深度8及宿主退出4；A4：上述独占Git路径和非Git临时输出；A5：原生Codex独立worktree协作、独立测试/评审，MAEF仅文件记录，申请本批对scheduler/valid_lease要求的明确限定例外，不制造lease/fencing/ACCEPTED。
批准须绑定本目录approval_manifest.json、基线fa3c403完整SHA、任务ID、批准来源/时间；有效期建议批准后7天或本批独立PR交付孰先，撤销立即停止。未批/失效不实现。新基线先复核，不自动沿用。此次设计授权不等上述A1–A5批准。

## 独评修正
Runtime::run不会因回调结果中止循环。CLI执行上下文保存failed标志和首个错误，首次失败输出一次error，后续callback立即返回，不再调用Core或输出；允许Runtime继续内部推进虚拟时刻，最终退出2，不改变Runtime接口。所有允许路径均以仓库根为基准，不使用隐含目录缩写。
