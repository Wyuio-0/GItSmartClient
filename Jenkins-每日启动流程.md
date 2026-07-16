# Jenkins 每日启动流程

> 开机后让 Jenkins 跑起来的日常操作。绝大多数情况下你几乎什么都不用做。

## 一、最常见情况（自动启动，什么都不用敲）

容器配了 `restart: unless-stopped`，只要上次不是手动停的，**开机启动 Docker Desktop 后 Jenkins 会自动跟着启动**。

1. 打开 **Docker Desktop**，等左下角鲸鱼图标变绿、不再转（约 10–30 秒）
2. 浏览器打开 `http://localhost:8080`
3. 能打开登录页 → 完成，直接用

> Jenkins 启动比容器慢一点。如果页面显示 "正在启动 / please wait"，等半分钟刷新即可。

## 二、如果打不开（容器没起来）

在终端（Git Bash）执行，确认状态：

```bash
docker ps -a --filter "name=jenkins"
```

- **STATUS 是 `Up`** → 容器在跑，只是 Jenkins 还在启动，等一会儿刷新页面。
- **STATUS 是 `Exited`（已停止）** → 手动启动：

```bash
docker start jenkins
```

- **列表里根本没有 jenkins** → 用 compose 重新创建：

```bash
cd /d/Docker-Jenkins
docker compose up -d
```

## 三、常用管理命令速查

```bash
# 看运行状态
docker compose ps          # 需在 D:\Docker-Jenkins 目录下

# 看启动日志（排查起不来时用，Ctrl+C 退出）
docker logs -f jenkins

# 手动停止 / 启动 / 重启
docker stop jenkins
docker start jenkins
docker restart jenkins
```

## 四、什么时候才需要重新 build（少见）

平时启动**不需要** `--build`。只有以下情况才重新构建镜像：

- 改了 `Dockerfile`（比如加装新的编译工具）
- 改了 `docker-compose.yml`

这时才执行：

```bash
cd /d/Docker-Jenkins
docker compose up -d --build
```

## 五、要点

- 数据（任务、凭据、插件、构建历史）都存在命名卷 `docker-jenkins_jenkins_home` 里，
  **关机、重启、删容器都不会丢**，放心操作。
- 日常只需：**开 Docker Desktop → 等图标变绿 → 开 localhost:8080**。
- 跑构建前不用每次重启 Jenkins，它一直开着即可。
```
