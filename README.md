# V2 手套离线解算示例

用一份 C++ 程序演示如何将四组对指接触数据标定到内存，再用一帧关节角解算 21 个 MediaPipe 关键点。无需连接手套。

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

从 PDO 角度码开始接入时，请参阅 [V2 编码器角度、标定限位与左右手 offset 表](PDO_ANGLES.md)。

在 `main.cpp` 中选择 `HandSide::kLeft` 或 `HandSide::kRight`。同一次标定和解算应使用同一只手的数据。

| 变量 | 采集姿势 |
| --- | --- |
| `index_contact` | 拇指与食指指尖接触 |
| `middle_contact` | 拇指与中指指尖接触 |
| `ring_contact` | 拇指与无名指指尖接触 |
| `little_contact` | 拇指与小指指尖接触 |
| `current_angles` | 需要解算的任意一帧 |

这五帧均为合成数据，仅演示接口调用。请把每帧替换为完整的 `JointAngles` 数组。每帧包含 50 个以弧度为单位的原始角度，按逻辑 PDO 顺序排列。

| 手指 | 拇指 | 食指 | 中指 | 无名指 | 小指 |
| --- | --- | --- | --- | --- | --- |
| 数组下标 | 0–9 | 10–19 | 20–29 | 30–39 | 40–49 |

每指内部按 CS 0–9 排列。Core 会处理方向和偏移，请勿提前取反或叠加标定偏移。示例假定每帧所有通道均有效。实际使用时应传入每帧对应的 `EncoderValidity`，标定帧要求全部 50 路有效。

## 初始化与后处理

1. `LoadSnapshotPoseInputs(side, {}, ...)` 使用空快照，从 Core 安装资源加载 V2 URDF 和默认几何，不读取个人标定。直接把解算器的 `urdf_xml` 留空会加载 V1。
2. 为每次接触依次调用 `Begin`、`AppendSample`、`Finish`。每次只传入一帧。
3. `SetEqualLengthAntiDistortion(true)` 开启等长手指去畸变，传入 `false` 可关闭。`SetHandScale(1.0)` 保持原尺寸，改为 `1.1` 会将关键点相对腕点的距离放大 10%。
4. `ExportCalibration` 检查标定完整性并将 YAML 文本写入内存。用它创建一次 `PoseDetector`，后续逐帧调用 `Update` 和 `GetPose` 即可。示例不写入标定文件。

## 读取输出

`HandPose` 按 MediaPipe 编号存放 63 个数。第 `i` 个点的 X、Y、Z 分别为 `pose[3*i]`、`pose[3*i+1]`、`pose[3*i+2]`，单位为米，坐标系为 URDF 根坐标系。

0 为腕点，1–4 为拇指，5–8 为食指，9–12 为中指，13–16 为无名指，17–20 为小指。各指最后一个点是指尖。

对比去畸变效果时，可将 `SetEqualLengthAntiDistortion(true)` 改为 `false`，重新编译后比较第 8 点（食指指尖）。修正量取决于手指姿态，部分姿态下为零。
