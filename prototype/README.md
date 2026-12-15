# 无轴绘制原型

在已配置 Qt 6 和对应 C++ 工具链的终端中，从项目根目录运行：

```powershell
cmake -S . -B build-prototype -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-prototype
ctest --test-dir build-prototype --output-on-failure
./build-prototype/ChartPrototype.exe --demo --gl
```

最后一条命令保留两个交互窗口。左侧示例使用平面经纬度，球面示例使用同一组模拟坐标的第三分量作为半径。省略 `--gl` 可让两个窗口都使用 QPainter。二维视图支持拖动和滚轮缩放，三维视图支持左键旋转、右键平移和滚轮缩放。

## 让普通折线读取视窗参数

运行 `./build-prototype/GridDemo.exe`，加 `--gl` 切换到 OpenGL。拖动平移，滚轮缩放。蓝色网格和红色曲线都是 `QLineSeries`。网格按当前可见范围和绘图区尺寸选取间隔，红线继续使用固定采样。完整例子见 [grid.cpp](grid.cpp)。

```cpp
const auto* p = layer->parameters();
grid.setDataProvider([p] { return gridPoints(*p); }, p);
QObject::connect(p, &QChartParameters::dataBoundsChanged, &grid, &QLineSeries::invalidateData);
QObject::connect(p, &QChartParameters::plotAreaChanged, &grid, &QLineSeries::invalidateData);
```

### 参数从哪里读

[QChartParameters](../include/scene/QChartParameters.h) 只提供实时查询和变更通知。Camera 和 Projection 仍负责计算。参数对象与提供它的 Widget 或 Layer 同寿命，投影指针只在当前挂接及投影有效期内借用。

| 入口 | 切层后的行为 |
| --- | --- |
| `widget->parameters()` | 跟随当前层。空挂时仍可读绘图区和投影，视窗和 Numeric 范围无效。 |
| `layer->parameters()` | 始终读取这一层的 Camera。卸下后保留视窗，投影为空，绘图区和 Numeric 范围无效。 |

二维用 `viewRect()` 和 `dataBounds()`，三维用 `viewCube()` 和 `dataBounds3D()`。跨维度查询返回无效值。绘图区以 Widget 的逻辑像素表示。变化信号表示应重新读取，反算后的范围有可能相同。

### 数据何时更新

1. 给 `QXYSeries` 或 `QChartSeries3D` 提供返回 `QVector<QVector3D>` 的函数，给 `QBarSeries` 提供返回 `QVector<QRectF>` 的函数。曲面仍须事先确定行列数。第二个参数可指定同线程的生命周期对象，销毁时取消取数并清空数据。省略时由调用者保证捕获对象存活。
2. 调用者显式连接依赖信号。换用不同数据源时也要断开自己建立的旧连接。`invalidateData()` 合并尚未消费的请求，在下一次读取数据或 `snapshot()` 时同步取数。取数期间再次失效会留到下一次读取。只改样式会重新生成图元，沿用已有数据。
3. 取数函数只读输入，返回值写入缓存时不再发出 `dataChanged()`。请勿在回调中修改作为输入的 Camera、请求重绘或用网格反向自动取景，否则可能产生反馈循环。
4. 提供函数期间拒绝逐点修改。`clear()`、`setPoints()` 或 `setGrid()` 会解除绑定，恢复手动数据。每个 Series 只有一份数据及图元缓存。共用同一条 Series 会共用同一来源，需要跟随各自视窗的网格请分别创建。

### 如何复核

[providers.cpp](providers.cpp) 检查切层、切换投影、源对象销毁、回调重入、取数缓存和手动数据切换。`grid_cpu` 和 `grid_gl` 使用同一个示例检查图像、取数次数、静态曲线缓存和空闲绘制。用 `--check --capture` 可在当前工作目录保存首帧 `grid.png` 并运行检查。

## 真实海岸线

在上述 MinGW 构建完成后，运行 `./prototype/run_coastline.ps1 -Data '原始数据目录'`。QPainter 平面图支持平移缩放，OpenGL 球面图支持拖动旋转。两者共用一条折线系列。可选 `-Inland` 叠加 Level 2–4，`-Grounding` 改用 Antarctica_G。

数据目录需包含 GSHHS_c_ 前缀的 Africa、Eurasia、Australia、NAmerica、SAmerica、Antarctica 和 Level_1 原始 txt。读取经度、纬度，校验每条记录的点数，在 ±180° 插值断开。处理版的列顺序和分段格式不同，本示例不使用。球体使用单独的曲面系列遮挡背面。

直接调用 `CoastlineDemo.exe <目录> --capture <输出目录>` 可保存两张 PNG 和统计信息后退出。可选参数为 `--inland` 和 `--grounding`。

## 设计取舍

- 两种 Widget 都从空窗口开始。创建对应的 Layer 并显式调用 `setLayer()`，随后可以通过 Layer 的 `fitToNumericBounds()` 取景。Layer 只在挂接期间借用投影，空闲时仍保留 Camera。
- 在 GUI 线程内使用 Series。注册不会改动 parent。要让同一内容在任意窗口关闭后仍然可用，由窗口以外的对象管理其寿命。
- `snapshot()` 按值返回 Qt 隐式共享的图元和文字容器。一次翻译完成后，下一次读取复用缓存。Renderer 在工作副本上写入变换和裁剪结果，因此仍有每帧的工作内存和变换成本。
- 数值点使用 `QVector3D`，二维折线和散点也允许保留半径。是否支持某维度由 Series 声明。坐标语义由调用者和投影约定，接口不自动推断单位。
- `pipeline_cpu` 使用离屏平台。Windows 的 `pipeline_gl` 需要可用的桌面和 OpenGL 上下文，直接检查 GL 帧缓冲。两个入口都使用合成数据。

此分支的默认构建包含库和独立原型。只构建库可传入 `-DBUILD_PROTOTYPE=OFF`。原 Axis 源码、测试及演示留在原目录，未接入本次构建。
