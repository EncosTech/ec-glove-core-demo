# V2 编码器角度与 Core 输入说明

适用于 Core 2.4.0、手套固件 1.1.0 和本目录的 [离线示例](main.cpp)。

**传入 Core 的是 50 个 `double`，单位为弧度（rad）。** 从 PDO 读取 `uint16_t` 角度码后，只做一次角度换算。四组接触标定和当前姿态使用同一套换算规则。Core 在内部处理各通道的方向和模型偏移。

## 1. 从 TxPDO 取出角度码

`uint16_t` 是 16 位无符号整数，范围为 0～65535。  
core弧度范围为-PI至PI。  
core的double类型joint angle输入角度为：  
```C
double angle_rad = raw * 2.0 * M_PI / 65535.0 - M_PI;  
```

每只手的 TxPDO 共 700 字节，分为 50 个 14 字节槽。槽 `i` 的起始字节为 `14 * i`，前 6 字节为包头，后 8 字节为 `data`。多字节整数按小端读取。

| 字段 | 实时角度 | 1.1.0 快照响应 |
| --- | --- | --- |
| 包头 | `id = 0x8100 + i`，`frame = 1`，`dlc = 3` | `id = 0x8150`，`frame = 1`，`dlc = 8` |
| 低字节、高字节 | `data[0]`、`data[1]` | `data[2]`、`data[3]` |
| 在线标志 | `data[2] == 1` | 捕获时 `data[4] == 1` |
| 额外检查 | 排除标零应答和空槽 | 核对命令、快照 ID 和 `data[5] == 0`，检查快照完整性 |

实时角度可用 `data[0] | (data[1] << 8)` 还原。例如 `FF 7F 01` 表示角度码 `0x7FFF`、通道在线。离线时固件也会输出码值 0，必须单独判断在线标志。

逻辑通道下标为 `i = 10 * finger + cs`。固件已将板上的物理 SPI 和片选顺序映射到逻辑槽位，收到 PDO 后按槽位直接存放。

| 手指 | 拇指 | 食指 | 中指 | 无名指 | 小指 |
| --- | --- | --- | --- | --- | --- |
| `finger` | 0 | 1 | 2 | 3 | 4 |
| 数组下标 `i` | 0～9 | 10～19 | 20～29 | 30～39 | 40～49 |

## 2. 将 uint16_t 换算为 double

```text
角度（°）   = raw × 360 / 65535 − 180
弧度（rad） = raw × 2π / 65535 − π
```

每个码值步长约为 0.00549325°。使用浮点运算，分母取 65535。直接把 `raw` 强转为 `double` 只会改变类型，数值仍为角度码。

| 角度码 | 十六进制 | 解码角度（°） | 传给 Core 的弧度（rad） |
| ---: | ---: | ---: | ---: |
| 0 | `0x0000` | −180.000000 | −3.14159265 |
| 32767 | `0x7FFF` | −0.002747 | −0.00004794 |
| 32768 | `0x8000` | +0.002747 | +0.00004794 |
| 65535 | `0xFFFF` | +180.000000 | +3.14159265 |

下列函数可以放在 `main.cpp` 的 `main()` 前。`EncoderValues` 和 `JointAngles` 分别是 50 个 `std::uint16_t` 和 50 个 `double` 组成的 `std::array`。

```cpp
#include <ec_glove/types.h>

ec_glove::JointAngles ToRadians(const ec_glove::EncoderValues& ticks) {
  constexpr double pi = 3.14159265358979323846;
  ec_glove::JointAngles angles{};
  for (std::size_t i = 0; i < ticks.size(); ++i) {
    angles[i] = static_cast<double>(ticks[i]) * (2.0 * pi)
                / ec_glove::kEncoderTicks - pi;
  }
  return angles;
}
```

接入自己的数据时，将示例中的角度数组替换为 `ToRadians(index_ticks)` 等四组标定帧和 `ToRadians(current_ticks)`。每帧单独传入对应的 `EncoderValidity`。调用 `AppendSample` 前须确认该帧 50 路全部有效，调用 `Update` 时保留各通道的实际有效状态。

如果已有 Core 的 `EncoderSnapshot`，先检查 `Complete()`，再调用 `Angles()` 即可得到弧度数组。快照 ID 0～3 依次为食指、中指、无名指和小指与拇指接触。四帧都需要完整。使用 `Glove::ReadJointAngles()` 取得的数组也已是弧度，无需再次换算。  