# S1 · 对象生命周期测试与结果

[最新逐项结果](S1_latest.csv) 由运行脚本按完整批次覆盖，包含失败与跳过。按槽名和 Tag 查询。环境信息及原始日志仅保留在本机 docs/testing/evidence/ 下。

依据为[对象生命周期与挂接契约](../design/object_lifecycle_contract.md)的 L1–L6、R1–R7、E1–E6。S1 验证对象、引用和回调的有效期。段重算次数归 S5，完整像素正确性归 S6–S8。测试编号跟随场景，拆文件不重新编号。

## 1. 文件清单与职责

路径相对于项目根目录。每对 .h/.cpp 的头文件只声明 QObject 测试类、私有测试槽和数据行入口，实现文件负责布置、触发、断言和清理。先在原文件内补齐断言，拆分时一次移动一组，避免重复登记。

| 代号 | 文件 | 动作和职责 | 完成检查 | 实测结果 |
|---|---|---|---|---|
| A | Test/unit/tests/lifecycle/test_widget_lifecycle.h、.cpp | 保留 TestWidgetLifecycle，集中管理挂接、换层、解绑、拒绝及旧回调隔离 | 第 3 节每个槽均可单独执行 | 已登记 13 槽 / 26 行 |
| B | Test/unit/tests/lifecycle/test_object_teardown.h、.cpp | 新增 TestObjectTeardown，集中处理 Layer、Axis、Series、Projection 和 Widget 的销毁顺序，合并 2D/3D 同构场景 | 第 4 节的必要轴和时序分别出数据行 | 已登记 16 槽 / 27 行 |
| C | Test/unit/tests/lifecycle/test_gl_host_lifecycle.h、.cpp | 新增 TestGlHostLifecycle，只验证宿主和后端资源的建立、切换及退出 | 缺 GL 只能跳过 C，不影响 A/B | 已登记 4 槽 / 4 行 |
| D | Test/unit/tests/lifecycle/lifecycle_helpers.h | 测试私有辅助头，复用范围配置与合法候选层创建，返回可观察的对象句柄 | 创建与挂接分开，不隐式修正非法 parent，不代替测试执行断言 | 已复用，创建与挂接分开 |
| E | Test/unit/CMakeLists.txt | 将 A/B/C 的头和源分别登记到 QCHART_UNIT_HEADERS、QCHART_UNIT_SOURCES，沿用 qt6_wrap_cpp | 每类只生成一份元对象代码，QChartUnitTests 链接成功 | MinGW 编译链接成功 |
| F | Test/unit/main.cpp | 包含并登记三个类，保持 -test 类选择；CPU 组在前，C 放在 GL 组 | 逐类 -functions 与本计划双向核对，无丢槽、重名或空执行 | [33 个业务槽，57 行](S1_latest.csv) |
| G | Test/support/Events.h、Pixels.h、GL.h 及对应 .cpp | 复用事件推进、抓图、上下文探测。测试工具缺口单列回 S0 | 不因等待全部夹具完工而延后可独立运行的场景 | 事件、抓图与 GL 探测已运行 |
| H | Test/unit/run_s1.ps1 | 完成一轮后覆盖最新汇总，批次日志仅在本机保存 | 按类、槽、数据行和平台定位 | [最新汇总](S1_latest.csv) |

## 2. 实施顺序与夹具约束

1. **准备。** 记录工作区版本、Qt、工具链、平台和后端。按 A/B/C 列出槽名。每次迁移后先检查 E/F，再跑该组。挂接与解绑分别使用 setLayer 和 unsetLayer，不能用删除对象替代。
2. **先走合法路径。** 除拒绝用例外，让 Layer 和必要轴都直接以目标 Widget 为 parent。确认当前层、轴集合及一次实际的相机驱动成立。独立收集测试无需挂接。每条拒绝用例只破坏一个条件。
3. **安排时序。** 标记“待帧”的行先完成有效首帧，发起更新后不推进事件，立即触发解绑或销毁。先检查访问器和列表，再处理事件并检查最终状态。截图非空仅证明可以出图。
4. **最后运行 GL。** 每个槽或危险数据行单独启动，失败后继续其他独立用例。不要解引用疑似悬垂裸指针。旧生产缺陷保留为失败，禁止用跳过或放宽断言消除失败。

**拒绝用例的共同判据 P**　合法 A 已活动。保存当前层、活动轴、相机窗口及候选 parent。非法操作后检查诊断原因、原关系与窗口未变、候选未被接管。再移动 A，确认仍能驱动轴。涉及系列时另查列表和后续收集。只检查警告或返回值不算通过。

## 3. A · 挂接与变更

| W / 契约 | 目标槽 | 前置条件与触发 | 必须观察到 | 实测结果 |
|---|---|---|---|---|
| W08 / R3 | rejectParentlessLayer | 同轴候选无 parent，另设 parent 是其他 Widget 的数据行 | 满足 P；不能自动收养或抢占 | [按槽名查询](S1_latest.csv) |
| W09 / L4 | layerReplacementDisconnectsOldView | 同轴 A → B，先后平移 A 和 B | A 不再写轴，B 能写轴；A 未销毁 | [按槽名查询](S1_latest.csv) |
| W17 / R4 | layerBoundToForeignAxes | 候选层属本宿主，只有一根轴来自其他 Widget；另测缺轴 | 满足 P；逐根替换必要轴，防止只检查 X | [按槽名查询](S1_latest.csv) |
| W18 / L4 | replaceLayerWithDifferentAxes | 同宿主下从轴组 X1/Y1 切到 X2/Y2 | B 生效，活动轴恰为 X2/Y2，旧相机不再驱动新轴 | [按槽名查询](S1_latest.csv) |
| W19 / L1–L3 | attachOnce | 无层时创建候选，选中、平移、重复选择 | 创建不抢占；首次选择生效；重复选择不复位，范围同步不重复 | [按槽名查询](S1_latest.csv) |
| W20 / L5 | unsetKeepsChildren | 有待帧时解绑两次，再修改旧相机 | 无层、无活动轴、旧回调无效；层、轴、系列仍存活且 parent 未变 | [按槽名查询](S1_latest.csv) |
| W21 / L2、L4 | reattachUsesAxisRange | 恒等投影和 Stretch，停用时将 X 改为 [500,600]，再挂接 | 新窗口采用当前轴范围，旧相机值不覆盖输入 | [按槽名查询](S1_latest.csv) |
| W22 / R1 | rejectNullArguments | 分行传空层和空系列 | 满足 P；传空层不执行解绑 | [按槽名查询](S1_latest.csv) |
| W23 / R2 | rejectIncompatibleLayer | 2D/3D 互换，另测维度相同但缺少必需分支接口 | 满足 P，诊断可区分维度和接口不兼容 | [按槽名查询](S1_latest.csv) |
| W24 / R5 | rejectIncompatibleSeries | 向合法层添加错误维度的系列 | 满足 P；成员数不变，随后修改被拒系列不触发该层收集 | [按槽名查询](S1_latest.csv) |
| W25 / R7 | rejectInvalidWindow | 候选投影产生无效窗口；对照组只有 plotArea 尚未就绪 | 前者满足 P，后者允许挂接并延后适配 | [按槽名查询](S1_latest.csv) |
| W26 / R6 | rejectStructuralReentry | 自定义系列收集时尝试换层、解绑或增删系列，另发一次普通失效 | 拒绝结构变更，当前遍历完成，普通请求下一轮仍可消费 | [按槽名查询](S1_latest.csv) |
| W27 / 绑定有效期 | ignoreStaleCallback | 留下携带旧范围的延迟写回，A → B → A 后释放回调 | 第一次挂接的写入不能覆盖第二次的状态；新回调仍生效 | [按槽名查询](S1_latest.csv) |

## 4. B · 销毁顺序和安全降级

| W / 契约 | 目标槽 | 前置条件与触发 | 必须观察到 | 实测结果 |
|---|---|---|---|---|
| W01 / E6 | widgetOwnsLayerAndAxes | 2D 父子对象建立后销毁 Widget | 层、轴、层拥有的系列弱引用全空，各 destroyed 一次 | [按槽名查询](S1_latest.csv) |
| W02 / E1 | layerDestroyedBeforeWidget | 活动层先销毁 | 当前层为空，轴仍存活，可换合法层 | [按槽名查询](S1_latest.csv) |
| W03 / E1 | layerDestroyedWithPendingPaint | 待帧时删除活动层 | 先查访问器，再处理帧；不访问旧 Scene，不自动选候选层 | [按槽名查询](S1_latest.csv) |
| W04 / E2 | axisDestroyedBeforeLayerCollect | 首次收集前删除必要轴，X/Y 分行 | 层仍可查，轴引用失效，整组活动轴为空，旧段不可用 | [按槽名查询](S1_latest.csv) |
| W05 / E2 | axisDestroyedBeforeWidgetRelayout | 先画带边框轴的层，待帧时删轴并 resize | 不再使用旧轴布局，完整新层可恢复绘制 | [按槽名查询](S1_latest.csv) |
| W06 / E4 | seriesDestroyedBeforeLayerCollect | 独立二维层，删系列后首次收集 | 系列已离开列表，归并后无该系列段 | [按槽名查询](S1_latest.csv) |
| W07 / E4 | seriesDestroyedWithPendingPaint | 确认已有段，置脏后销毁其 owner | 成员立即移除，下一帧旧段消失，其余系列保留 | [按槽名查询](S1_latest.csv) |
| W10 / 投影借用 | projectionReplacedWithPendingPaint | CPU 待帧时换投影，GL 变体见 C 组 | 只用新投影准备下一帧，旧引用不再被访问 | [按槽名查询](S1_latest.csv) |
| W12 / E6 | widget3DOwnsLayerAndAxes | 三维层和三轴随宿主退出 | 全部弱引用清空，销毁通知各一次 | [按槽名查询](S1_latest.csv) |
| W13 / E1 | widget3DLayerDestroyedBeforeWidget | 三维层提前销毁 | 通用和类型化访问器同时为空，再检查重绘与恢复 | [按槽名查询](S1_latest.csv) |
| W14 / E4 | widget3DSeriesDestroyedBeforeCollect | 独立三维层，先删系列再收集 | 先查列表为空，再查无残段 | [按槽名查询](S1_latest.csv) |
| W28 / E2 | axis3DDestroyed | X/Y/Z 分行，分别在首帧前、已有待帧时删除 | 三维层及辅助轴引用失效，停止收集与交互，允许换层恢复 | [按槽名查询](S1_latest.csv) |
| W29 / E3 | inactiveObjectsDestroyed | 删除非活动层、其独用轴或两层共享轴 | 前两种不影响活动层，共享必要轴触发 E2 | [按槽名查询](S1_latest.csv) |
| W30 / E5 | reparentWhileAttached | 分别迁移活动层和其必要轴，再触发下一次使用 | 解除挂接并诊断，不抢回、不误删 | [按槽名查询](S1_latest.csv) |
| W31 / L3、L6 | seriesMembership | 重复加入、移除、重复移除，分别用层子对象和外部系列 | 只加入一次，移除不销毁或改 parent，旧更新不再触发收集 | [按槽名查询](S1_latest.csv) |
| W32 / E6 | externalSeriesSurvivesWidget | 外部系列加入合法层，销毁 Widget 后修改系列 | 系列仍存活，可继续使用，无旧回调 | [按槽名查询](S1_latest.csv) |

## 5. C · GL 宿主

| W / 契约 | 目标槽 | 前置条件与触发 | 必须观察到 | 实测结果 |
|---|---|---|---|---|
| W10 GL 变体 / 投影借用 | projectionReplacedWithPendingGLFrame | GL 待帧时换投影 | 只使用新投影，结果单列在 W10 下 | [按槽名查询](S1_latest.csv) |
| W11 / E6 | glHostDestroyedWithWidget | 支持 GL 的平台成功建立宿主和首帧，待帧时销毁 Widget | 宿主失效，不再调度，无上下文释放错误 | [按槽名查询](S1_latest.csv) |
| W15 / E6 | parentAndMemberDoubleOwnership | 保存宿主 parent、弱引用和外部销毁计数器，再销毁 Widget | parent 正确，弱引用为空，destroyed 恰好一次 | [按槽名查询](S1_latest.csv) |
| W33 / 后端资源 | switchBackendWithPendingFrame | CPU → GL → CPU → GL，切换时挂起帧，最后销毁 Widget | 退役宿主不能再驱动绘制，活动层不丢失，各宿主仅销毁一次 | [按槽名查询](S1_latest.csv) |

W16 保留为历史文档边界，不安排可执行槽。不要通过让 parent 先销毁仍在栈上的子对象来制造未定义行为。W08 专测宿主准入，W32 承接外部对象存活场景。W17 和 W18 分开验证跨宿主拒绝与同宿主换轴。

## 6. 复跑与解释

在项目根目录使用已配置的 MinGW 构建树和匹配 Qt 的 PowerShell 环境。本次为 Qt 6.11.0、GCC 13.1.0、Windows。A/B 使用 offscreen，C 使用 windows 并实际读取 GL 帧缓冲。每次使用新批次目录，保留旧证据。

```powershell
$env:QT_QPA_FONTDIR = "$env:SystemRoot\Fonts"
cmake --build build-mingw --target QChartUnitTests -j 4
if ($LASTEXITCODE) { throw 'Build failed' }
& ./Test/unit/run_s1.ps1 -Build build-mingw
```

[运行脚本](../../Test/unit/run_s1.ps1)用 -datatags 枚举三个类，逐行启动独立进程，任何非 PASS 都返回非零。复跑后核对槽清单与表格，在本地批次目录排查失败断言。不能用缺日志、未登记或跳过代替通过。

- W22 同时检查空参数诊断与原状态。W26 在轴收集阶段尝试改变系列列表，在系列收集阶段尝试换层、解绑和重复置脏。
- W27 只从工作线程发出一次旧 viewChanged。主线程在派发前切换 A → B → A，检查旧值不能覆盖新的 500～600 窗口。
- 本轮验证使用 Qt 6.11.0 和 MinGW。未运行 MSVC 或 ASan，不能据此判定不存在内存泄漏。
