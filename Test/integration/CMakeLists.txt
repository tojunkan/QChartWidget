# Test/integration —— S0 占位入口；S5 起接入真实集成测试类
find_package(Qt6 6.2 REQUIRED COMPONENTS Test)

add_executable(QChartIntegrationTests main.cpp)
set_target_properties(QChartIntegrationTests PROPERTIES AUTOMOC OFF)
target_link_libraries(QChartIntegrationTests PRIVATE
    QChartWidget::QChartWidget
    QChartTestSupport
)

add_test(NAME QChartIntegrationTests COMMAND QChartIntegrationTests)
if(WIN32)
    set_tests_properties(QChartIntegrationTests PROPERTIES
        ENVIRONMENT "PATH=${CMAKE_PREFIX_PATH}/bin;$ENV{PATH}"
    )
else()
    set_tests_properties(QChartIntegrationTests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()
