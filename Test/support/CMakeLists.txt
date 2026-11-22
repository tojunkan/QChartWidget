# Test/support —— 测试专用静态库（不进产品库、不安装）
add_library(QChartTestSupport STATIC
    Assertions.cpp
    Artifacts.cpp
    DataGenerators.cpp
    Events.cpp
    Fixtures.cpp
    GL.cpp
    Observation.cpp
    Pixels.cpp
    ProbeRenderer.cpp
)
set_target_properties(QChartTestSupport PROPERTIES AUTOMOC OFF)

target_include_directories(QChartTestSupport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(QChartTestSupport PUBLIC
    QChartWidget::QChartWidget
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGL
    Qt6::OpenGLWidgets
)
