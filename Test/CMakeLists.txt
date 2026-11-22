# Test —— S0 阶段只构建分期测试；demos/bench 默认关（未迁移）
# 测试专用 support 库（不进产品库、不安装）
add_subdirectory(support)

if(BUILD_UNIT_TESTS)
    add_subdirectory(unit)
endif()
if(BUILD_INTEGRATION_TESTS)
    add_subdirectory(integration)
endif()
