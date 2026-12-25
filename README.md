# LSR1：VL53L8CX 测距 → VaM BusDriver L0 控制器

**ESP32-S3 N16R8 + VL53L8CX 4×4 ToF + 1.54 寸 ST7789 状态屏**

LSR1 是一个 VaM 角色动作控制器：把 ToF 模块固定在会随杯体/道具移动的小盒上，镜头朝向身体；设备前后移动时，ToF 测出**身体到设备的距离**，通过 TCode 的 **L0** 轴发给 VaM 的 **BusDriver**，驱动选中的角色目标。屏幕用于查看距离、L0 和运行状态。

LSR1 只实现 **距离 → L0**；不包含陀螺仪，不输出 **R0/R1/R2**，也没有 L1/L2 平移。L1/L2/R 轴会保持 BusDriver 默认的 0.5。

## 1. 功能概览

| 项目 | LSR1 实现 |
|---|---|
| 测距 | VL53L8CX 4×4，目标 30 Hz；30–450 mm 最近身体簇 + 中位数 + EMA |
| 输出 | TCode v0.3 `L0` only，约 30 Hz；L1/L2/R 不驱动 |
| 零点/暂停 | 板载 BOOT 短按零点、长按暂停；上电稳定 1 秒可自动零点 |
| 显示 | 1.54 寸 ST7789 240×240：状态、4×4 深度图、距离、L0 数值/进度条；另有板载 RGB |
| 通信 | USB 串口 TCode（默认，115200）；可选 WiFi UDP 8889；无 BLE |
| 安装 | ToF 镜头朝向身体；模块固定在会前后移动的杯体/道具上 |
| 供电 | USB 5V；可加 5V 电池/升压；整机电源开关串在 5V 输入上，不接 GPIO |

## 2. 它怎么工作

1. VL53L8CX 工作在 **4×4、目标 30 Hz**（4×4 支持最高 60 Hz；8×8 只有 15 Hz，而这里只需要距离；实际帧率会受 I2C 读取速度影响，可能略低）。
2. 固件过滤掉无效/超距区域，找到**最近的连通区域簇**（也就是离传感器最近的身体），取簇内距离的**中位数**，再做 EMA 平滑。
3. 上电后设备保持稳定约 1 秒，当前距离自动记为“零点”（也可短按 BOOT 手动记录）。
4. 把距离差映射到 TCode `L0`：
   - 零点 = `L0 5000`
   - 设备远离身体 `+150 mm` → `L0 9999`
   - 设备靠近身体 `-150 mm` → `L0 0000`
5. 每帧 ToF 发一次 TCode（约 30 Hz）；身体/设备离开有效范围约 0.3 秒后，`L0` 回 `5000`。

没有陀螺仪，所以设备**旋转不会产生任何输出**；只有距离变化会驱动 L0。

## 3. 物料

| 元件 | 说明 |
|---|---|
| ESP32-S3 N16R8 核心板 | 图中双 Type-C 的 YD-ESP32-S3 / ESP32-S3-DevKitC-1 兼容板；16 MB Flash + 8 MB OPI PSRAM |
| VL53L8CX 模块 | 8×8 多区 ToF；LSR1 用 4×4 模式；I2C；建议 3.3 V 供电 |
| 1.54 寸 ST7789 彩屏 | 240×240，8 针：GND VCC SCL SDA RST DC CS BL；SPI；用于查看状态 |
| 杜邦线/细硅胶线 | VIN、GND、SDA、SCL、LPn、SPI_I2C_N；NCS 可能需 47k 下拉 |
| 小盒子 + 魔术贴/扎带 | 把 ESP32+ToF 固定在会随杯体/道具移动的位置；镜头必须露出来并朝向身体 |
| USB-C 数据线 | 供电 + USB 串口 TCode；想摆脱线缆就改用 WiFi UDP + 5 V 电源 |
| 5 V 充电宝 / 升压板（可选） | 脱离电脑供电；不要直接把 3.7 V 锂电池接到 5 V 引脚 |

不需要：MPU6050/陀螺仪、外接按键、电池电压检测。屏幕默认启用；如果暂时不接，把 `ENABLE_DISPLAY` 改成 0 也能运行。

**注意**：ESP32-S3 开发板体积较大；如果要做成贴身佩戴，建议换成更小的 S3 核心板/邮票板，或把开发板放在腰部/桌面，用细线把 ToF 引到杯体上（I2C 线尽量短，否则降速到 100 kHz）。

## 4. 安装方式

![安装示意](docs/mounting.png)

- ToF 的镜头要**朝向身体**（躯干/腹部），不要朝向杯体、手或房间远处。
- 把模块固定在**会前后移动的杯体/道具**上；设备随杯体一起动，ToF 才能测到身体到设备的距离。
- 镜头前不要有手、绑带或盒壁遮挡；如果镜头被挡住，读数会变成遮挡物。
- 这是“测距”而不是“拍手”：手不用放在镜头前。你只要前后移动杯体/道具即可。
- 设备上电后，先放在你习惯的中间位置，静止约 1 秒让固件自动零点；或短按 BOOT 手动零点。
- 1.54 寸屏可以装在盒盖/侧面，或放在旁边用杜邦线连接；它只显示状态，不参与测距。屏幕线（GPIO7–12）和 ToF 线（GPIO4/5）分开走，避免插错。

## 5. 接线

![ESP32-S3 + VL53L8CX + ST7789 接线图](docs/wiring.png)

### VL53L8CX（I2C 模式）

| VL53L8CX 模块 | ESP32-S3 | 说明 |
|---|---|---|
| VIN | 3V3 | 本项目用 3.3V。很多带电平转换的模块会把 I/O 上拉到 VIN；VIN=5V 时 SDA/SCL 也可能变成 5V，ESP32-S3 不耐 5V。除非模块明确标注逻辑侧固定 3.3V，否则不要用 5V 供电 |
| GND | GND | 必须共地 |
| SDA / MOSI | GPIO4 | I2C 数据 |
| SCL / CLK | GPIO5 | I2C 时钟 |
| LPn | GPIO2 | 低有效通信使能；正常运行时为高。可接 3V3，并把 `TOF_LPN` 改成 `-1` |
| SPI_I2C_N | GND | 低电平选择 I2C 模式 |
| NCS | 悬空或 47k 到 GND | 不要把 NCS 接 3V3；很多模块板载 47k 下拉 |
| INT | 不接 | 固件用轮询 |
| MISO | 不接 | I2C 模式不用 |

注意：

- 模块上的 `SCL/SDA` 是 I2C；屏幕上的 `SCL/SDA` 是 SPI，两者不是同一组线，不要接错。
- I2C 线尽量短；如果扫描不到 `0x29`，先把 `TOF_I2C_HZ` 降到 `100000`，检查 SDA/SCL 是否接反、LPn 是否高、SPI_I2C_N 是否接地。
- 不要把 VL53L8CX 的 I2C 引脚接到 5 V 逻辑。
- 如果镜头前有透明盖板/亚克力，尽量让开孔大于模块的收光区，或做 crosstalk 校准；裸镜头测距最稳。

### I2C 上拉/下拉：什么情况下要外加电阻

SDA/SCL 是开漏（open-drain）信号，**I2C 总线必须要有上拉**；只是多数 VL53L8CX 红色模块已经板载了 4.7k/10k 上拉，所以通常不用再加。先看模块、量一下，再决定。

**需要外加/加强上拉的典型情况：**

1. 裸芯片、自定义板，或模块上没有上拉电阻。
2. 模块只有弱上拉（例如 10k），I2C 线又比较长（>10–20 cm），或 400 kHz 下偶尔失败。
3. 总线上挂了多个 I2C 设备，等效上拉被并联得过强/过弱，需要重新计算。
4. 示波器看 SDA/SCL 上升沿太慢，或 I2C 扫描时好时坏、换线就失败。

**怎么加：**

- 3.3 V 系统：SDA 和 SCL **各**接一个 4.7k 到 3V3，短线/100 kHz 足够；400 kHz 或长线可用 2.2k–3.3k。
- 不要低于约 1k（灌电流过大、低电平抬不上去）；不要接到 5V。
- ESP32 内部上拉约 45k，太弱，**不能依赖**它跑 400 kHz I2C。
- 模块已经有 4.7k 时通常不用加；若再加一个 4.7k，等效约 2.35k，能用但通常没必要。模块是 10k 且线长时，并联一个 4.7k（等效约 3.2k）是常见做法。
- 判断模块有没有上拉：断电后量 SDA–VCC、SCL–VCC 的电阻；约 2.2k/4.7k/10k 说明有，接近开路则没有。带电平转换的模块测量值可能不直观，以原理图为准。

**不要弄混的几颗引脚：**

| 引脚 | 处理 |
|---|---|
| SDA/SCL | 需要上拉到 I2C 电平（本项目 3.3V）；可由模块或外接电阻提供 |
| LPn | 低有效使能；LSR1 由 GPIO2 驱动。若不用 GPIO，接 3V3 或 10k 上拉到 3V3；悬空可能不工作 |
| NCS | I2C 模式下要**低**；模块无下拉时 47k 到 **GND**（不是上拉） |
| SPI_I2C_N | 接 **GND** 选 I2C |
| INT | LSR1 不接；若使用，开漏输出通常需要 10k 上拉到 3.3V 并改代码 |
| MISO | I2C 模式不接 |

**裸芯片 / 电平转换注意：**

- 裸 VL53L8CX 的 IOVDD 是 **1.2/1.8V**，不能把 I2C 直接上拉到 3.3V；需要 1.8V I2C 或电平转换，按模块/芯片说明处理。只有带电平转换的红色 breakout 才按 3.3V 逻辑用。
- 很多带电平转换的模块把 I/O 上拉到 **VIN**：VIN 接 5V 时 SDA/SCL 也会是 5V。ESP32-S3 不耐 5V，所以本项目的 VIN 接 **3.3V**；除非模块明确标注逻辑侧独立为 3.3V，否则不要用 5V。

### 1.54 寸 ST7789 状态屏（SPI）

屏幕 8 针丝印：`GND VCC SCL SDA RST DC CS BL`。注意 `SCL/SDA` 是 SPI 时钟和数据，**不是 I2C**。

| 屏幕 | ESP32-S3 | 说明 |
|---|---|---|
| GND | GND | 共地 |
| VCC | 3V3 | 3.3 V |
| SCL | GPIO12 | SPI 时钟（SCLK） |
| SDA | GPIO11 | SPI 数据（MOSI） |
| RST | GPIO8 | 复位 |
| DC | GPIO9 | 数据/命令选择 |
| CS | GPIO10 | 片选 |
| BL | GPIO7 | 背光；也可直接接 3V3，此时把 `TFT_BL` 改成 `-1` |

注意：

- `TFT_MISO` 默认是 GPIO13，但屏幕 8 针排针没有 MISO，实际不接。
- 屏幕和 ToF 不共用引脚：ToF 用 GPIO4/5（I2C），屏幕用 GPIO7–12（SPI）。
- 屏幕用 3.3 V；如果背光不亮，检查 `BL` 是否接好，或把 `BL` 直接接 3V3。
- 默认 `TFT_SPI_HZ=20000000`；杜邦线较长/花屏时降到 `10000000`。画面方向不对就改 `TFT_ROTATION`（0–3）。
- 如果暂时不接屏，把 `ENABLE_DISPLAY` 改成 0；固件仍可通过 RGB/串口工作。

### 板载资源

| 功能 | 引脚 | 说明 |
|---|---|---|
| BOOT 键 | GPIO0 | 短按=记录当前距离为零点；长按约 1.3 s=暂停/恢复 |
| 状态 RGB | GPIO48 | 板载 WS2812；不需要外接 |
| 状态屏 | GPIO7–12（SPI） | 1.54 寸 ST7789 240×240；接线见上表 |
| USB 串口 | USB-UART 的 “COM” 口 | 默认 TCode 输出；用带 USB-UART 芯片的那个 Type-C |
| 原生 USB | 另一个 Type-C | 需要 `ARDUINO_USB_CDC_ON_BOOT=1` 才能当串口；默认不推荐 |

GPIO0 是启动配置脚：**上电/按 RST 时不要按住 BOOT**，否则会进 ROM 下载模式。运行中再按是安全的。

### 电源开关与外部控制开关

**1. 想给整套系统断电（ESP32 + ToF + 屏幕全关）**

主电源开关**不接 GPIO**，要串在 5V 供电回路上。ToF 和屏幕都由开发板的 3.3V 供电，切断 5V 输入后整套都断电。

- USB 供电：用带开关的 USB-C 线/USB 开关，或把 5V 正极串一个面板开关后再进开发板的 5V 引脚；USB 数据线不用动。
- 电池 + 5V 升压：把开关串在**电池正极和升压输入之间**，或串在**升压 5V 输出和开发板 5V 引脚之间**；开关额定电流至少 1 A。
- 不要只切 3.3V（只关一部分，而且不是整机断电）；不要只切 GND；不要把 3.7 V 锂电池直接接到 5V 引脚。
- 不要同时接 USB 和外部 5V（除非做了防倒灌），否则可能通过 USB 倒灌。

```
USB 5V / 电池升压 5V ── [电源开关] ── 开发板 5V
GND ──────────────────────────────── GND
```

**2. 想加一个“暂停/恢复”或“零点”的外部开关（不断电）**

这才是接 GPIO 的开关：用 **GPIO6 到 GND**。把 `config.h` 的 `BUTTON_PIN` 从 `0` 改成 `6`（板载 BOOT 仍可保留，但 `BUTTON_PIN` 只能选一个）。

- 瞬时按钮：短按=零点，长按约 1.3 秒=暂停/恢复（和 BOOT 一样）。
- 自锁拨动开关（GPIO6–GND）：拨到 ON 保持低电平，约 1.3 秒后暂停；拨回 OFF 松开即恢复。这适合做“输出使能/暂停”开关，但**不是整机断电**。
- GPIO6 内部上拉；开关另一端接 GND。不要接 3.3V/5V，也不需要外接电阻。

### GPIO 选用注意

ESP32-S3 的 GPIO **不能随便接**，尤其是下面这些：

| 引脚 | 原因 |
|---|---|
| GPIO26–37 | 内部 Flash / PSRAM 占用；N16R8 的 33–37 还接了八线 PSRAM，接外部电路会导致无法启动/崩溃 |
| GPIO19、GPIO20 | 原生 USB D-/D+；用原生 USB 时不要占用 |
| GPIO43、GPIO44 | UART0 TX/RX；接 COM 口/下载/日志用，尽量别占 |
| GPIO0、GPIO3、GPIO45、GPIO46 | Strapping 引脚；上电/复位时的电平会决定启动模式、VDD_SPI、JTAG 等，外接开关/上拉可能让板子不进固件 |
| GPIO39–42 | JTAG；不用 JTAG 时可作普通 IO，但新手建议避开 |
| GPIO48 | 板载 WS2812 RGB；LSR1 已占用 |
| GPIO7–12 | 1.54 寸屏 SPI；LSR1 已占用 |
| GPIO2、4、5 | ToF（LPn/I2C）；LSR1 已占用 |
| GPIO13 | 当前作为 TFT_MISO 占位（屏幕没接）；暂留 |

LSR1 当前比较适合再挂开关/按钮的空闲脚：**GPIO6（推荐）、GPIO1、GPIO14、GPIO15、GPIO16、GPIO17、GPIO18、GPIO21**（以你板子实际引出为准）。GPIO38/47 在部分板子上另有用途，用前先查原理图。

其他通用规则：

- GPIO 是 **3.3 V 逻辑，不耐 5 V**；5 V 传感器/开关信号要电平转换或分压。
- 单脚驱动能力有限，不要直接用 GPIO 给继电器、电机、灯带或整机供电；用三极管/MOSFET/驱动模块。
- 开关接 GND + 内部上拉最省事；长线可加 100 nF 到 GND 做硬件消抖，软件已有 30 ms 消抖。
- 整机电源开关不接 GPIO，见上一节。

## 6. 烧录

### 方案 A：PlatformIO（推荐）

在 `LSR1` 目录执行：

```powershell
pio run -t upload
```

- 首次构建会安装 `espressif32@6.13.0`（Arduino-ESP32 2.0.17）、`VL53L8CX`、Adafruit GFX / ST7789 库和工具链；首次下载约 1 GB，耐心等待。
- 默认按 **ESP32-S3 DevKitC-1 / N16R8** 配置：16 MB Flash、OPI PSRAM、`default_16MB.csv`。
- 上传口用板子的 **COM/UART** Type-C；识别不到时按住 BOOT、点 RST、松开 BOOT 进入下载模式后再上传。
- 默认串口发的是 TCode，不是日志；`pio device monitor` 会看到 `L05000` 之类的文本，这是正常的。
- 修改 `config.h` 后重新上传。

### 方案 B：Arduino IDE

在 PowerShell 里运行：

```powershell
cd LSR1
powershell -ExecutionPolicy Bypass -File tools\make_arduino_sketch.ps1
```

生成的 `arduino\LSR1\` 可直接用 Arduino IDE 打开。

Arduino IDE 设置：

- Board：**ESP32S3 Dev Module**
- Flash Size：**16MB (128Mb)**
- PSRAM：**OPI PSRAM**
- Partition Scheme：**16MB (128Mb)** 或 Default 16MB 方案
- USB CDC On Boot：用 **COM** 口时选 **Disabled**
- 库：Library Manager 搜索安装 **VL53L8CX**（STMicroelectronics / stm32duino，2.1.0）、**Adafruit GFX Library**、**Adafruit ST7735 and ST7789 Library**
- `config.h`、`distance_tracker.h`、`distance_tracker.cpp` 和 `LSR1.ino` 放在同一个 sketch 目录（脚本已处理）

### 方案 C：预编译固件

`dist/LSR1_esp32s3_16MB.bin` 是 16 MB Flash 的合并镜像（默认配置：USB 串口 TCode、无 WiFi、1.54 寸屏 + RGB 灯开启、4×4 30 Hz、L0 only）。从 `0x0` 写入：

```powershell
python -m pip install esptool
python -m esptool --chip esp32s3 --port COM5 --baud 921600 write_flash 0x0 dist\LSR1_esp32s3_16MB.bin
```

把 `COM5` 换成板子的 COM 口。若上传失败，按住 BOOT、点 RST、松开 BOOT 后重试。修改 `config.h` 后请用方案 A/B 重新编译；这个镜像只对应仓库默认配置。

### 方案 D：无传感器测试固件（先验证板子 + BusDriver）

如果 VL53L8CX 还没到，可以先刷 `dist/LSR1_test_16MB.bin`。它**完全不读 ToF**，只在上电后通过 USB 串口以约 30 Hz 发送 L0 正弦扫动：

```
L0: 5000 → 9000 → 5000 → 1000 → 5000，周期约 4 秒
```

- LED 为**紫色呼吸**（和正式固件的红/蓝/绿状态不同）。
- 刷法和正式固件一样，也是从 `0x0` 写入：

```powershell
python -m esptool --chip esp32s3 --port COM5 --baud 921600 write_flash 0x0 dist\LSR1_test_16MB.bin
```

- BusDriver：`Values source = Serial`、COM 口、115200、点 Start；选好目标（想让躯干动就选 `hips`/`chest` 等躯干控制器）；把 L0 Range 调到 0.30–0.50，选好 L0 Direction。**选中的目标**应随 L0 来回扫动，`Values Report` 的 L0 应在 1000–9000 之间变化，其它轴保持 0.500。
- 这一步验证的是 **ESP32 的 USB 串口、BusDriver 的 Serial 数据源、目标、Range 和方向**；不验证 ToF。
- 测试固件的屏幕会显示 `TEST FIRMWARE`、当前 L0 数值和进度条；LED 为紫色呼吸。
- 如果先刷的是正式固件但还没接 ToF，屏幕会显示 `TOF FAIL`、4×4 深度图为空、红灯快闪；这是正常的，不是把板子刷坏了。
- **传感器到了以后要重新刷回正式固件** `LSR1_esp32s3_16MB.bin`；测试固件不会自动切换到 ToF。
- 测试固件源码在 `test-firmware/src/main.cpp`。

## 7. 首次使用（带状态屏）

1. 把 ToF 固定在杯体/道具上，镜头朝向身体；上电时不要按 BOOT。
2. 观察屏幕和板载 RGB：
   - 屏幕顶部显示 `LSR1` 和 TCode 传输方式（`USB` / `USB+UDP` / `UDP OK` / `UDP --`）。
   - 屏幕第二行显示状态：`TOF FAIL`、`HOLD STILL`、`TRACKING`、`BODY LOST`、`PAUSED`、`ZERO OK`、`ZERO FAIL` 等。
   - 屏幕中间左侧是 4×4 深度图（越近越红/橙，越远越蓝），右侧是身体距离 `BODY DIST` 和零点 `ZERO`，下方是 `L0` 数值/进度条。
   - **蓝色呼吸**：传感器已工作，正在等待一个稳定的距离作为零点。
   - 如果一直蓝色：把设备放到身体前，镜头对准身体，保持约 1 秒；LED 会闪一下青色，然后变绿。
   - **红色快闪**：没有找到 VL53L8CX（接线/供电/I2C 问题）。
3. **绿色常亮**：已零点并开始输出。前后移动设备，**在 BusDriver 里选中的目标**（例如躯干/髋部）跟随。
4. **设备离开有效距离 / 没有目标**：约 0.3 秒后 L0 回 5000，LED 变琥珀色慢闪；回到范围内后恢复。
5. **重新零点**：把设备放在你想要的中性位置（镜头对好身体），短按 BOOT；LED 青色闪一下，然后绿色。
6. **暂停/恢复**：长按 BOOT 约 1.3 秒；暂停时 L0 发 5000，LED 品红慢闪；再长按恢复。

状态灯含义：

| LED | 状态 |
|---|---|
| 红色快闪 | VL53L8CX 未找到 / 无响应（固件每秒重试） |
| 蓝色呼吸 | 等待稳定距离；尚未零点 |
| 青色闪一下 | 零点记录成功 |
| 绿色常亮 | 已零点、已激活、正在跟踪 |
| 琥珀色慢闪 | 已零点，但身体/设备暂时超出有效范围 |
| 品红慢闪 | 已暂停（正在发 L0 5000） |
| 白色慢闪 | 仅用 UDP 时，WiFi 未连上或 `BUSDRIVER_IP` 无效（串口/UDP 双开时不显示此状态） |

没有 LED 的板子可以把 `ENABLE_STATUS_LED` 改成 0；屏幕仍可显示状态。如果屏幕和 LED 都不接，功能仍可工作，只是看不到状态。

### 屏幕显示内容

1.54 寸屏（240×240）布局：

| 区域 | 内容 |
|---|---|
| 顶部 | `LSR1` + 传输方式（`USB` / `USB+UDP` / `UDP OK` / `UDP --`） |
| 状态行 | `TOF FAIL` / `HOLD STILL` / `TRACKING` / `BODY LOST` / `PAUSED` / `ZERO OK` / `ZERO FAIL` / `RUNNING` |
| 左侧 4×4 深度图 | 16 个区域的 ToF 距离热力图；无效/超距为深灰 |
| 右侧 | `BODY DIST` 当前身体距离（mm）、`ZERO` 零点距离、`zones` 参与计算的区域数 |
| 中下部 | `L0` 数值（0000–9999）和进度条；竖线是 5000 中立点 |
| 底部 | `BOOT` 操作提示、`R0 off (no gyro)`、`ToF 4x4 30Hz`、`L0 only` |

屏幕和 RGB 灯是同一份状态的不同呈现；即使不接屏，RGB 仍然能表示红/蓝/绿/琥珀/品红/白。测试固件的屏幕布局不同：显示 `TEST FIRMWARE`、`NO ToF READ`、当前 L0 和扫动进度条。

![状态屏显示示意：左正式固件，右测试固件](docs/ui.png)

## 8. BusDriver 设置

插件地址：[Yoooi0/BusDriver](https://github.com/Yoooi0/BusDriver)

1. 在 VaM 场景里添加 BusDriver 插件。
2. **Values source** 选 `Serial`（USB 默认）：
   - `ComPort` 选 ESP32-S3 的 COM 口（优先用板载 USB-UART 的 COM 口）。
   - `Baudrate` 选 **115200**。
   - 点击插件里的 **Start**（UDP 则选 `Udp`、端口 **8889**，再点 Start）。
3. **Motion target** 选 `Physics Link`（建议先试）或 `Force`：
   - `Select Person` 选角色；`Select Target` 选你希望被带动的**身体控制器**。
   - **想让躯干动**：选 `hips` / `pelvis` / `chest` / `abdomen` 这类躯干/髋部控制器（不同角色命名略有差异）。BusDriver 驱动的是你选中的这个控制器，不是整个角色根节点；本固件也不会自动知道哪个是躯干。
   - `Physics Link` 会把 `_BusDriverOrigin` 放到目标位置，并把目标链接到内部的源刚体；`Force` 则对目标力接收器施加力。先试 Physics Link；如果该控制器不适合物理链接，再换 Force。
4. 打开 **Range** 面板，设置 L0 的行程。**这一步很重要**：BusDriver 默认 L0 只有 ±8 cm，改动会看起来“没反应”。

   建议先这样设：

   | 轴 | 固件半行程 | 建议 BusDriver Range | 效果 |
   |---|---|---|---|
   | L0 | 150 mm | **0.30–0.50 m** | 设备移动 ±15 cm，目标约 ±30–50 cm |

  想要 1:1 跟随就设 **0.15 m**；要更夸张的幅度就设 **0.50 m**（BusDriver 上限）。L1/L2 和 R 轴保持默认即可，本固件不会驱动它们。注意滑块标签写的是 “cm”，但数值实际按米计：`0.30` 就是 ±30 cm，不要填成 `30`。
5. **L0 Direction** 决定“距离”映射到哪个方向：
   - 默认 `SIGN_L0=+1`：设备远离身体时 L0 增大。
   - 如果你希望“设备远离 = 角色向前”，选 `+Forward`；“设备靠近 = 角色向前”选 `-Forward`。
   - 也可以选 `+Up/-Up/+Right/-Right`，看你的场景和角色关节怎么摆。
6. 打开 **Enable Debug**，`Values Report` 会显示 `L0` 的实时值；`L1/L2/R0/R1/R2` 应保持 0.500。
7. 把设备放在中间位置零点，然后前后移动，确认 L0 变化和目标方向。

> LSR1 只驱动 L0，不输出 R0；没有陀螺仪，旋转设备不会产生输入。
>
> **“控制躯干”是 BusDriver 的 target 决定的，不是本固件决定的。** LSR1 只发 L0；在 BusDriver 里选角色和控制器：选 `hips`/`chest` 时躯干动；选 `lHand` 时手会动；选 `head` 时头会动。测试固件的 L0 正弦扫动同理：选中的目标是什么，什么就来回动。

### 先验证 BusDriver，不接板子

在电脑上开一个终端：

```powershell
python tools\tcode_test.py --host 127.0.0.1 --port 8889
```

它会在 UDP 8889 上扫 L0。如果选中的目标不跟（例如目标是躯干/髋部，躯干不动），先解决 BusDriver 的 Values source/target/Start/Range 设置，再查板子。

有 COM 口时也可以走串口（需要 `pip install pyserial`）：

```powershell
python tools\tcode_test.py --serial COM5 --baud 115200
```

## 9. 配置（`src/config.h`）

### 测距与跟踪

| 宏 | 默认 | 作用 |
|---|---|---|
| `TOF_SDA` / `TOF_SCL` | 4 / 5 | I2C 引脚 |
| `TOF_LPN` | 2 | LPn 引脚；LPn 接 3V3 时改成 `-1` |
| `TOF_I2C_HZ` | 400000 | I2C 时钟；线长/不稳时降到 100000 |
| `TOF_RANGING_HZ` | 30 | 4×4 模式 1–60 Hz；目标 30 Hz；实际帧率受 I2C 读取速度影响 |
| `DIST_MIN_MM` | 30 | 小于这个距离不当作身体（太近/遮挡/盖板 crosstalk） |
| `DIST_MAX_MM` | 450 | 大于这个距离不当作身体；**要小于房间背景距离** |
| `DIST_CLUSTER_MM` | 80 | 同一身体簇内允许的深度差 |
| `DIST_MIN_ZONES` | 2 | 至少 2 个区域才算一个身体簇；可过滤单点噪声 |
| `DIST_EMA` | 0.35 | 0–1；越小越平滑但越迟钝；30 Hz 下 0.35 大约 80 ms 时间常数 |

`DIST_MAX_MM` 和安装位置决定“目标丢失”是否可靠：

- 身体在 10–35 cm，房间背景（墙/床/桌）在 50 cm 以外时，`450 mm` 能排除背景；设备移出范围或指向别处时，L0 会回 5000。
- 如果背景离得近（例如墙在 35 cm），把 `DIST_MAX_MM` 改到比背景更小（如 300），并让设备离身体更近。
- 如果身体需要伸到 40 cm 以上，可把 `DIST_MAX_MM` 提高到 500–600，但确认背景比它更远。
- 固件优先选**最近的**有效簇（`set_target_order(CLOSEST)`）；如果手/绑带/盒壁进入镜头，可能被当成更近的目标，所以镜头前要干净。

### 映射与滤波

| 宏 | 默认 | 作用 |
|---|---|---|
| `HALF_RANGE_L0_MM` | 150 | 距离变化多少毫米对应 L0 0/9999；默认总行程 300 mm（30 cm） |
| `SIGN_L0` | +1 | 默认“远离身体 → L0 增大”；反了改成 -1 |
| `TARGET_LOST_MS` | 300 | 多久没有有效身体簇就回 L0 5000 |

默认 `SIGN_L0=+1` 时：

- 设备远离身体 → `L0 > 5000`
- 设备靠近身体 → `L0 < 5000`

具体“远离”对应角色向前还是向后，由 BusDriver 的 **L0 Direction** 决定；不需要为了方向重新烧录，除非你想反过来（改 `SIGN_L0`）。

### 零点与按键

| 宏 | 默认 | 作用 |
|---|---|---|
| `BUTTON_PIN` | 0 | 0=板载 BOOT；6=外接按键到 GND；-1=禁用 |
| `AUTO_ZERO` | 1 | 上电后稳定距离自动零点 |
| `AUTO_ZERO_MIN_MM` / `MAX_MM` | 40 / 350 | 自动零点接受的距离窗口；手动短按不受此窗口限制（只要在 `DIST_MIN..MAX` 内） |
| `AUTO_ZERO_STABLE_MS` | 1000 | 需要静止多久 |
| `AUTO_ZERO_JITTER_MM` | 20 | 判定“静止”的抖动阈值 |

如果自动零点抓到错误位置，先调整设备到中间位置再短按 BOOT；或者把 `AUTO_ZERO` 改成 0，只用 BOOT 手动零点。

### 通信

| 宏 | 默认 | 作用 |
|---|---|---|
| `TCODE_USE_SERIAL` | 1 | USB 串口 TCode；默认开启 |
| `TCODE_USE_UDP` | 0 | WiFi UDP TCode；改 1 并填 WiFi/IP 后启用 |
| `DEBUG_SERIAL` | 0 | 串口调试日志；不能和 `TCODE_USE_SERIAL=1` 同时开 |
| `SERIAL_BAUD` | 115200 | 需与 BusDriver 的 Baudrate 一致 |
| `WIFI_SSID` / `WIFI_PASS` | 占位 | 2.4 GHz WiFi |
| `BUSDRIVER_IP` | `192.168.1.100` | 运行 VaM 的电脑 IP |
| `BUSDRIVER_PORT` | 8889 | BusDriver UDP 端口 |

WiFi 使用步骤：

1. 改 `TCODE_USE_UDP` 为 `1`，填 `WIFI_SSID`、`WIFI_PASS`、`BUSDRIVER_IP`。
2. 重新烧录；BusDriver 的 `Values source` 选 `Udp`，端口 8889，点 Start。
3. 电脑防火墙放行 UDP 8889 入站；ESP32 和电脑在同一 2.4 GHz 网段。
4. 需要看 WiFi 日志时：`TCODE_USE_SERIAL=0`、`TCODE_USE_UDP=1`、`DEBUG_SERIAL=1`，串口看日志，TCode 走 UDP。

串口和 UDP 可以同时开（`TCODE_USE_SERIAL=1` + `TCODE_USE_UDP=1`），BusDriver 选其中一个即可。仅用 UDP 且 WiFi/IP 未就绪时，状态灯会白色慢闪。

### 状态屏

| 宏 | 默认 | 作用 |
|---|---|---|
| `ENABLE_DISPLAY` | 1 | 1=启用 1.54 寸 ST7789 状态屏；不接屏时改 0 |
| `TFT_SCK` / `TFT_MISO` / `TFT_MOSI` | 12 / 13 / 11 | SPI 引脚；MISO 默认不接屏 |
| `TFT_CS` / `TFT_DC` / `TFT_RST` | 10 / 9 / 8 | 屏幕控制脚 |
| `TFT_BL` | 7 | 背光；接 3V3 时改 -1 |
| `TFT_ROTATION` | 0 | 画面方向 0–3 |
| `TFT_SPI_HZ` | 20000000 | SPI 时钟；线长/花屏时降到 10000000 |
| `TFT_UPDATE_MS` | 200 | 屏幕刷新间隔；越小越跟手，但占用更多 SPI 时间 |

屏幕刷新会占用一点 SPI 时间；如果发现 TCode/ToF 帧率受影响，可把 `TFT_UPDATE_MS` 调到 300–500，或把 `TFT_SPI_HZ` 降到 10 MHz 先保证稳定。屏幕只做状态显示，不参与测距/控制。

### 状态灯

| 宏 | 默认 | 作用 |
|---|---|---|
| `ENABLE_STATUS_LED` | 1 | 1=使用 GPIO48 板载 WS2812；没有该灯时改 0 |
| `STATUS_LED_PIN` | 48 | YD-ESP32-S3 的 WS2812 引脚；其它板子按原理图改 |
| `LED_BRIGHTNESS` | 40 | 0–255；40 已经比较亮 |

### 响应速度与延迟

距离快速变化时，角色动作**能跟着变快，但不是零延迟，也不是高速运动捕捉**。当前链路大致是：

| 环节 | 影响 |
|---|---|
| ToF 4×4 @ 30 Hz | 每 33 ms 一帧；快速抖动最多按约 30 Hz 采样 |
| 距离算法 | 最近身体簇 + 中位数，再做 `DIST_EMA=0.35` 平滑；约 63% 响应在 95 ms、90% 约 220 ms |
| 屏幕 | 默认每 200 ms 刷新一次；绘制会短暂占用 SPI/CPU，可能让 ToF/TCode 出现小停顿 |
| TCode | 每个新帧发一次；屏幕刷新间隔不是控制频率，控制仍是约 30 Hz 目标 |
| BusDriver | FixedUpdate 约 50 Hz；`Physics Link` 通常比 `Force` 更直接，`Force` 可能更软/更慢 |

所以：**慢到中速的移动（每秒几十厘米）能比较跟手；很快的来回抽动会被 30 Hz 采样和 EMA 平滑掉，角色会滞后/被压低幅度。** 这是测距控制，不是高速动作捕捉。

想让动作更“跟手”，按优先级试：

1. BusDriver 用 **Physics Link** 而不是 Force，`L0 Range` 设 0.30–0.50；目标选躯干/髋部。
2. 把 `DIST_EMA` 从 0.35 提高到 **0.55–0.70**（更跟手，但抖动/噪声也会增加）。
3. 想减少屏幕对控制的占用：把 `TFT_UPDATE_MS` 调到 **300–500**，或把 `TFT_SPI_HZ` 提到 40 MHz（屏幕稳定时）；极端情况下可临时 `ENABLE_DISPLAY 0`。
4. `TOF_RANGING_HZ` 可试 40–60（4×4 支持），但实际帧率受 I2C 读取/屏幕刷新限制；不要只看设置值。
5. 快速大行程会很快打满 `HALF_RANGE_L0_MM=150`（0/9999 饱和）；想让同样速度落在更大行程里，可增大 `HALF_RANGE_L0_MM`，反之减小会更灵敏但更容易饱和。

注意：`R0` 仍然不输出；快速旋转设备不会产生旋转动作。快速移动时若距离冲出 `DIST_MIN_MM..DIST_MAX_MM`，会按“目标丢失”回 L0 5000。

## 10. 调试与排错

### 看日志

默认串口是 TCode，不是日志。要调传感器，临时改成：

```cpp
#define TCODE_USE_SERIAL 0
#define TCODE_USE_UDP    0
#define DEBUG_SERIAL     1
```

烧录后打开串口监视器 115200，应看到：

```
LSR1 boot (ESP32-S3 + VL53L8CX distance -> L0, no gyro)
I2C: SDA=4 SCL=5 @ 400000 Hz, LPn=2
ToF: 4x4 @ 30 Hz; distance window 30..450 mm
TCode: serial=0 udp=0 debug=1
ToF: OK
tof=1 zero=0 armed=1 tgt=1 d=205 zones=9 L0=5000
```

如果 `ToF: FAIL`，日志还会打印 I2C 扫描；应至少看到 `0x29`。排查完记得把 `DEBUG_SERIAL` 改回 0，并恢复 `TCODE_USE_SERIAL`。

### 常见现象

| 现象 | 先检查 |
|---|---|
| 红灯快闪 | 3.3 V、GND、SDA/SCL 是否接反；`SPI_I2C_N` 是否接地；LPn 是否高；NCS 是否被拉高；模块是否有电平转换使能；把 `TOF_I2C_HZ` 降到 100000 |
| 蓝灯一直呼吸 | 镜头是否对准身体；身体距离是否在 `DIST_MIN..MAX` 内；是否静止 1 s；背景/手/绑带是否挡住了镜头；`DIST_MAX_MM` 是否小于身体距离 |
| 绿灯但选中的目标不动 | BusDriver 的 Values source 是否选了并点了 Start；`Select Person` 和 `Select Target` 是否都选了（躯干要选 `hips`/`chest` 等，不是只选 Person）；L0 Range 是否还是默认 8 cm；调试报告里 L0 是否在变 |
| 方向反了 | 改 BusDriver 的 **L0 Direction**（优先），或改 `SIGN_L0` 后重烧 |
| 距离变化很小/目标动作小 | 增大 BusDriver 的 L0 Range（0.5 m）；减小 `HALF_RANGE_L0_MM`（让同样距离变化产生更大 TCode 变化，但更容易饱和） |
| 设备靠近身体时反而跳变 | 可能太近（<30 mm）、镜头被手/绑带遮挡、或盖板 crosstalk；把设备拿远一点，检查镜头视野，必要时调大 `DIST_MIN_MM` |
| 设备移开后目标不居中 | 背景比 `DIST_MAX_MM` 更近；把 `DIST_MAX_MM` 降到背景距离以内，或把设备/身体转到更远的背景前 |
| 目标跟着背景动 | 同上；或者手/绑带在镜头前，最近簇变成了它们 |
| 抖动 | 降低 `DIST_EMA`；增大 `DIST_CLUSTER_MM` 让更多身体区域参与中位数；固定好模块和绑带 |
| 延迟大 | 确认 `TOF_RANGING_HZ` 为 30；提高 `DIST_EMA`；缩短 I2C 线；不要同时开太多日志 |
| RGB 灯不亮/颜色不对 | 不同 S3 板子的 WS2812 引脚可能不同（常见 GPIO48 或 GPIO38）；把 `STATUS_LED_PIN` 改成实际引脚，或把 `ENABLE_STATUS_LED` 设为 0 先跑通功能 |
| 屏幕不亮/白屏/花屏 | 检查屏幕 VCC=3V3、GND、BL 背光；确认 SCL=GPIO12、SDA=GPIO11、RST=8、DC=9、CS=10；把 `TFT_SPI_HZ` 降到 10000000 再试；确认 `ENABLE_DISPLAY=1`、`TFT_ROTATION` 正确；屏幕必须是 ST7789 240×240 |
| BusDriver 里 L1/L2/R 不是 0.500 | 本固件只发 L0；如果其它轴有值，说明插件里还留着旧数据源/旧状态。重新选择一次 Values source，或重新加载插件 |
| 传感器热插拔后无响应 | 这个库的 I2C 读在 NACK 时可能卡住；尽量断电/复位后再插拔。先接好传感器再上电；必要时按 RST 或重新上电 |
| 识别不到 COM 口 | 用带 USB-UART 的 “COM” Type-C；换数据线；安装 CH343/CH340 驱动；设备管理器确认端口 |
| BusDriver 一打开串口板子就复位/不运行 | BusDriver 打开串口时会把 DTR/RTS 都置为有效；部分板子的自动复位电路不是“同时为高=释放”的类型。可改用 WiFi UDP，或断开 USB-UART 的 DTR/RTS 到 EN/IO0 的自动复位连线（保留 TX/RX/GND），或换用不接自动复位电路的 USB-TTL |
| 上传失败/板子进下载模式 | 上电时不要按 BOOT；按住 BOOT、点 RST、松开 BOOT 进入下载模式后再上传 |
| PlatformIO 报 `Arduino.h: No such file or directory`，但库已安装 | Windows 下工程或 PlatformIO 路径含中文/特殊字符时，GCC 读不了过长的 UTF-8 响应文件。把工程和 PlatformIO core 放到纯英文路径，或执行 `subst X: "你的工作区路径"` 后从 `X:\LSR1` 构建（本仓库的构建验证就是这样做的） |

## 11. 限制与注意事项

- **没有陀螺仪/R0**：LSR1 只做 L0。旋转设备不会产生输入；R0/R1/R2 没有实现。
- **只测距，不测角度**：L0 之外的 L1/L2/R 轴都保持 BusDriver 默认值；没有角度/旋转控制。
- **响应速度有限**：约 30 Hz 采样 + EMA 平滑 + BusDriver 物理链接；快速来回动作会滞后/被平滑，不是高速运动捕捉。调参见“响应速度与延迟”。
- **不是手部跟踪**：手不需要放在镜头前；这也不是“挥手控制”。它是测身体到设备的距离；不包含桌面手部三轴模式。
- **只使用 BusDriver 的 TCode 输入**：LSR1 不依赖私有 Hub 或私有协议；通信为 USB 串口或 WiFi UDP，没有 BLE。
- **屏幕只显示状态**：1.54 寸屏显示距离、L0、4×4 深度图和状态；不是完整的热力图/波形分析工具。需要更细的调试可用 `DEBUG_SERIAL=1`。
- **背景依赖**：固件把“最近的有效簇”当身体。镜头前的手、绑带、盒壁、很近的墙都可能被误认；保持镜头视野干净，并让 `DIST_MAX_MM` 小于背景距离。
- **4×4 / 30 Hz 目标**：4×4 只有 16 个区域，适合测距，不适合精细手势；目标 30 Hz 与 BusDriver 的 30–60 Hz 建议匹配，实际帧率可能因 I2C 读取开销略低。若你的 I2C 线较长，可把 `TOF_RANGING_HZ` 降到 20。
- **电源与体积**：ESP32-S3 开发板体积较大；要贴身使用，需要更小的 S3 板、细线、电池和外壳。
- **硬件验证状态**：本环境没有实物板卡、屏幕和传感器；正式/测试固件都已通过 PlatformIO 编译，距离算法通过了合成 4×4 帧的主机端测试，但**未做上机实测**。首次烧录后请确认屏幕显示、`ToF: OK` 和距离读数，再调 BusDriver。
- 使用场景是 VaM 角色驱动；请自行确认当地法律、平台条款和插件使用范围。

## 12. 目录

```
LSR1/
├─ platformio.ini
├─ src/
│  ├─ main.cpp             固件：ToF、距离跟踪、零点、TCode L0、WiFi、按键、LED、状态屏
│  ├─ config.h             引脚、距离窗口、行程、显示屏、WiFi、BusDriver 配置
│  ├─ distance_tracker.h   4×4 深度图 → 身体距离（纯算法）
│  └─ distance_tracker.cpp
├─ tools/
│  ├─ tcode_test.py        不接板子测试 BusDriver 的 L0（UDP/串口）
│  └─ make_arduino_sketch.ps1  生成 Arduino IDE 工程
├─ arduino/
│  └─ LSR1/                Arduino IDE 工程（由脚本生成）
├─ tests/
│  └─ test_distance_tracker.cpp  4×4 合成帧的主机端测试
├─ test-firmware/
│  ├─ platformio.ini
│  ├─ src/config.h         测试固件的屏幕/扫动参数
│  └─ src/main.cpp         无传感器测试固件：L0 正弦扫动 + 屏幕状态
├─ docs/
│  ├─ wiring.png           接线图（ESP32-S3 + VL53L8CX + ST7789）
│  ├─ ui.png               1.54 寸屏显示内容示意
│  └─ mounting.png         安装/使用示意
├─ dist/
│  ├─ LSR1_esp32s3_16MB.bin       预编译合并镜像（正式固件，默认配置）
│  └─ LSR1_test_16MB.bin          无传感器测试固件
├─ .gitignore
└─ README.md
```

## 13. 验证

```powershell
# 固件（PlatformIO）
pio run

# 无传感器测试固件（只发 L0 扫动，不读 ToF）
pio run -d test-firmware

# 距离算法（任意 C++11 主机编译器；这里用 zig c++ 举例）
zig c++ -std=c++11 tests\test_distance_tracker.cpp src\distance_tracker.cpp -o test_distance.exe
.\test_distance.exe

# TCode 输出（不接板子，需要 BusDriver 正在监听 UDP 8889）
python tools\tcode_test.py --host 127.0.0.1 --port 8889
```

主机端测试覆盖：满幅 4×4 身体、身体局部 + 远背景、深度梯度中位数、近身体、孤立近点被跳过、远背景拒绝、距离上下限、两区域簇、单区域拒绝、无效状态/无目标、最近簇优先。它使用的是合成 4×4 帧，不能替代真实传感器在真实佩戴方式下的测试。

另外生成了两个 16 MB 合并镜像：

- `dist/LSR1_esp32s3_16MB.bin`：正式固件（ToF 测距 → L0 + 1.54 寸状态屏）。
- `dist/LSR1_test_16MB.bin`：无传感器测试固件（只发 L0 正弦扫动 + 状态屏 + LED 紫色呼吸），用于提前验证 USB 串口和 BusDriver Serial。

## 14. 参考

- [BusDriver（VaM TCode 插件）](https://github.com/Yoooi0/BusDriver)
- [MiraPlay UDP Streaming Guide（BusDriver 配置参考）](https://mirabotx.com/udp-streaming-guide/)
- [TCode v0.3 规范](https://github.com/multiaxis/TCode-Specification)
- [VL53L8CX 数据手册](https://www.st.com/resource/en/datasheet/vl53l8cx.pdf)
- [VL53L8CX ULD 使用手册 UM3109](https://www.st.com/resource/en/user_manual/um3109-a-guide-to-using-the-vl53l8cx-timeofflight-multizone-ranging-sensor-with-enhanced-ranging-performance-stmicroelectronics.pdf)
- [STM32duino VL53L8CX Arduino 库](https://github.com/stm32duino/VL53L8CX)
- [Adafruit GFX Library](https://github.com/adafruit/Adafruit-GFX-Library)
- [Adafruit ST7735 / ST7789 Library](https://github.com/adafruit/Adafruit-ST7735-Library)
