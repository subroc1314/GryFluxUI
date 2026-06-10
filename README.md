# GryFluxUI

**面向嵌入式 AI 推理链路的可视化 DAG 编排界面**

GryFluxUI 是 GryFlux 项目的图编辑与控制面。它提供类似 ComfyUI 的节点插入、参数配置、连线编排和 JSON 配置生成能力；C++ 后端负责把 UI 生成的图配置编译为不可变 `GraphTemplate`，运行时仍然走 GryFlux 原有的高性能异步 DAG 调度路径。

---

## UI 界面预览
![alt text](docs/images/gryfluxui-preview.png)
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
  |  NodeRegistry + GraphCompiler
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
  example/                # 示例节点库，后续可继续添加业务节点

src/app/example/config/
  example_graph.json      # Any packet 示例图
  image_graph.json        # OpenCV cv::Mat 示例图

include/framework/
src/framework/
  graph_compiler.*        # JSON -> GraphTemplate 编译
  node_registry.*         # 节点描述和构造函数注册
  pipeline_runtime.*      # 编译图运行封装
  slot_packet.*           # 按节点端口自动分配的 typed packet
```

---

## 构建

普通构建：

```bash
cmake -S . -B build
cmake --build build -j
```

启用 OpenCV 图像节点：

```bash
cmake -S . -B build-opencv -DGRYFLUX_WITH_OPENCV=ON
cmake --build build-opencv -j
```

常用选项：

```bash
# 不构建 GryFluxUI
cmake -S . -B build -DBUILD_STUDIO=OFF

# 不安装示例 JSON
cmake -S . -B build -DBUILD_EXAMPLE=OFF
```

---

## 运行 GryFluxUI

普通版本：

```bash
./build/bin/gryflux_studio --port 18080
```

OpenCV 版本：

```bash
./build-opencv/bin/gryflux_studio --port 18085
```

打开浏览器：

```text
http://127.0.0.1:18085/
```

注意：旧的 `example_api_server` 是迁移前的示例服务，可能仍残留在已有 build 目录中。现在应使用 `gryflux_studio`。

---

## API 概览

- `GET /`：打开 GryFluxUI。
- `GET /api/health`：健康检查。
- `GET /api/nodes`：获取节点库描述。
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

推荐把节点放入 `src/node_library/<your_library>`。一个节点进入 GryFluxUI 通常需要三部分：

1. 实现 `NodeBase::execute()`，只处理运行时逻辑。
2. 注册 `NodeDescriptor`，描述节点类型、端口、参数和资源类型。
3. 注册构造函数，把参数和端口 slot 编译为可运行节点实例。

图像处理节点可以参考：

```text
src/node_library/example/custom_image_nodes.cpp
src/node_library/example/image_example_nodes.cpp
```

普通 DAG 节点可以参考：

```text
src/node_library/example/register_example_nodes.cpp
src/node_library/example/nodes/
```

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

