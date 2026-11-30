# 首轮构建路径纠正

首轮命令使用/tmp/uim-s1-components-20261130/debug，表面符合专用路径但macOS /tmp别名到/private/tmp，恰与集成worktree同名，因此产物实际落到仓库根debug/。Cache记录唯一source和生成时间确认均为本轮生成；未删除未知文件。已将整个可再生产物移到/tmp/uim-s1-run-components-20261130/debug/first-debug-relocated保存，不继续使用失效cache。最终构建使用/tmp/uim-s1-run-components-20261130/{debug,asan,ubsan}，与worktree真实路径分离。未修改.gitignore隐藏偏离。
