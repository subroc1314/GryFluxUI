# GryFluxUI 节点库开发指南

节点库是 GryFluxUI 面向使用者的扩展层。通常只需要实现节点的处理逻辑，并声明端口和参数；图编译、参数校验、槽位分配、UI 控件生成、并发调度和 Context 资源获取均由框架完成。

开发辅助接口位于：

```cpp
#include "framework/node_library.h"
```

它提供：

- 链式 `Descriptor`，用于声明 UI 节点、端口和参数。
- `inputSlot`、`outputSlot` 和 `param<T>`，自动把图编译结果传给节点构造函数。
- `registerNode<T>`，省去节点工厂 lambda。
- `TypedNode<Packet, Context>`，省去 `execute()` 中重复的类型转换。
- `contextFactory` 和 `registerContext`，省去 Context 实例数组创建代码。
- `gryflux_add_node_library()`，统一节点库 CMake 配置。

## 最小节点

下面的节点读取一个 Scalar，乘以配置参数后写到另一个 Scalar。

```cpp
#include "framework/node_library.h"
#include "framework/slot_packet.h"

class ScaleNode
    : public GryFlux::NodeLibrary::TypedNode<GryFlux::SlotPacket>
{
public:
    ScaleNode(std::size_t input, std::size_t output, double factor)
        : input_(input), output_(output), factor_(factor) {}

protected:
    void process(GryFlux::SlotPacket &packet, GryFlux::None &) override
    {
        packet.scalar(output_) = packet.scalar(input_) * factor_;
    }

private:
    std::size_t input_;
    std::size_t output_;
    double factor_;
};
```

注册代码：

```cpp
using namespace GryFlux::NodeLibrary;

registerNode<ScaleNode>(
    registry,
    Descriptor("custom.Scale", "数值缩放", "自定义")
        .input("value", GryFlux::PortType::Scalar)
        .output("result", GryFlux::PortType::Scalar)
        .floatParam("factor", 1.0, -1000.0, 1000.0),
    inputSlot("value"),
    outputSlot("result"),
    param<double>("factor", 1.0));
```

节点注册后，UI 会自动生成节点条目、端口和 `factor` 输入框。无需修改前端 HTML 或 JavaScript。

可直接复制的完整模板位于：

```text
src/node_library/templates/custom_library/
```

## 推荐开发流程

1. 判断功能属于 `source`、`preprocess`、`inference`、`postprocess`、`tracking` 或 `output`。
2. 优先使用 `SlotPacket` 已有类型，避免创建模型专属 Packet。
3. 实现一个只负责单项能力的节点类。
4. 使用 `Descriptor` 声明 UI 合约。
5. 使用绑定器把端口和参数传入构造函数。
6. 将注册函数加入对应节点库的统一注册入口。
7. 重新配置并构建，节点会自动出现在 `/api/nodes` 和 UI 节点库中。

普通能力节点放入现有基础能力目录时，顶层 CMake 使用 `CONFIGURE_DEPENDS` 自动收集 `.cpp`，通常不需要逐个维护源码列表。新增独立第三方节点库时使用后文的 CMake 辅助函数。

## Descriptor

`Descriptor` 是 UI 与运行时共享的节点合约。

```cpp
Descriptor("namespace.Type", "界面名称", "节点分类")
    .input("image", PortType::Image)
    .input("aux", PortType::Tensor, true)  // true 表示可变数量输入
    .output("result", PortType::Detections)
    .boolParam("enabled", true)
    .intParam("limit", 100, 1, 1000)
    .floatParam("threshold", 0.5, 0.0, 1.0)
    .stringParam("path", "data/input")
    .context("inference.example")
    .stateful();
```

约定：

- `type` 必须全局唯一，推荐 `能力域.节点名`。
- `displayName` 面向 UI 使用者，应说明动作而不是模型工程名。
- `category` 用于节点库分组。
- 参数默认值和范围由图编译器验证，并直接用于 UI 控件。
- `context()` 填逻辑契约，不填具体硬件实现名称。
- `stateful()` 只声明节点有跨 Packet 状态，不会自动保证帧顺序。

## 构造参数绑定

绑定器在图编译阶段执行，不进入每个 Packet 的运行热路径。

| 绑定器 | 构造函数参数 |
| --- | --- |
| `inputSlot("name")` | 单个输入槽位索引 |
| `inputSlots("name")` | 可变输入的槽位索引数组 |
| `outputSlot("name")` | 输出槽位索引 |
| `param<T>("name", fallback)` | 已校验并转换为 `T` 的节点参数 |
| `contextType()` | UI 最终选择的 Context 实现名 |
| `value(x)` | 固定构造参数 |

整数参数在 JSON 中统一保存为 `int64_t`，`param<int>`、`param<std::size_t>` 等会自动完成安全的编译期类型路径；浮点参数同理。

构造函数参数较复杂时，可以保留自定义工厂：

```cpp
registerNodeFactory(
    registry,
    Descriptor("custom.Complex", "复杂节点", "自定义")
        .input("in", PortType::Tensor)
        .output("out", PortType::Tensor),
    [](const GryFlux::NodeBuildContext &config) {
        return std::make_shared<ComplexNode>(
            config.input("in").index,
            config.output("out").index);
    });
```

## Packet

### 优先使用 SlotPacket

标准端口由图编译器自动分配槽位：

| PortType | SlotPacket 访问接口 | 数据形式 |
| --- | --- | --- |
| `Image` | `image(index)` | `cv::Mat` |
| `Tensor` | `tensor(index)` | `std::vector<float>` |
| `Detections` | `detections(index)` | `std::vector<float>` |
| `Tracks` | `tracks(index)` | `std::vector<float>` |
| `Metadata` | `metadata(index)` | 字符串键值表 |
| `Scalar` | `scalar(index)` | `double` |

使用标准槽位的节点可以自由组合，图编译器还能在运行前检查端口类型。

检测槽位当前约定为重复的：

```text
[left, top, right, bottom, class_id, confidence]
```

跟踪槽位应在节点文档中声明编码格式，避免不同跟踪节点产生不兼容结果。

### 何时自定义 Packet

只有以下情况建议继承 `SlotPacket` 或 `DataPacket`：

- 数据无法由标准槽位表达，并且拆分后会产生明显复制。
- Source 与 Consumer 需要共享视频属性、硬件缓冲句柄等运行信息。
- 多个紧密协作的节点需要复用预分配工作区。

自定义 Packet 应遵守：

- Source 创建的实际对象类型必须与节点使用的类型一致。
- 构造时预留高频数组容量，避免每帧反复分配。
- 并行分支不要同时写同一字段。
- 节点之间传递的公共数据仍优先写入标准槽位。
- 不要把模型 Context 或全局设备对象放进 Packet。

## Context

Context 用于 NPU、GPU、编解码器或连接池等稀缺资源。普通 CPU 处理节点不需要 Context，`TypedNode` 的默认 Context 类型为 `GryFlux::None`。

Context 接口示例：

```cpp
class InferenceContext : public GryFlux::Context
{
public:
    virtual void infer(const float *input, std::size_t size) = 0;
};
```

节点依赖抽象接口：

```cpp
class InferenceNode
    : public GryFlux::NodeLibrary::TypedNode<MyPacket, InferenceContext>
{
protected:
    void process(MyPacket &packet, InferenceContext &context) override
    {
        context.infer(packet.input.data(), packet.input.size());
    }
};
```

注册多个 Context 实例：

```cpp
using namespace GryFlux::NodeLibrary;

registerContext<MyRknnContext>(
    contextRegistry,
    {"inference.rknn.custom", "RKNN Custom", "inference.custom", true},
    [](std::size_t index, const GryFlux::NodeParams &params) {
        const auto model = paramValue<std::string>(params, "model_path", "model.rknn");
        return std::make_shared<MyRknnContext>(static_cast<int>(index), model);
    },
    "npu_instances",
    1);
```

对应节点描述只写：

```cpp
.context("inference.custom")
```

注意：

- `contract` 表示逻辑能力，`type` 表示具体实现。
- 同一个契约只能有一个默认实现。
- 工厂只会为当前编译图实际选择的 Context 创建实例。
- Context 实例数控制硬件并发，节点本身不要维护设备全局锁。
- 同一个图中需要加载不同模型时，应使用不同 Context 实现类型，避免参数相互覆盖。

## Source 与 Output

输入节点本身只负责把 Source 已产生的数据写入图端口。文件读取、摄像头采集或消息接收通常由 `DataSource` 完成。

输出节点用于声明图的终点和输入合约；需要严格按帧顺序的逻辑，例如视频编码和 DeepSORT 状态更新，应放在 `DataConsumer` 中。普通 DAG 节点可能并发且乱序完成，不适合直接维护时序状态。

新增 Source/Consumer 时还需要在相应运行时组件工厂中选择它，例如 `runtime/vision_pipeline_runtime.cpp`。这类扩展改变的是管线边界，不应伪装成普通无状态节点。

## CMake

独立节点库可以使用统一辅助函数：

```cmake
gryflux_add_node_library(gryflux_node_library_custom
    SOURCES
        register_custom_nodes.cpp
        custom_node.cpp
    PUBLIC_INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}
    PUBLIC_LIBRARIES
        optional_dependency
)
```

需要 OpenCV 时增加 `OPENCV`：

```cmake
gryflux_add_node_library(gryflux_node_library_custom
    OPENCV
    SOURCES register_custom_nodes.cpp custom_node.cpp
    PUBLIC_INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
)
```

然后在 `src/node_library/CMakeLists.txt` 中添加该目录，在 Studio 目标中链接节点库，并在节点库注册入口调用 `registerCustomNodes()`。对于放入现有基础能力目录的节点，只需要在 `register_capability_nodes.cpp` 增加注册块。

## 注册与验证

构建：

```bash
cmake -S . -B build
cmake --build build -j
```

确认节点已经进入后端注册表：

```bash
./build/bin/gryflux_studio --port 18080
curl http://127.0.0.1:18080/api/nodes
```

建议至少验证：

- 节点出现在正确分类。
- 参数默认值、范围和类型符合预期。
- 合法连线能够编译。
- 类型错误、缺失输入和无效参数在编译阶段报错。
- 多 Packet 并发时没有共享字段竞争。
- Context 实例数量与目标硬件并发能力一致。

## 性能原则

- JSON、描述器和绑定器只在图编译阶段使用。
- 节点构造函数保存槽位索引和固定参数，`process()` 中不要查字符串端口名。
- 避免每帧创建模型、Context、线程或文件句柄。
- 大数组优先复用容量；图像优先使用 `cv::Mat` 引用计数或显式移动。
- 不要为了 UI 预览复制热路径数据，预览应读取 Source 或 Output 已有文件。
- 跨帧状态需要明确顺序语义；无法保证时序时放入 Consumer。

## 常见问题

### 节点已经编译，但 UI 中没有出现

检查注册函数是否在应用启动时调用，以及节点库目标是否链接到 `gryflux_studio`。

### 参数在 UI 中修改后节点没有收到

确认 `Descriptor` 参数名、`param<T>` 名称和 JSON 中 `node_params.<node_id>` 的字段完全一致。

### Context 选择框为空

节点的 Context 契约必须与 `ContextDescriptor.contract` 完全相同，并且该 Context 注册函数已经执行。

### 自定义 Packet 转换崩溃

检查 DataSource 创建的对象类型。`TypedNode` 只消除重复转换代码，不会替换 Packet 类型契约。

### 状态节点在多线程下结果异常

普通节点可能同时处理多个 Packet。使用 Context 资源池隔离实例，或者把必须按帧顺序更新的逻辑放入 Consumer。
