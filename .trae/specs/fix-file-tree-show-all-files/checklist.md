# Checklist

- [x] `GitService::listTrackedFiles` 方法正确调用 `git ls-files` 并解析每行文件路径
- [x] `listTrackedFiles` 返回的无变更文件 `xStatus=' '` 且 `yStatus=' '`
- [x] `onRefreshFileStatus` 中合并 `listTrackedFiles` 与 `readFileStatus` 结果，无变更文件被追加到 `m_cachedStatus`
- [x] 文件树中无变更文件显示「无变更」状态文字，使用默认前景色
- [x] 文件树中未跟踪文件（`??`）仍显示绿色
- [x] 文件树中已修改文件（`M`）仍显示红色
- [x] 文件树中已新增文件（`A`）仍显示青色
- [x] 文件树中已删除文件（`D`）仍显示灰色
- [x] 勾选「只看变更文件」时无变更文件被过滤
- [x] 未勾选「只看变更文件」时显示全部文件（含无变更）
- [x] 「N 个文件未提交」仅统计有变更文件，不包含无变更文件
- [x] 状态栏 `↑M ↓U` 统计正确
- [x] 空仓库显示「（当前没有文件）」提示
- [x] 搜索文件名功能正常工作
- [x] 编译无错误