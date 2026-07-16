# Docker 运行 Jenkins 并为 Qt/C++ 项目搭建流水线全流程

> 记录从零用 Docker 跑 Jenkins，到成功构建武大 GitLab 上 Qt/C++ 项目（`git_ui`）的完整过程与踩坑。

## 一、环境与目标

- 平台：Windows 11 + Docker Desktop
- 工作目录：`D:\Docker-Jenkins`
- 目标项目：`git_ui`（Qt6/Qt5 Widgets + C++17，CMake 构建，产物为可执行文件 `7`）
- 代码仓库：`http://csgitlab.whu.edu.cn/2025-2026-3-devops/2025-se-06-git/git_ui.git`

## 二、启动 Jenkins 容器

`D:\Docker-Jenkins\docker-compose.yml`：

```yaml
services:
  jenkins:
    build: .                 # 用同目录 Dockerfile 构建(内含 Qt/CMake)
    image: jenkins-qt:local
    container_name: jenkins
    restart: unless-stopped
    ports:
      - "8080:8080"    # Web UI
      - "50000:50000"  # agent 连接端口
    volumes:
      - jenkins_home:/var/jenkins_home

volumes:
  jenkins_home:
```

初次启动、获取初始管理员密码：

```bash
docker compose up -d --build
docker exec jenkins cat /var/jenkins_home/secrets/initialAdminPassword
```

浏览器打开 `http://localhost:8080`，输入密码 → 装推荐插件 → 建管理员账号。

> 注意：只有当 `JENKINS_HOME` 里没有"初始化完成"标记时才会弹向导。数据都存在命名卷 `jenkins_home`，删容器不丢数据。

## 三、自定义镜像（预装 Qt6 + CMake）

Jenkins 官方镜像里没有编译环境，需自建镜像。`D:\Docker-Jenkins\Dockerfile`：

```dockerfile
FROM jenkins/jenkins:latest
USER root
RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build \
        qt6-base-dev qt6-base-dev-tools libgl1-mesa-dev && \
    rm -rf /var/lib/apt/lists/*
USER jenkins
```

构建并启动（不加 `--pull`，用本地缓存基础镜像，避免加速器限流）：

```bash
cd /d/Docker-Jenkins
docker compose build
docker compose up -d
```

## 四、创建 Pipeline 任务

Jenkins 后台 → New Item → 选 **Pipeline** → OK，进入 Configure：

- **Definition**：Pipeline script from SCM
- **SCM**：Git
- **Repository URL**：`http://csgitlab.whu.edu.cn/2025-2026-3-devops/2025-se-06-git/git_ui.git`
- **Credentials**：选 GitLab 凭据（见下方"坑 3"）
- **Branches to build**：`*/main`（不是 `*/master`！）
- **Script Path**：`Jenkinsfile`

## 五、Jenkinsfile（放在仓库根目录）

```groovy
pipeline {
    // 直接在 Jenkins 容器内构建(该容器已预装 Qt6/CMake)
    agent any

    options {
        timestamps()
        timeout(time: 40, unit: 'MINUTES')
    }

    stages {
        stage('配置 (CMake)') {
            steps {
                sh '''
                    set -e
                    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
                '''
            }
        }
        stage('编译') {
            steps {
                sh 'cmake --build build --parallel'
            }
        }
        stage('归档产物') {
            steps {
                archiveArtifacts artifacts: 'build/7', fingerprint: true, allowEmptyArchive: false
            }
        }
    }

    post {
        success { echo '构建成功，产物已归档。' }
        failure { echo '构建失败，请查看上方日志。' }
        always  { cleanWs() }
    }
}
```

## 六、踩坑记录（按遇到顺序）

### 坑 1：拉镜像超时 / 加速器限流
- 现象：`dial tcp ...:443 ... failed` 或 `429 Too Many Requests`
- 原因：国内直连 Docker Hub 不稳；镜像加速器被限流
- 解决：Docker Desktop → Settings → Docker Engine 配 `registry-mirrors`；
  构建时不加 `--pull`，优先用本地已缓存镜像

```json
{
  "registry-mirrors": [
    "https://docker.1ms.run",
    "https://docker.xuanyuan.me"
  ]
}
```
> 注意 JSON 每个键值对结尾要有逗号，最后一项不要。

### 坑 2：容器名冲突
- 现象：`Conflict. The container name "/jenkins" is already in use`
- 原因：已存在同名容器
- 解决：`docker rm -f jenkins` 后重建（数据在卷里，不丢）

### 坑 3：Git 认证失败
- 现象：`HTTP Basic: Access denied ... required to use a token`
- 原因：GitLab 关闭了密码认证，只接受 access token
- 解决：GitLab → Preferences → Access Tokens 生成 token（勾 `read_repository`）；
  Jenkins 凭据类型选 **Username with password**，用户名照填，**密码栏填 token**
- 本地验证 token：`git ls-remote "http://用户名:token@csgitlab.whu.edu.cn/.../git_ui.git"`

### 坑 4：找不到分支 / Jenkinsfile
- 现象：`couldn't find remote ref refs/heads/master` 或 `Unable to find Jenkinsfile`
- 原因：任务分支填成 `master`，但代码和 Jenkinsfile 都在 `main`
- 解决：Branches to build 改为 `*/main`

### 坑 5：插件依赖错误
- 现象：`Jenkins (2.556) or higher required`，大批插件加载失败
- 原因：卷里的插件是新版（装于 latest 镜像），但基础镜像内核太旧（2.541.3）
- 解决：把 Dockerfile 基础镜像升级到较新版本（如 `jenkins/jenkins:latest`），
  与卷内插件版本对齐后重建

### 坑 6：`agent { docker {...} }` 报错
- 现象：`Invalid agent type "docker" ... Must be one of [any, label, none]`
- 原因：未装 Docker Pipeline 插件
- 解决：改用 `agent any`，改为在预装 Qt 的 Jenkins 容器内直接构建（本方案采用）

### 坑 7：编译缺 Qt Network 模块
- 现象：`fatal error: QNetworkAccessManager: No such file or directory`
- 原因：`.pro` 里有 `QT += network`，但 `CMakeLists.txt` 只声明了 Widgets
- 解决：CMakeLists 补 Network

```cmake
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network)
target_link_libraries(7 PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Network)
```

### 坑 8：链接报 undefined reference
- 现象：`undefined reference to RemoteBranchDialog::...`
- 原因：`remote_branch_dialog.cpp/.h/.ui` 在 `.pro` 里有，但漏在 CMakeLists 的
  `PROJECT_SOURCES` 之外，未参与编译
- 解决：把这三个文件补进 `PROJECT_SOURCES`

## 七、经验总结

1. **CMakeLists 与 .pro 不同步**是本项目两个构建错误（坑 7、坑 8）的共同根源——
   CMakeLists 由工具生成后没跟上 `.pro` 的改动。排查时以 `.pro` 为准对照补齐。
2. **镜像版本钉死**比用 `lts`/`latest` 更可靠，能避免本地缓存新旧不一致导致的插件依赖错误。
3. **数据都在命名卷**里，删容器、换镜像都不丢配置，可放心重建。
4. 排障顺序：网络 → 认证 → 分支 → Jenkins 版本 → 构建环境 → 源码构建配置。

