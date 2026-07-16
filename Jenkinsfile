pipeline {
    // 直接在预装 Qt6/CMake 的 Jenkins 容器内构建
    agent any

    options {
        timestamps()
        timeout(time: 40, unit: 'MINUTES')
        disableConcurrentBuilds()
    }

    triggers {
        // 每 2 分钟轮询一次远程仓库，发现新 commit 即自动构建。
        // GitLab 服务器无法回连本机 localhost，故用轮询而非 webhook。
        pollSCM('H/2 * * * *')
    }

    environment {
        BUILD_DIR = 'build'
    }

    stages {
        stage('检出信息') {
            steps {
                sh '''
                    set -e
                    echo "分支: ${GIT_BRANCH:-unknown}"
                    echo "提交: ${GIT_COMMIT:-unknown}"
                    cmake --version
                '''
            }
        }

        stage('配置 (CMake)') {
            steps {
                sh '''
                    set -e
                    cmake -B "${BUILD_DIR}" -G Ninja -DCMAKE_BUILD_TYPE=Release
                '''
            }
        }

        stage('编译') {
            steps {
                sh 'cmake --build "${BUILD_DIR}" --parallel'
            }
        }

        stage('单元测试') {
            steps {
                sh '''
                    set -e
                    cmake -S test -B test/build -G Ninja -DCMAKE_BUILD_TYPE=Release
                    cmake --build test/build --parallel
                    # 运行全部 CTest 用例，输出 JUnit XML 供 Jenkins 收集
                    ctest --test-dir test/build --output-on-failure --output-junit test-results.xml
                '''
            }
            post {
                always {
                    junit testResults: 'test/build/test-results.xml', allowEmptyResults: false
                }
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
