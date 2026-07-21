# GryFluxUI

**面向嵌入式 AI 推理链路的可视化 DAG 编排界面**

GryFluxUI 是 [GryFlux](https://github.com/Grifcc/GryFlux) 项目的图编辑与控制面(GryFlux 是一个专为嵌入式 AI 推理和实时数据处理设计的 C++ 框架，提供自动并行调度、硬件资源管理和流式处理能力)。它提供类似 ComfyUI 的节点插入、参数配置、连线编排和 JSON 配置生成能力；C++ 后端负责把 UI 生成的图配置编译为不可变 `GraphTemplate`，运行时仍然走 GryFlux 原有的高性能异步 DAG 调度路径。

---

## UI 界面预览
![alt text](docs/images/gryfluxui.jpg)
---

## 项目定位

GryFluxUI 不把图编辑逻辑塞进推理热路径。它只做控制面工作：

- 在浏览器中编辑节点、参数和连线
- 从节点库读取节点描述并生成合法 JSON
- 调用 C++ 后端校验、编译、保存和运行图
- 让后端继续使用不可变 `GraphTemplate` 与异步 DAG 调度器

这样可以获得 UI 编排的易用性，同时避免运行时解释 UI 图结构造成性能损耗。

---

## 核心能力

- **可视化图编辑**：拖放节点、编辑参数、连接输入输出端口。
- **节点库驱动**：节点类型、端口和参数来自 C++ `NodeRegistry` 描述。
- **Context 可替换**：同一节点可在 UI 中选择满足其契约的不同硬件后端。
- **配置生成**：前端生成稳定 JSON，可保存、加载、校验和复用。
- **后端编译**：C++ 将 JSON 编译为不可变 `GraphTemplate`。
- **高性能运行**：运行阶段继续使用 GryFlux 原有异步 DAG、线程池、资源池和背压控制。
- **自定义节点扩展**：新增节点放入 `src/node_library`，注册描述后即可出现在 UI 中。
- **OpenCV 图像链路示例**：示例节点支持 `cv::Mat` 类型的图像输入、滤波和输出。

---

## 架构概览

```text
Browser UI
  |
  |  nodes + params + edges
  v
Graph JSON
  |
  |  validate / compile / run
  v
C++ API Server
  |
  |  NodeRegistry + ContextRegistry + GraphCompiler
  v
Immutable GraphTemplate
  |
  |  high-performance async DAG runtime
  v
Source -> AsyncGraphProcessor -> Consumer
```

关键约束：

- UI 只负责编辑和配置生成。
- 节点描述由后端节点库提供，避免前后端手写重复规则。
- `Packet` 内容由节点端口类型和编译结果决定，运行时不依赖 UI。
- 编译完成后的图是不可变模板，适合反复处理流式数据包。

---

## 目录结构

```text
src/app/studio/
  api_server.cpp          # GryFluxUI API 服务
  ui/index.html           # GryFluxUI 前端页面

src/node_library/
  CMakeLists.txt          # 仅发现并聚合节点库
  cmake/                  # 通用声明、发现与注册入口生成逻辑
  libraries/              # 每个节点库独立的构建清单和依赖探测
    example/              # 无第三方依赖的基础示例
    image_example/        # OpenCV 图像示例
    <name>/               # 其他自包含节点库
  templates/custom_library/
                           # 可复制的独立节点库模板

src/app/example/config/
  example_graph.json      # Any packet 示例图
  image_graph.json        # OpenCV cv::Mat 示例图

include/framework/
src/framework/
  graph_compiler.*        # JSON -> GraphTemplate 编译
  context_registry.*      # Context 实现注册、默认选择与资源池创建
  node_library_registry.* # 节点库能力、运行器和预览解析扩展协议
  node_registry.*         # 节点描述和构造函数注册
  pipeline_runtime.*      # 编译图运行封装
  slot_packet.*           # 按节点端口自动分配的 typed packet
```

---

## 构建

统一构建：

```bash
cmake -S . -B build
cmake --build build -j
```

CMake 会由各节点库自行探测依赖。某个依赖不可用时只跳过对应节点库，框架和其他节点库仍可正常构建。

常用选项：

```bash
# 构建仅支持 JSON 命令行运行的 headless 可执行文件
cmake -S . -B build -DBUILD_STUDIO=OFF

# 不安装示例 JSON
cmake -S . -B build -DBUILD_EXAMPLE=OFF

# 完全移除 profiling 热路径代码
cmake -S . -B build -DGRYFLUX_ENABLE_PROFILING=OFF
```

项目始终生成统一的 `gryflux_studio` 可执行文件；`BUILD_STUDIO` 只控制该文件是否包含 HTTP/UI 启动模式以及是否安装 HTML。即使 `BUILD_STUDIO=OFF`，节点库、Context、图编译器和 headless JSON 运行入口仍会正常构建。

---

## 运行 GryFluxUI

统一启动：

```bash
./build/bin/gryflux_studio --port 18080
```

打开浏览器：

```text
http://127.0.0.1:18080/
```

图片目录输入节点会在节点框内显示第一张输入图片，对应的图片输出节点在运行完成后显示结果。非图片节点不会保留预览区域；预览通过独立 HTTP 请求读取已生成的文件，不进入图运行和推理调度路径。

选中画布节点后可按 `Delete` 或 `Backspace` 即可删除；

### 无 UI 运行

同一个 `gryflux_studio` 可直接接收图 JSON，在不创建 HTTP 服务、不加载 UI 文件的情况下完成编译和运行：

```bash
./build/bin/gryflux_studio src/app/example/config/example_graph.json
```

等价的显式写法及常用参数：

```bash

# 关闭框架日志，只向 stdout 输出最终结果 JSON
./build/bin/gryflux_studio model_graph.json --quiet

# 开启本次性能采集，快照写入受管理的 profiler_snapshots/ 目录
./build/bin/gryflux_studio model_graph.json --profile

# 开启采集并只写入指定文件；程序会自动创建缺失的父目录
./build/bin/gryflux_studio model_graph.json --profile \
  --profile-output results/model_timeline.json
```
查看完整参数：

```bash
./build/bin/gryflux_studio --help
```

### Profiler 快照

Profiling 支持默认编译进 Studio，但运行时采集默认关闭。勾选顶部“采集性能”后，后续每次管线运行会保存独立 timeline；取消勾选后立即停止采集和快照写入，无需重启。运行完成后点击“性能分析”会在新标签页打开最近一次可视化快照；也可以直接打开：

```text
http://127.0.0.1:18080/profiler
```

快照保存在项目根目录的 `profiler_snapshots/`。系统自动保留最近 20 份且总大小不超过 100 MB；达到任一限制时优先删除最旧快照，并至少保留最新一份。Profiler 页面支持查看历史、删除单份、全部删除和导入本地 timeline JSON。

运行时关闭采集仍会保留一次轻量状态检查。需要完全消除 profiling 代码和检查时，使用 `-DGRYFLUX_ENABLE_PROFILING=OFF` 重新构建；此时界面的“采集性能”复选框会禁用。

### 停止服务

使用上面的前台启动命令时，在运行服务的终端按一次 `Ctrl+C` 会中断网络等待并优雅停止。若正在执行的自定义节点长时间不返回，可再按一次 `Ctrl+C` 强制终止进程。

如需关闭终端后继续运行，可以在项目根目录后台启动并记录进程号手动kill或使用下方命令一键kill：

```bash
pkill -f gryflux_studio
```

---

## API 概览

- `GET /`：打开 GryFluxUI。
- `GET /api/health`：健康检查和运行能力（OpenCV、profiling）。
- `GET /api/preview/file/<path>`：读取项目目录内受控的预览图片或 MP4。
- `GET /api/preview/frame/<path>`：读取 MP4 的首帧 JPEG，用于浏览器预览海报。
- `POST /api/preview/resolve`：解析当前图片图的输入示例和输出示例。
- `GET /api/nodes`：获取节点库描述。
- `GET /api/contexts`：获取 Context 实现、契约及默认项。
- `GET /api/profiler/snapshots`：列出 profiler 快照和容量限制。
- `GET /api/profiler/snapshots/<id>`：读取指定 timeline JSON。
- `GET /api/profiler/settings`：查询 profiling 编译能力和采集状态。
- `POST /api/profiler/enable`：开启后续运行的性能采集。
- `POST /api/profiler/disable`：关闭性能采集。
- `DELETE /api/profiler/snapshots/<id>`：删除指定快照。
- `DELETE /api/profiler/snapshots`：删除全部快照。
- `GET /api/graphs`：列出示例图和已保存图。
- `GET /api/graphs/load/<name>`：加载图 JSON。
- `POST /api/graphs/validate`：校验图配置。
- `POST /api/graphs/compile`：编译图并缓存不可变模板。
- `POST /api/graphs/compiled/clear`：清空编译缓存。
- `POST /api/graphs/save/<name>`：保存图 JSON。
- `POST /api/pipeline/run`：编译并运行当前图。
- `POST /api/pipeline/run/<graph_id>`：运行已编译图。

---

## 新增自定义节点

节点、Context、Packet、Source/Consumer 和 CMake 的完整开发指南见 [`src/node_library/README.md`](src/node_library/README.md)。节点开发辅助接口位于 `include/framework/node_library.h`，可减少端口、参数和工厂注册样板代码；节点库通过 `NodeLibraryRegistry` 和 CMake 聚合入口接入，Studio 不依赖具体节点或硬件后端。

复制 `src/node_library/templates/custom_library/` 到 `src/node_library/libraries/<your_library>/`，并在该目录维护源码、依赖和注册入口声明。根节点库 CMake 会自动发现它，无需随第三方库增加 OpenCV、SDK 或其他特判。一个节点进入 GryFluxUI 通常需要四部分：

1. 实现 `NodeBase::execute()`，只处理运行时逻辑。
2. 注册 `NodeDescriptor`，描述节点类型、端口、参数和 Context 契约。
3. 注册构造函数，把参数和端口 slot 编译为可运行节点实例。
4. 在节点库自己的 CMake 中声明源码、依赖和注册入口；无需修改根节点库或 Studio CMake。

图像处理节点可以参考：

```text
src/node_library/libraries/image_example/custom_image_nodes.cpp
src/node_library/libraries/image_example/image_example_nodes.cpp
```

普通 DAG 节点可以参考：

```text
src/node_library/libraries/example/register_nodes.cpp
src/node_library/libraries/example/nodes/
```

### 替换 Context 后端

选中需要 Context 的节点后，在右侧检查器的 `Context` 下拉框中选择实现。选择会保存到节点 JSON：

```json
{
  "id": "inference",
  "type": "model.Inference",
  "role": "task",
  "context": "model.accelerated"
}
```

节点描述只声明逻辑契约，例如 `model.inference`；不同实现分别在 `ContextRegistry` 注册，并声明自己提供该契约。选择“自动”时 JSON 不写 `context`，图会使用当前环境为该契约注册的默认实现，适合跨平台复用；显式选择实现则把它作为部署偏好保存。

图列表将“配置可导入”和“当前设备可运行”分开处理。包含未安装节点或不可用 Context 的图仍可导入和保存，界面会标红具体问题节点；校验或运行时才会阻止执行。切换该节点的 Context，并按目标后端调整模型路径等部署参数后即可重新校验。

实现不存在、契约不匹配或契约没有默认实现时，图会在编译阶段给出带节点 ID 的错误，不会等到推理过程中才失败。

资源池同时考虑 Context 实现类型和节点最终参数。同一实现使用相同参数时会共享资源池；模型路径、设备实例数等参数不同时会自动创建独立资源池，因此一个图可以安全复用同一种硬件 Context 实现加载多个模型。


示例提供以下可切换实现，可直接在 UI 中验证：

- `example.adder.balanced` / `example.adder.low_latency`
- `example.multiplier.balanced` / `example.multiplier.low_latency`

---

## 性能原则

GryFluxUI 的设计目标是让图配置更容易，而不是改变运行时模型：

- 不在热路径解释 UI 图。
- 不让前端决定 packet 内存布局。
- 不在每个 packet 上重复解析 JSON。
- 编译阶段完成端口检查、参数校验和 slot 分配。
- 运行阶段复用 `GraphTemplate`、`ResourcePool`、线程池和背压控制。

---

## 许可证

GryFluxUI copyright (c) 2026 subroc1314.

GryFlux framework copyright (c) 2025 Grifcc & Sunhaihua1.

具体许可请以仓库中的 LICENSE 文件为准。

---

## 联系方式

- GitHub: [@subroc1314](https://github.com/subroc1314)
