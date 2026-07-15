cmake_minimum_required(VERSION 3.16)

project(SemanticDiffTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# ── 查找 Qt（先 Qt6 再 Qt5） ──
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Test)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)

# ── 测试可执行文件 ──
add_executable(test_semantic_diff
    test_semantic_diff.cpp
    ../semantic_diff.cpp
)
target_include_directories(test_semantic_diff PRIVATE ..)
target_link_libraries(test_semantic_diff PRIVATE Qt${QT_VERSION_MAJOR}::Test)

add_executable(test_conflict_resolver
    test_conflict_resolver.cpp
    ../conflict_resolver.cpp
    git_service_stub.cpp
)
target_include_directories(test_conflict_resolver PRIVATE ..)
target_link_libraries(test_conflict_resolver PRIVATE Qt${QT_VERSION_MAJOR}::Test)

add_executable(test_conversational_git
    test_conversational_git.cpp
    ../conversational_git.cpp
    git_service_stub.cpp
)
target_include_directories(test_conversational_git PRIVATE ..)
target_link_libraries(test_conversational_git PRIVATE Qt${QT_VERSION_MAJOR}::Test)

# ── CTest 集成 ──
enable_testing()
add_test(NAME SemanticDiff COMMAND test_semantic_diff)
add_test(NAME ConflictResolver COMMAND test_conflict_resolver)
add_test(NAME ConversationalGit COMMAND test_conversational_git)
