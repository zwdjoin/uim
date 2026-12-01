# S3隔离直接契约v1
输入S1修复4081a40、S2被测c4d0ce3和局部交付c76fc3e。S1/S2只读复用Core/Runtime语义；网络仍宿主实验适配层。任务S3-MESH→S3-DEMO/独立S3-TEST→S3-REVIEW，依赖前批通过。
最多10节点，每个独立Core/storage/runtime。介质独占无向链路和在线真值；协议只看本地收帧和时间，禁止查询全局图/最短路。HELLO广播实际接收建立邻居，TTL100，到期now>=expires；节点离线清邻居，保留序号/去重，停止收发，恢复后需新hello，不重放旧包。链路断开和节点离线在同刻先于发送/接收。
DATA(origin,destination,sequence,time,temperature,hop_limit)，源先登记seen防回流。局部有界泛洪：源hop_limit表示允许物理边数，发送须>0，每次接收减1，目的首次交付，不再转发；非目的首次接收且剩余>0广播，不读全局路由。重复只计接收不交付/转发。每源全帧共用uint64序号从1，溢出拒绝。固定1ns每跳，事件(time,kind,source,order)，错误无部分入队；时间加法/计数溢出显式OVERFLOW_ERROR；INVALID/CAPACITY语义沿S2。
容量：节点10、邻居10、seen4096/节点、待事件65536、应用交付4096/节点；满时明确drop_capacity不静默删旧。固定样本载荷，无新增依赖。统计tx/rx/duplicate/drop_link/drop_offline/drop_ttl/drop_capacity，以实际动作计数。
验收：10不同Core；双向hello局部邻居与链一致；1→10 hop9跨9边一次交付；hop8不达；节点5离线后新消息不达，恢复+hello后新ID一次到达；3节点环重复不再交付；孤立额外节点不影响局部转发。黄金按契约独立手写。三配置debug/ASan/UBSan+S1/S2必要回归，独立实现评审。
逐文件写集：实现者experiments/mvp-s3/{mesh.hpp,mesh.cpp,demo.cpp}；主Agent experiments/mvp-s3/CMakeLists.txt，engineering/recovery/product-mvp/S3_*、engineering/reports/product-mvp/s3/**；独立测试experiments/mvp-s3/tests/{CMakeLists.txt,test_mesh.cpp,expected.txt}。各角色独立worktree，基线c76fc3e，构建/tmp/uim-product-s3-20261201/{debug,asan,ubsan}。授权依AUTHORIZATION七天截止/撤销/该批PR交付；不推送/合main。范围变化/直接依赖冲突/未解决评审停止相关任务。
补充：沿S2，DATA发送和转发不以已发现邻居为前置，新hello只用于邻居状态重建；介质实际送达仍受链路/在线约束。局部隔离性用3节点链+第4孤立节点的独立夹具，不超过10节点。kind优先级故障0、过期为处理每事件前的时间刷新、源发射1、转发2、接收3；转发由接收在time+1安排，接收由发送在time+1安排，任何加法溢出拒绝。剩余hop在接收递减，不对同一物理跳重复扣减。
