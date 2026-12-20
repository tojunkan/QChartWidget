# Test/unit — drawing core contract tests.
find_package(Qt6 6.2 REQUIRED COMPONENTS Test)

set(QCHART_UNIT_HEADERS
    tests/configuration/test_configuration_read.h
    tests/configuration/test_configuration_requests.h
    tests/configuration/test_configuration_commit.h
    tests/configuration/test_configuration_changes.h
    tests/configuration/test_configuration_extensions.h
    tests/lifecycle/test_widget_lifecycle.h
    tests/lifecycle/test_object_teardown.h
    tests/lifecycle/test_gl_host_lifecycle.h
    tests/test_grid_series.h
    tests/test_support_data_probe.h
    tests/test_test_support_gl.h
)

set(QCHART_UNIT_SOURCES
    tests/configuration/configuration_helpers.h
    tests/configuration/test_configuration_read.cpp
    tests/configuration/test_configuration_requests.cpp
    tests/configuration/test_configuration_commit.cpp
    tests/configuration/test_configuration_changes.cpp
    tests/configuration/test_configuration_extensions.cpp
    main.cpp
    tests/lifecycle/test_widget_lifecycle.cpp
    tests/lifecycle/test_object_teardown.cpp
    tests/lifecycle/test_gl_host_lifecycle.cpp
    tests/test_grid_series.cpp
    tests/test_support_data_probe.cpp
    tests/test_test_support_gl.cpp
)

qt6_wrap_cpp(QCHART_UNIT_MOCS ${QCHART_UNIT_HEADERS})

add_executable(QChartUnitTests ${QCHART_UNIT_SOURCES} ${QCHART_UNIT_MOCS})
set_target_properties(QChartUnitTests PROPERTIES AUTOMOC OFF)
target_include_directories(QChartUnitTests PRIVATE
    ${CMAKE_SOURCE_DIR}/Test/unit/tests
)
target_link_libraries(QChartUnitTests PRIVATE
    QChartWidget::QChartWidget
    QChartTestSupport
    Qt6::Test
)

add_test(NAME QChartUnitTests COMMAND QChartUnitTests -maxwarnings 0)
if(WIN32)
    string(REPLACE ";" "\\;" test_path "$ENV{PATH}")
    set_tests_properties(QChartUnitTests PROPERTIES
        ENVIRONMENT "PATH=$<TARGET_FILE_DIR:Qt6::Core>\\;${test_path};QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
    )
else()
    set_tests_properties(QChartUnitTests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()
