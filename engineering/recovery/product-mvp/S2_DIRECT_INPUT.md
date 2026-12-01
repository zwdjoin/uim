# S2直接依赖候选（实施前独立产品评审）
RECONSTRUCTED / 候选。用户批准B路线不代替本契约独立评审。
任务S2-ADAPTER/S2-MEDIUM/S2-DEMO/S2-TEST/S2-REVIEW，前置S1 CLI独评与局部验收。输入S1准确4081a406a6d8c3dadb9ca0de431333119b63a582的uim_s1.h、Runtime及既有测试，均只读；新接口仅实验内部C++17，不变更公共ABI。
每设备拥有真实C11 Core句柄、独立存储/HAL/Provider和宿主网络协议状态。当前Core没有网络接口，宿主网络适配层不声称Core内已实现网络栈。邻居只能从实际虚拟介质收到的发现帧登记，管理配置和链路表不生成邻居。物理介质独占链路真值，协议只拿本地收帧、上一跳和虚拟时间。
S2先限两个节点，相互广播hello后各发现另一个；发送样本必须来自Core sample，目标收到相同温度/来源/消息ID一次；断链不接收，恢复新消息可接收，不承诺旧包可靠投递。身份沿用隔离uint64域，时间非递减且加法溢出拒绝，禁止墙钟和后台线程。
拟文件写集（仓库相对，独占）：作者experiments/mvp-s2/{mesh.hpp,mesh.cpp,demo.cpp}；集成者experiments/mvp-s2/CMakeLists.txt；独立测试experiments/mvp-s2/tests/{CMakeLists.txt,test_mesh.cpp,expected.txt}；主Agent engineering/recovery/product-mvp/S2_*及engineering/reports/product-mvp/s2/**。每角色独立worktree，构建/tmp/uim-product-s2-<run-id>/{debug,asan,ubsan}。
验收：初始邻居均空；hello真实接收后双向邻居正确；发送1→2样本25000，收方断言来源/温度/ID；改为2→1独立Provider为-5000；断链期间新包不达；恢复后新包成功，Core句柄不相同，销毁不串扰。独立黄金先于被测输出；debug/ASan/UBSan完整执行且S1回归，无未解决评审后局部交付。未执行不得标PASS。
容量候选：节点2、邻居4、待发/事件4096、去重1024、载荷256字节，满时显式错误，不静默丢旧项；hello TTL100虚拟ns，传输延迟1ns；到期邻居移除且须新hello恢复。上述数值须独立评审确认，不主张无线性能真实性。
S3/S4基于S2稳定接口再确定直接依赖，禁止读取全局最短路；考虑局部有界泛洪而非预装路由，但不能将候选当完成。

## 独评补充
HELLO字段kind/origin/sequence；DATA字段kind/origin/destination/sequence/time_ns/temperature_mdegc，固定整数语义，仅实验内存帧。消息ID=(origin,sequence)，每源从1单调递增，hello/data共用空间，溢出拒绝不发射。DATA按ID去重，重复不再交付；去重满拒绝新项计drop_capacity不删旧项。邻居满拒绝新邻居，已有邻居可刷新。TTL到期条件now>=expires，同刻故障→过期→发射→延迟1ns接收；hello可在过期后重建。容量/溢出/非法参数分别返回CAPACITY/OVERFLOW/INVALID，失败无部分入队且序号不前移；物理断链丢包不回滚已发生发射。DATA不以已发现邻居作为额外发送前提，介质仍只实际送达连通邻居，不按目标ID穿透链路。
