# S1 · 对象生命周期测试与结果

**最近一次验收** · c575777 + S2 平级配置工作区 · Windows 11 x64，Qt 6.11.0，MinGW GCC 13.1.0。三个类共 39 个业务槽、60 行，分组与逐行独立进程复跑均为 60 通过、0 失败、0 跳过。排除 initTestCase 和 cleanupTestCase。另有 5 行 TestGridSeries 通过，不计入 S1。结果表示当前断言的运行情况，不等同于内存检查器结论。

依据为[对象生命周期与挂接契约](../design/object_lifecycle_contract.md)的 L1–L6、R1–R3、R5–R7、E1、E3–E6。S1 验证对象、引用和回调的有效期。配置时序归 [S2](S2_configuration.md)，段重算次数归 S6，完整像素正确性归 S7–S9。测试编号跟随场景，拆文件不重新编号。

## 1. 文件清单与职责

路径相对于项目根目录。每对 .h/.cpp 的头文件只声明 QObject 测试类、私有测试槽和数据行入口，实现文件负责布置、触发、断言和清理。先在原文件内补齐断言，拆分时一次移动一组，避免重复登记。

| 代号 | 文件 | 动作和职责 | 完成检查 | 实测结果 |
|---|---|---|---|---|
| A | Test/unit/tests/lifecycle/test_widget_lifecycle.h、.cpp | 保留 TestWidgetLifecycle，验证挂接、拒绝、参数来源、共享注册、网格与换源 | 第 3 节每个槽均可单独执行 | 17 槽，32/32 通过 |
| B | Test/unit/tests/lifecycle/test_object_teardown.h、.cpp | 新增 TestObjectTeardown，集中处理 Layer、配置快照、数据源、共享 Series、Projection 和 Widget 的销毁顺序，合并 2D/3D 同构场景 | 第 4 节的维度和销毁时序分别出数据行 | 18 槽，24/24 通过 |
| C | Test/unit/tests/lifecycle/test_gl_host_lifecycle.h、.cpp | 新增 TestGlHostLifecycle，只验证宿主和后端资源的建立、切换及退出 | 缺 GL 只能跳过 C，不影响 A/B | 4 槽，4/4 通过 |
| D | Test/unit/tests/lifecycle/lifecycle_helpers.h、Test/support/LayerAccess.h | 测试私有辅助头，复用范围配置与合法候选层创建，通过只读入口观察私有网格和收集批次 | 创建与挂接分开，不隐式修正非法 parent，不代替测试执行断言 | 已用于分组和独立复跑 |
| E | Test/unit/CMakeLists.txt | 将 A/B/C 的头和源分别登记到 QCHART_UNIT_HEADERS、QCHART_UNIT_SOURCES，沿用 qt6_wrap_cpp | 每类只生成一份元对象代码，QChartUnitTests 链接成功 | 编译及链接通过 |
| F | Test/unit/main.cpp | 包含并登记三个类，保持 -test 类选择；CPU 组在前，C 放在 GL 组 | 逐类 -functions 与本计划双向核对，无丢槽、重名或空执行 | S1 三类 39 槽与计划一致 |
| G | Test/support/Events.h、Pixels.h、GL.h 及对应 .cpp | 复用事件推进、抓图、上下文探测。测试工具缺口单列回 S0 | 不因等待全部夹具完工而延后可独立运行的场景 | 实际 GL 上下文和帧缓冲验证通过 |

## 2. 实施顺序与夹具约束

1. **准备。** 记录工作区版本、Qt、工具链、平台和后端。按 A/B/C 列出槽名。每次迁移后先检查 E/F，再跑该组。挂接与解绑分别使用 setLayer 和 unsetLayer，不能用删除对象替代。
2. **先走合法路径。** 除拒绝用例外，让 Layer 直接以目标 Widget 为 parent，显式注册外部 Series。确认活动层、成员顺序和相机变更通知。独立 Series 快照测试无需挂接。每条拒绝用例只破坏一个条件。
3. **安排时序。** 标记“待帧”的行先完成有效首帧，发起更新后不推进事件，立即触发解绑或销毁。先检查访问器和列表，再处理事件并检查最终状态。截图非空仅证明可以出图。
4. **最后运行 GL。** 每个槽或危险数据行单独启动，失败后继续其他独立用例。不要解引用疑似悬垂裸指针。旧生产缺陷保留为失败，禁止用跳过或放宽断言消除失败。

**拒绝用例的共同判据 P**　合法 A 已活动。保存当前层、投影、相机窗口、有序成员及候选 parent。非法操作后检查拒绝结果、原关系与窗口未变、候选未被接管。再移动 A，确认窗口参数仍跟随 A。涉及系列时另查列表和后续收集。只检查警告或返回值不算通过。

## 3. A · 挂接与变更

| W / 契约 | 目标槽 | 前置条件与触发 | 必须观察到 | 实测结果 |
|---|---|---|---|---|
| W08 / R3 | rejectParentlessLayer | 候选层无 parent，另设 parent 是其他 Widget 的数据行 | 满足 P；不能自动收养或抢占 | 2/2 通过 |
| W09 / L4 | layerReplacementDisconnectsOldView | 同宿主 A → B，先后平移 A 和 B | 窗口只跟随 B，A 的修改留在 Pending，A 未销毁 | 1/1 通过 |
| W19 / L1–L3 | attachOnce | 无层时创建候选，选中、平移、重复选择 | 创建不抢占；首次选择生效；重复选择不复位，范围同步不重复 | 1/1 通过 |
| W20 / L5 | unsetKeepsChildren | 有待帧时解绑两次，再修改旧相机 | 窗口视窗无效、旧回调无效；层、网格、外部系列仍存活且 parent 未变 | 1/1 通过 |
| W22 / R1 | rejectNullArguments | 分行传空层和空系列 | 满足 P；传空层不执行解绑 | 2/2 通过 |
| W23 / R2 | rejectIncompatibleLayer | 候选层的 parent 为目标窗口，分别测 `3d-into-2d` 和 `2d-into-3d` | 满足 P，原活动层保持不变且无切层通知 | 2/2 通过 |
| W24 / R5 | rejectIncompatibleSeries | 曲面已加入三维层，尝试再加入二维层；另测自定义仅支持二维的系列加入三维层 | 满足 P；拒绝前不取数，修改后仅原层接收通知，目标层无新增订阅 | 1/1 通过 |
| W25 / R7 | rejectInvalidWindow | 候选投影产生无效窗口；对照组只有 plotArea 尚未就绪 | 两者都允许挂接。前者范围不可用，后者延后适配 | 2/2 通过 |
| W26 / R6 | rejectStructuralReentry | 自定义系列收集时尝试换层、解绑或增删系列，另发一次普通失效 | 换层和解绑留到下一轮，增删系列被拒绝，当前遍历完成，普通失效保留 | 5/5 通过 |
| W27 / 绑定有效期 | ignoreStaleCallback | 排入受挂接代次保护的回调，A → B → A 后释放回调 | 第一次挂接的写入不能覆盖第二次的状态；新回调仍生效 | 1/1 通过 |
| W34 / L1 | emptyWidget | 二维、三维分别构造，空挂绘制并退出 | 无活动层，窗口参数可查，视窗无效，无隐式建层 | 2/2 通过 |
| W36 / R7 | rejectProjection | 分别以不兼容投影挂层、为活动层换入不兼容投影 | 满足 P，旧投影仍可用，未发布成功通知 | 1/1 通过 |
| W37 / L4、L5 | parameterScope | A、B 设置不同视窗，切层、解绑、重挂 A | 窗口跟随活动层；A 卸下后保留自己的视窗，绘图区和范围无效，重挂后恢复 | 1/1 通过 |
| W38 / L3、L6 | shareAcrossDimensions | 默认能力系列和海岸线分别先后加入二维、三维层，交换加入顺序，移除一处 | 两处均接受，原始第三分量不变，余下层继续接收更新 | 4/4 通过 |
| W39 / L6 | clearKeepsGrid | 启用自有网格并注册外部系列，清空两次，解绑再挂接 | 外部列表为空，网格身份和配置不变，重新收集只含网格 | 1/1 通过 |
| W40 / 供应关系 | replaceProvider | 从来源 A 改到 B，撤销手动旧连接，销毁 A，再清空或整体写入 | B 仍能取数；切回手动后销毁 B 不清除手动值 | 1/1 通过 |
| W41 / R6 | providerReentry | 取数时尝试解绑、删除成员或换层，另一次在回调内替换数据源 | 收集期间结构不变；旧返回值不能覆盖新来源，下次读取可用 | 4/4 通过 |

## 4. B · 销毁顺序和安全降级

| W / 契约 | 目标槽 | 前置条件与触发 | 必须观察到 | 实测结果 |
|---|---|---|---|---|
| W01 / E6 | widgetOwnsLayerAndGrid | 2D 父子对象建立后销毁 Widget | 层和网格各销毁一次，保存的配置快照仍可读 | 1/1 通过 |
| W02 / E1 | layerDestroyedBeforeWidget | 活动层先销毁 | 当前层为空，外部系列仍存活，可换合法层 | 1/1 通过 |
| W03 / E1 | layerDestroyedWithPendingPaint | 待帧时删除活动层 | 先查访问器，再处理帧；不访问旧 Scene，不自动选候选层 | 1/1 通过 |
| W06 / E4 | seriesDestroyedBeforeLayerCollect | 独立二维层，删系列后首次收集 | 系列已离开列表，归并后无该系列段 | 1/1 通过 |
| W07 / E4 | seriesDestroyedWithPendingPaint | 确认已有段，置脏后销毁其 owner | 成员立即移除，下一帧旧段消失，其余系列保留 | 1/1 通过 |
| W10 / 投影借用 | projectionReplacedWithPendingPaint | CPU 待帧时换投影，GL 变体见 C 组 | 只用新投影准备下一帧，旧引用不再被访问 | 1/1 通过 |
| W12 / E6 | widget3DOwnsLayerAndGrid | 三维层及自有网格随宿主退出 | 层和网格弱引用清空，销毁通知各一次，配置快照仍可读 | 1/1 通过 |
| W13 / E1 | widget3DLayerDestroyedBeforeWidget | 三维层提前销毁 | 通用和类型化访问器同时为空，再检查重绘与恢复 | 1/1 通过 |
| W14 / E4 | widget3DSeriesDestroyedBeforeCollect | 独立三维层，先删系列再收集 | 先查列表为空，再查无残段 | 1/1 通过 |
| W29 / E3 | inactiveObjectsDestroyed | 删除非活动层，其外部系列也注册在活动层 | 活动层及共享系列继续工作，旧层失效 | 1/1 通过 |
| W30 / E5 | reparentWhileAttached | 外部迁移活动层的 parent，再触发下一次使用 | 解除挂接并诊断，不抢回、不误删 | 1/1 通过 |
| W31 / L3、L6 | seriesMembership | 重复加入、移除、重复移除，分别用层子对象和外部系列 | 只加入一次，移除不销毁或改 parent，旧更新不再触发收集 | 2/2 通过 |
| W32 / E6 | externalSeriesSurvivesWidget | 外部系列加入合法层，销毁 Widget 后修改系列 | 系列仍存活，可继续使用，无旧回调 | 1/1 通过 |
| W42 / E4 | destroySharedSeries | 两窗共享 S，待帧时删除 S；另测 S 以其中一层为 parent，销毁该层 | 存活层均撤销 S，旧快照不能访问失效 owner，其他成员继续绘制 | 2/2 通过 |
| W43 / E6 | closeOneConsumer | 两窗共享外部 S，分别先关闭二维或三维窗口，再修改 S | 仅存活窗口收到更新并完成绘制，关闭两窗后 S 仍可独立读取 | 1/1 通过 |
| W44 / 供应关系 | destroyProviderContext | 首次读取前、已有缓存且待帧时、取数中分别销毁上下文 | 函数解除、数据清空，进行中的结果丢弃，Series 仍注册且能换源 | 3/3 通过 |
| W45 / E1、E6 | destroyParameterOwner | 外部 S 以层或窗口为取数上下文，销毁提供者，另一窗口继续消费 S | 上下文弱引用为空，S 不再读取失效来源，另一窗口清除旧内容 | 2/2 通过 |
| W46 / E4 | destroyDuringCollection | 自定义系列在收集时销毁尚未遍历的成员；另测供应函数销毁自身系列 | 不再访问失效对象，不提交其批次，其余成员可继续收集 | 2/2 通过 |

## 5. C · GL 宿主

| W / 契约 | 目标槽 | 前置条件与触发 | 必须观察到 | 实测结果 |
|---|---|---|---|---|
| W10 GL 变体 / 投影借用 | projectionReplacedWithPendingGLFrame | GL 待帧时换投影 | 只使用新投影，结果单列在 W10 下 | 1/1 通过 |
| W11 / E6 | glHostDestroyedWithWidget | 支持 GL 的平台成功建立宿主和首帧，待帧时销毁 Widget | 宿主失效，不再调度，无上下文释放错误 | 1/1 通过 |
| W15 / E6 | parentAndMemberDoubleOwnership | 保存宿主 parent、弱引用和外部销毁计数器，再销毁 Widget | parent 正确，弱引用为空，destroyed 恰好一次 | 1/1 通过 |
| W33 / 后端资源 | switchBackendWithPendingFrame | CPU → GL → CPU → GL，切换时挂起帧，最后销毁 Widget | 退役宿主不能再驱动绘制，活动层不丢失，各宿主仅销毁一次 | 1/1 通过 |

W04、W05、W17、W18、W21、W28 保留为旧轴依赖场景的历史编号。W35 随 R4、E2 撤销，参数来源由 W37 验证，投影兼容由 W36 验证。W16 不安排可执行槽，禁止构造父对象先销毁栈上子对象的未定义行为。

## 6. 复跑与解释

以下命令从项目根目录运行，使用已配置的 MinGW 构建树与对应 Qt 工具链。实验程序的 CTest 结果不能替代 S1。

```powershell
$env:QT_QPA_PLATFORM_PLUGIN_PATH = Join-Path (qmake -query QT_INSTALL_PLUGINS) "platforms"
$env:QT_QPA_FONTDIR = "$env:SystemRoot\Fonts"
cmake --build build-prototype --target QChartUnitTests -j 4
if ($LASTEXITCODE) { throw 'Build failed' }
& .\build-prototype\Test\unit\QChartUnitTests.exe -maxwarnings 0 -test TestWidgetLifecycle
& .\build-prototype\Test\unit\QChartUnitTests.exe -maxwarnings 0 -test TestObjectTeardown
& .\build-prototype\Test\unit\QChartUnitTests.exe -platform windows -maxwarnings 0 -test TestGlHostLifecycle
```

1. 按类运行，核对槽名与数据行后对照本表；W10 的 CPU 和 GL 变体分开记录。生命周期行只验证准入和借用，坐标补零、截断及网格数学正确性另测。
2. 本轮 A/B 使用 Windows 原生平台，C 使用真实 GL 上下文。危险行分进程运行。检查销毁前、销毁后和事件队列排空后的状态。W27 必须确认旧回调确实已排队，不能只检查最终值。
3. 完整运行包含失败与跳过。实测栏按槽填写通过行数、总行数及异常 Tag，文件清单回填登记和构建情况。未登记、未执行或缺少证据均不得记通过，并记录版本、工具链和平台。
