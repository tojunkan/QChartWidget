# Test/unit —— S0 support 自测、冒烟及 S1 生命周期
# 旧测试文件保留在磁盘，但暂不登记；随 S1+ 逐片重写后再加回。
find_package(Qt6 6.2 REQUIRED COMPONENTS Test)

set(QCHART_UNIT_HEADERS
    tests/test_test_support_assertions.h
    tests/test_test_support_pixels.h
    tests/test_test_support_events_observation.h
    tests/test_test_support_fixtures_data_probe.h
    tests/test_widget_smoke.h
    tests/lifecycle/test_widget_lifecycle.h
    tests/lifecycle/test_object_teardown.h
    tests/lifecycle/test_gl_host_lifecycle.h
    tests/test_test_support_gl.h
)

set(QCHART_UNIT_SOURCES
    main.cpp
    tests/test_test_support_assertions.cpp
    tests/test_test_support_pixels.cpp
    tests/test_test_support_events_observation.cpp
    tests/test_test_support_fixtures_data_probe.cpp
    tests/test_widget_smoke.cpp
    tests/lifecycle/test_widget_lifecycle.cpp
    tests/lifecycle/test_object_teardown.cpp
    tests/lifecycle/test_gl_host_lifecycle.cpp
    tests/test_test_support_gl.cpp
)

qt6_wrap_cpp(QCHART_UNIT_MOCS ${QCHART_UNIT_HEADERS})

add_executable(QChartUnitTests ${QCHART_UNIT_SOURCES} ${QCHART_UNIT_MOCS})
set_target_properties(QChartUnitTests PROPERTIES AUTOMOC OFF)
target_include_directories(QChartUnitTests PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/Test/unit/tests
)
target_link_libraries(QChartUnitTests PRIVATE
    QChartWidget::QChartWidget
    QChartTestSupport
    Qt6::Test
)

add_test(NAME QChartUnitTests COMMAND QChartUnitTests -maxwarnings 0)
if(WIN32)
    set_tests_properties(QChartUnitTests PROPERTIES
        ENVIRONMENT "PATH=${CMAKE_PREFIX_PATH}/bin;$ENV{PATH}"
    )
else()
    set_tests_properties(QChartUnitTests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()
