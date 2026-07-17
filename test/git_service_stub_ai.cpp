/// GitService 桩模块（AI Helper 测试专用）
///
/// test_ai_helper 需要编译 ai_helper.cpp，其中 getFileDiff 函数
/// 调用了 GitService::runGitCommand。本桩提供该符号的占位实现，
/// 因为测试只覆盖空路径提前返回路径，不会真正调用到此函数。

#include "gitservice.h"

GitService::Result GitService::runGitCommand(const QString & /*workingDirectory*/,
                                             const QStringList & /*arguments*/,
                                             int /*timeoutMs*/)
{
    // 测试不会走到这里（getFileDiff 空路径提前返回），
    // 如果走到了说明测试有问题，返回失败以暴露问题。
    return GitService::Result{false, QString(), QString()};
}
