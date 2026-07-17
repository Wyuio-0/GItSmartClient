pipeline {
    // 各 stage 各自指定节点：Linux 容器做 CI，Windows 节点做 CD 打包
    agent none

    options {
        timestamps()
        timeout(time: 60, unit: 'MINUTES')
        disableConcurrentBuilds()
    }

    triggers {
        // 每 2 分钟轮询远程仓库；GitLab 无法回连本机，故用轮询而非 webhook
        pollSCM('H/2 * * * *')
    }

    environment {
        // 版本号 = 1.0.<Jenkins 构建号>，供打包和发布共用
        APP_VERSION = "1.0.${BUILD_NUMBER}"
    }

    stages {
        stage('Linux CI (构建+测试)') {
            agent { label 'linux' }
            stages {
                stage('配置+编译') {
                    steps {
                        sh '''
                            set -e
                            cmake --version
                            cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
                            cmake --build build --parallel
                        '''
                    }
                }
                stage('单元测试') {
                    steps {
                        sh '''
                            set -e
                            # 无头容器无 X display，令 Qt GUI 测试用离屏插件运行
                            export QT_QPA_PLATFORM=offscreen
                            cmake -S test -B test/build -G Ninja -DCMAKE_BUILD_TYPE=Release
                            cmake --build test/build --parallel
                            ctest --test-dir test/build --output-on-failure --output-junit test-results.xml
                        '''
                    }
                    post {
                        always { junit testResults: 'test/build/test-results.xml', allowEmptyResults: false }
                    }
                }
            }
            post { always { cleanWs() } }
        }

        stage('Windows CD (打包+发布)') {
            agent { label 'windows' }
            stages {
                stage('打包安装包') {
                    steps {
                        bat 'ci\\package_windows.bat %APP_VERSION%'
                    }
                    post {
                        success {
                            archiveArtifacts artifacts: "installer_output/GitUIClient-Setup-*.exe",
                                             fingerprint: true, allowEmptyArchive: false
                        }
                    }
                }
                stage('发布到 GitLab Releases') {
                    steps {
                        withCredentials([usernamePassword(credentialsId: 'gitlab-token',
                                         usernameVariable: 'GITLAB_USER', passwordVariable: 'GITLAB_TOKEN')]) {
                            bat 'ci\\publish_gitlab_release.bat %APP_VERSION% installer_output\\GitUIClient-Setup-%APP_VERSION%.exe'
                        }
                    }
                }
                stage('发布到下载页(本机 Web)') {
                    steps {
                        // 复制安装包到本机固定 Web 根目录并刷新 latest.json；
                        // WEB_ROOT 在 Jenkins 工作区之外，故 cleanWs 不会清掉它。
                        bat 'ci\\publish_web.bat %APP_VERSION% installer_output\\GitUIClient-Setup-%APP_VERSION%.exe'
                    }
                }
            }
            // Windows 上新编译的 exe/dll 常被 Defender 实时扫描或残留句柄短暂占用，
            // cleanWs 默认只重试 3 次×0.1s 易失败。notFailBuild 让清理失败不拖垮整条流水线
            // （产物此时已归档、Release 已发布）；关闭延迟擦除，直接同步删除更稳。
            post { always { cleanWs notFailBuild: true, disableDeferredWipeout: true } }
        }
    }

    post {
        success { echo "构建+打包+发布成功：版本 ${APP_VERSION}" }
        failure { echo '流水线失败，请查看上方日志。' }
    }
}
