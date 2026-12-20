cmake_minimum_required(VERSION 3.21)
project(QChartWidget VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Svg OpenGL OpenGLWidgets)

# ---- 测试注册 ----
enable_testing()

set(QCHART_SOURCES

    src/cameras/QChartCamera.cpp
    src/renderers/QChartRenderer.cpp
    src/renderers/QPainterChartRenderer.cpp
    src/renderers/QOpenGLChartRenderer.cpp
    src/renderers/QChartGL.cpp
    src/widgets/GlPlotWidget.h
    src/widgets/GlPlotWidget.cpp
    src/widgets/QChartAbstractWidget.cpp
    src/layouts/QChartPlotAreaLayout.cpp
    src/widgets/QChartWidget.cpp
    src/widgets/QChartWidget3D.cpp
    src/cameras/QChartCamera3D.cpp

    src/layers/QChartAbstractLayer.cpp
    src/layers/2d/QChartLayer.cpp
    src/layers/3d/QChartLayer3D.cpp

    src/projection/QInterpolatedProjection.cpp

    src/series/QChartAbstractSeries.cpp
    src/series/QPointSeries.cpp
    src/series/QScatterSeries.cpp
    src/series/QLineSeries.cpp
    src/series/QPolygonSeries.cpp
    src/series/QBarSeries.cpp
    src/series/QGridSeries.cpp
    src/series/QChartSurfaceSeries.cpp
)

# 库头文件（AUTOMOC 需要：含 Q_OBJECT 的类经此入 moc 扫描）
set(QCHART_HEADERS

    include/cameras/QChartAbstractCamera.h
    include/cameras/QChartCamera.h
    include/cameras/QChartCamera3D.h
    include/scene/QChartPrimitive.h
    include/scene/QChartScene.h
    include/cameras/CameraConfiguration.h
    include/widgets/WidgetConfiguration.h
    include/layers/LayerConfiguration.h
    include/utils/ConfigurationState.h
    include/utils/ConfigurationExtensions.h
    include/scene/ChartConfiguration.h
    include/scene/QChartSegment.h
    include/scene/QChartTextLabel.h
    include/renderers/QChartRenderer.h
    include/renderers/QPainterChartRenderer.h
    include/renderers/QOpenGLChartRenderer.h
    include/renderers/QChartGL.h
    include/widgets/QChartAbstractWidget.h
    include/layouts/QChartPlotAreaLayout.h
    include/widgets/QChartWidget.h
    include/widgets/QChartWidget3D.h
    include/layers/QChartAbstractLayer.h
    include/layers/2d/QChartLayer.h
    include/layers/3d/QChartLayer3D.h
    include/projection/QChartAbstractProjection.h
    include/projection/2d/QChartProjection.h
    include/projection/2d/QCartesianProjection.h
    include/projection/2d/QPolarProjection.h
    include/projection/2d/QFunctionalProjection.h
    include/projection/QInterpolatedProjection.h
    include/utils/QChartMath.h
    include/utils/QCube.h
    include/utils/QChartDebug.h
    include/utils/QDataPoint.h
    include/utils/QDataPoint3D.h
    include/utils/QDataRect.h
    include/utils/ProjectionToolKit.h
    include/utils/ChartDimension.h
    include/series/QChartAbstractSeries.h
    include/series/QChartSeries.h
    include/series/QPointSeries.h
    include/series/QScatterSeries.h
    include/series/QLineSeries.h
    include/series/QPolygonSeries.h
    include/series/QBarSeries.h
    src/series/QGridSeries.h
    include/series/QChartSurfaceSeries.h
)

# ---- 库目标（moc 唯一持有者，红线不变）----
add_library(QChartWidget STATIC ${QCHART_SOURCES} ${QCHART_HEADERS})
add_library(QChartWidget::QChartWidget ALIAS QChartWidget)

target_include_directories(QChartWidget PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/widgets
    ${CMAKE_CURRENT_SOURCE_DIR}/include/layouts
    ${CMAKE_CURRENT_SOURCE_DIR}/include/cameras
    ${CMAKE_CURRENT_SOURCE_DIR}/include/renderers
    ${CMAKE_CURRENT_SOURCE_DIR}/include/scene
    ${CMAKE_CURRENT_SOURCE_DIR}/include/hittest
    ${CMAKE_CURRENT_SOURCE_DIR}/include/legend
    ${CMAKE_CURRENT_SOURCE_DIR}/include/theme

    ${CMAKE_CURRENT_SOURCE_DIR}/include/layers
    ${CMAKE_CURRENT_SOURCE_DIR}/include/layers/2d
    ${CMAKE_CURRENT_SOURCE_DIR}/include/layers/3d
    ${CMAKE_CURRENT_SOURCE_DIR}/include/projection
    ${CMAKE_CURRENT_SOURCE_DIR}/include/projection/2d
    ${CMAKE_CURRENT_SOURCE_DIR}/include/projection/3d
    ${CMAKE_CURRENT_SOURCE_DIR}/include/series
    ${CMAKE_CURRENT_SOURCE_DIR}/include/utils
)
target_link_libraries(QChartWidget PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::OpenGL Qt6::OpenGLWidgets)

set_target_properties(QChartWidget PROPERTIES AUTOMOC ON)

option(BUILD_PROTOTYPE "Build the independent pipeline probe" ON)
if(BUILD_PROTOTYPE)
    add_executable(ChartPrototype prototype/main.cpp)
    target_link_libraries(ChartPrototype PRIVATE QChartWidget)
    add_executable(CoastlineDemo prototype/coastline.cpp)
    target_link_libraries(CoastlineDemo PRIVATE QChartWidget)
    add_executable(GridDemo prototype/grid.cpp)
    target_link_libraries(GridDemo PRIVATE QChartWidget)
    add_executable(ProviderProbe prototype/providers.cpp)
    target_link_libraries(ProviderProbe PRIVATE QChartWidget)
    add_test(NAME providers COMMAND ProviderProbe -platform offscreen)
    add_test(NAME grid_cpu COMMAND GridDemo -platform offscreen --check)
    add_test(NAME pipeline_cpu COMMAND ChartPrototype -platform offscreen)
    if(WIN32)
        # All four programs share a runtime directory. Deploy once to avoid
        # parallel POST_BUILD commands writing the same DLLs and plugins.
        get_target_property(qt_qmake Qt6::qmake IMPORTED_LOCATION)
        get_filename_component(qt_bin "${qt_qmake}" DIRECTORY)
        find_program(qt_deploy_tool windeployqt HINTS "${qt_bin}" NO_DEFAULT_PATH NO_CACHE REQUIRED)
        get_filename_component(compiler_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
        set(deploy_stamp "${CMAKE_CURRENT_BINARY_DIR}/deploy-$<CONFIG>.stamp")
        add_custom_command(OUTPUT "${deploy_stamp}"
            COMMAND "${CMAKE_COMMAND}" -E env "PATH=${qt_bin};${compiler_bin};$ENV{PATH}"
                "${qt_deploy_tool}" --compiler-runtime --no-translations
                --dir "$<TARGET_FILE_DIR:GridDemo>"
                "$<TARGET_FILE:GridDemo>" "$<TARGET_FILE:ChartPrototype>"
                "$<TARGET_FILE:CoastlineDemo>" "$<TARGET_FILE:ProviderProbe>"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin>"
                "$<TARGET_FILE_DIR:GridDemo>/platforms/"
            COMMAND "${CMAKE_COMMAND}" -E touch "${deploy_stamp}"
            DEPENDS GridDemo ChartPrototype CoastlineDemo ProviderProbe
            COMMENT "Deploying Qt runtime for prototype programs"
            VERBATIM)
        add_custom_target(deploy_prototypes ALL DEPENDS "${deploy_stamp}")
        add_test(NAME pipeline_gl COMMAND ChartPrototype -platform windows --gl)
        add_test(NAME grid_gl COMMAND GridDemo -platform windows --gl --check)
        set_tests_properties(grid_gl pipeline_gl PROPERTIES ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    endif()
    set_tests_properties(providers grid_cpu pipeline_cpu PROPERTIES ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
endif()

option(BUILD_UNIT_TESTS "Build lifecycle unit tests" ON)
if(BUILD_UNIT_TESTS)
    add_subdirectory(Test/support)
    add_subdirectory(Test/unit)
endif()
