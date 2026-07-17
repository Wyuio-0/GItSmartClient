cmake_minimum_required(VERSION 3.16)

project(SemanticDiffTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# ── 查找 Qt（先 Qt6 再 Qt5） ──
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Test Widgets Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test Widgets Network)

# ── 测试可执行文件 ──

# 为避免 MinGW ar/linker 中文路径问题，在配置时拷贝 src 到 test 目录
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../semantic_diff.cpp
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../semantic_diff.h
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_semantic_diff
    test_semantic_diff.cpp
    semantic_diff.cpp
)
target_include_directories(test_semantic_diff PRIVATE ..)
target_link_libraries(test_semantic_diff PRIVATE Qt${QT_VERSION_MAJOR}::Test)

file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../conflict_resolver.cpp
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../conflict_resolver.h
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_conflict_resolver
    test_conflict_resolver.cpp
    conflict_resolver.cpp
    git_service_stub.cpp
)
target_include_directories(test_conflict_resolver PRIVATE ..)
target_link_libraries(test_conflict_resolver PRIVATE Qt${QT_VERSION_MAJOR}::Test)

add_executable(test_apply_resolutions
    test_apply_resolutions.cpp
    conflict_resolver.cpp
    git_service_stub.cpp
)
target_include_directories(test_apply_resolutions PRIVATE ..)
target_link_libraries(test_apply_resolutions PRIVATE Qt${QT_VERSION_MAJOR}::Test)

file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../conversational_git.cpp
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../conversational_git.h
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_conversational_git
    test_conversational_git.cpp
    conversational_git.cpp
    git_service_stub.cpp
)
target_include_directories(test_conversational_git PRIVATE ..)
target_link_libraries(test_conversational_git PRIVATE Qt${QT_VERSION_MAJOR}::Test)

# ── 为避免 MinGW ar/linker 中文路径问题，在配置时拷贝 src 到 test 目录 ──
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../commit_graph_delegate.cpp
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../commit_graph_delegate.h
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_commit_graph
    test_commit_graph_delegate.cpp
    commit_graph_delegate.cpp
)
target_include_directories(test_commit_graph PRIVATE ..)
target_link_libraries(test_commit_graph PRIVATE Qt${QT_VERSION_MAJOR}::Test Qt${QT_VERSION_MAJOR}::Widgets)

# ── test_gitservice_result：纯逻辑，只测 Result::toString() ──
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../gitservice.cpp
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../gitservice.h
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_gitservice_result
    test_gitservice_result.cpp
    gitservice.cpp
)
target_include_directories(test_gitservice_result PRIVATE ..)
target_link_libraries(test_gitservice_result PRIVATE Qt${QT_VERSION_MAJOR}::Test Qt${QT_VERSION_MAJOR}::Core)

# ── test_gitservice_parse：测试纯解析函数，同样需要 gitservice.cpp ──
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../gitservice.cpp
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../gitservice.h
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_gitservice_parse
    test_gitservice_parse.cpp
    gitservice.cpp
)
target_include_directories(test_gitservice_parse PRIVATE ..)
target_link_libraries(test_gitservice_parse PRIVATE Qt${QT_VERSION_MAJOR}::Test Qt${QT_VERSION_MAJOR}::Core)

# ── test_ai_helper：AI 配置加解密 + 默认值 ──
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../ai_helper.cpp
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../ai_helper.h
     DESTINATION ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_ai_helper
    test_ai_helper.cpp
    ai_helper.cpp
    git_service_stub_ai.cpp
)
target_include_directories(test_ai_helper PRIVATE ..)
target_link_libraries(test_ai_helper PRIVATE
    Qt${QT_VERSION_MAJOR}::Test
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Network)

if(WIN32)
    target_link_libraries(test_ai_helper PRIVATE crypt32)
endif()

# ── CTest 集成 ──
enable_testing()
add_test(NAME SemanticDiff COMMAND test_semantic_diff)
add_test(NAME ConflictResolver COMMAND test_conflict_resolver)
add_test(NAME ApplyResolutions COMMAND test_apply_resolutions)
add_test(NAME ConversationalGit COMMAND test_conversational_git)
add_test(NAME CommitGraph COMMAND test_commit_graph)
add_test(NAME GitServiceResult COMMAND test_gitservice_result)
add_test(NAME GitServiceParse COMMAND test_gitservice_parse)
add_test(NAME AiHelper COMMAND test_ai_helper)
