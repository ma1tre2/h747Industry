# 提交后自动同步

本机已为当前仓库启用 Git 的 post-commit 钩子。每个开发步骤把构建决策写入 [设计记录](design.md)，把改动和测试写入 [更新记录](../CHANGELOG.md)。提交经检查的代码与文档后，后台按提交号推送至 [ma1tre2/h747Industry](https://github.com/ma1tre2/h747Industry) 的 main。提交历史也是每次更新的时间记录。

- 钩子仅处理主工作区 main 的提交。未暂存或尚未提交的文件不会自动发布。分支开发可在合并到 main 后同步。
- 使用本机 Git 凭据管理器。推送不弹出登录窗口，不使用强推。公开发布前检查提交中的配置、密钥、密码和设备信息。
- 后台进程退出后可查 .git/h747-sync.log。断网时本地提交保留，下次提交会再推送整段未同步历史。远端出现其他提交时先审查并整合，避免覆盖。
- 安装器把钩子和脚本副本放在 .git/hooks 中。新克隆的副本默认关闭。确认需要发布到同一仓库时再安装，脚本更新后可重新安装。

~~~powershell
# 查询本地、远端和后台结果
git rev-parse HEAD
git ls-remote origin refs/heads/main
Get-Content .git/h747-sync.log -Tail 12

# 分别用于立即重试、停用和安装
python tools/sync.py --now
python tools/sync.py --disable
python tools/sync.py --install
~~~

当前自动化以代码提交为触发点，不监视保存动作。Git 快进合并不一定触发 post-commit，可用立即重试命令补同步。
