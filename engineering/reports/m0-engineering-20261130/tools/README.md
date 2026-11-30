# 候选证据工具改进

基线fa3c403；本次仅tools/m0候选工具及其测试，未改正式门禁/策略名单、任务状态、公共Schema/ABI或产品。evaluate失败关闭，不把空策略/畸形对象当就绪；精确相对普通文件、每段拒绝链接和特殊文件；重复JSON/YAML键拒绝。check_task缺参/未知任务及坏证据返回结构化BLOCKED、exit2，不traceback。

本轮未提交实现上的实际命令：PYTHONDONTWRITEBYTECODE=1 /private/tmp/maef-contracts-py311/bin/python -m unittest discover -s tests/m0 -v，13项通过、exit0，原件unittest.stderr/stdout。缺任务命令退出2，missing-task.json保留。旧8项断言保留，新增5项针对输入边界和只读行为。稳定提交后须绑定准确SHA再复核；不能把未提交结果当正式验收。

普通有效合成证据仍只返回READY_FOR_INDEPENDENT_REVIEW，不产生ACCEPTED、不认证reviewer身份或用户批准、不执行证据里的命令、不写工程状态。文件检查为合作本地只读检查，不声称抵御敌对并发文件系统竞争或无限大小输入资源攻击。
