# V2 手套离线解算示例

用一份 C++ 程序演示如何调用core，通过四组对指接触标定，再用一帧关节角解算 21 个 MediaPipe 关键点。  
无需连接手套。

## 编译运行

在安装了 `libecglovecore` 2.4.0、CMake 3.16 或更高版本和 C++17 编译器的 Linux 上运行以下命令。

```bash
cd ~/ec_glove_core_sdk
cmake -S . -B build
cmake --build build -j
./build/demo
```

CMake 通过 `find_package(ec_glove_core 2.4.0 CONFIG REQUIRED)` 查找已安装的 Core。示例只链接 `ec_glove_core::ec_glove_core`，无需 Tool、SOEM 或 Core 源码。

## 替换示例数据

`main.cpp` 默认使用左手。四组接触数组取自本机 `~/.config/ec-glove/calibration/v2/left.yaml`，已按当前配置还原为 Core 所需的输入弧度，并直接写入源码。运行时无需个人 YAML 文件。

示例沿用 Core 的 V2 默认手指几何。若个人文件还包含单独拟合的手指几何，直接加载整份个人标定得到的关键点坐标可能与示例不同。

`current_angles` 默认回放 `index_contact`，可查看拇指指尖（第 4 点）和食指指尖（第 8 点）的输出坐标。切换为 `HandSide::kRight` 时，请同时换用右手的四组接触数据和当前帧。

| 变量 | 采集姿势 |
| --- | --- |
| `index_contact` | 拇指与食指指尖接触 |
| `middle_contact` | 拇指与中指指尖接触 |
| `ring_contact` | 拇指与无名指指尖接触 |
| `little_contact` | 拇指与小指指尖接触 |
| `current_angles` | 默认使用拇指与食指接触帧，可替换为任意实测帧 |

四组接触标定帧和当前帧都使用 `JointAngles`，每帧包含 50 个 `double`，单位为弧度（rad）。

### 角度输入

如果拿到的是 PDO 的 `uint16_t` 角度码 `raw`，每个通道只需换算一次。

```cpp
constexpr double pi = 3.14159265358979323846;
const double angle_rad = static_cast<double>(raw) * (2.0 * pi) / 65535.0 - pi;
```

标零位置的角度码约为 32767，换算后接近 0 rad。**Core 自动处理通道方向和模型偏移，无需手动取反或加 offset。**

如果使用 `Glove::ReadJointAngles()` 或 `EncoderSnapshot::Angles()`，得到的数组已经是弧度，可直接传给 `AppendSample()` 或 `Update()`。

### 通道顺序与有效性

按逻辑 PDO 顺序填入数组，每指内部按逻辑通道 0–9 排列。

| 手指 | 拇指 | 食指 | 中指 | 无名指 | 小指 |
| --- | --- | --- | --- | --- | --- |
| 数组下标 | 0–9 | 10–19 | 20–29 | 30–39 | 40–49 |

示例假定所有通道均有效。接入实际数据时，请按每帧的在线标志填写 `EncoderValidity`。每组接触标定都要求 50 路全部有效。

## 初始化与后处理

1. `LoadSnapshotPoseInputs(side, {}, ...)` 使用空快照，从 Core 安装资源加载 V2 URDF 和默认几何，不读取个人标定。直接把解算器的 `urdf_xml` 留空会加载 V1。
2. 为每次接触依次调用 `Begin`、`AppendSample`、`Finish`。每次只传入一帧。
3. `SetEqualLengthAntiDistortion(true)` 开启等长手指去畸变，传入 `false` 可关闭。`SetHandScale(1.0)` 保持原尺寸，改为 `1.1` 会将关键点相对腕点的距离放大 10%。
4. `ExportCalibration` 检查标定完整性并将 YAML 文本写入内存。用它创建一次 `PoseDetector`，后续逐帧调用 `Update` 和 `GetPose` 即可。示例不写入标定文件。

## 读取输出

`HandPose` 按 MediaPipe 编号存放 63 个数。第 `i` 个点的 X、Y、Z 分别为 `pose[3*i]`、`pose[3*i+1]`、`pose[3*i+2]`，单位为米，坐标系为 URDF 根坐标系。

0 为腕点，1–4 为拇指，5–8 为食指，9–12 为中指，13–16 为无名指，17–20 为小指。各指最后一个点是指尖。

对比去畸变效果时，可将 `SetEqualLengthAntiDistortion(true)` 改为 `false`，重新编译后比较第 8 点（食指指尖）。修正量取决于手指姿态，部分姿态下为零。
