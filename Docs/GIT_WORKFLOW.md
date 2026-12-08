# 提交与推送习惯

日常只用一个脚本：仓库根目录的 `commit.ps1`。

```powershell
cd "D:\Evil Paper Man"
.\commit.ps1 "主菜单占位帧换成 Scanf 画的第 0 帧"
```

它按顺序做五件事：

1. 确认当前目录是 git 仓库根
2. 列出本次改动的文件（超过 20 个只显示前 20 个）
3. 大文件检查：任何一个文件超过 20 MB 会拦下来让你确认；超过 100 MB 直接拒绝（GitHub 硬上限）
4. `git add -A` + `git commit`
5. `git push`；推失败时自动 `git pull --rebase --autostash` 再试一次

## 参数

| 用法 | 效果 |
| --- | --- |
| `.\commit.ps1 "说明"` | 提交并推送 |
| `.\commit.ps1 "说明" -NoPush` | 只提交，不推送（离线改代码时用） |
| `.\commit.ps1 "说明" -Force` | 跳过 20 MB 大文件确认 |
| `.\commit.ps1` | 不带说明时用 `更新 yyyy-MM-dd HH:mm` 当提交信息 |

## 约定

- 一次改动一个提交，说明写"做了什么"，别写 `update`
- 提交前想先看改了哪些文件，用 `git status -s`
- 里程碑打 tag：`git tag -a v0.3 -m "史莱姆 + 石头"` 然后 `git push --tags`
- 构建产物（`x64/`、`obj/`、`.pdb`）和静态库目录都在 `.gitignore` 里，不要强行 `git add -f`

## 推不上去时

- 报 `Failed to connect to github.com port 443`：本机 DNS 被污染，`C:\Windows\System32\drivers\etc\hosts` 里已加了一行 `140.82.112.3 github.com`（备份在 `hosts.bak-doubao`）；换网络环境后如果反而更慢，删掉这行再 `ipconfig /flushdns`
- 报 `403` / 要求重新登录：`git credential-manager github logout`，再 `git push` 走一次浏览器授权
