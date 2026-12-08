# 赛博鱼缸 · ESP32-C3 SuperMini + 25.4 mm 分光棱镜

一块 4MB 的 ESP32-C3 SuperMini 驱动 1.54" 240×240 的 ST7789 屏，画面经一块 25.4 mm 胶合立方棱镜反射，鱼就悬浮在玻璃方块里。佩珀尔幻象（Pepper's ghost）的老把戏，只是把实物从舞台换成了屏幕。

基于 [mochimochi-man/Aquarium_Espresso_C3](https://github.com/mochimochi-man/Aquarium_Espresso_C3)（MIT）改造，针对**棱镜观看场景**做了三处关键修改，见下文。上游原始文档在 [`docs/`](docs/)。

---

## 硬件清单

| 件 | 规格 | 备注 |
|---|---|---|
| 主控 | ESP32-C3 SuperMini | 4MB Flash，无 PSRAM |
| 屏 | 1.54" ST7789，240×240，SPI | 显示区 27.72 × 27.72 mm |
| 棱镜 | 25.4 mm 胶合四棱镜（1 英寸立方） | 50/50 分光膜效果最好 |
| 线材 | 杜邦线 6 根 | SuperMini 没有自动下载电路 |

## 接线

| ST7789 | SuperMini |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCLK | **GPIO6** |
| MOSI (SDA) | **GPIO7** |
| DC | **GPIO4** |
| CS | **GPIO5** |
| RST | 3V3 |
| BLK | 3V3（不接则黑屏） |

避开 GPIO9（BOOT 键）与 GPIO18/19（USB）。引脚要改的话，在 `platformio.ini` 的 `build_flags` 里改 `-DPIN_TFT_*` 即可。

## 编译

不用在本地装工具链。推到 GitHub 后 Actions 自动编译，产物在 Actions → 最新一次 run → Artifacts：

- **`merged.bin`** —— 单文件，烧到 `0x0`
- `bootloader.bin` / `partitions.bin` / `firmware.bin` —— 分文件，见下表偏移

本地编译也可以：

```bash
pio run -e esp32c3
```

## 烧录

**方式一：合并镜像（推荐）**

flash_download_tool 选 ESP32-C3，把 `merged.bin` 拖进去，地址填 `0x0`，Download。

**方式二：命令行**

```bash
esptool.py --chip esp32c3 -p /dev/tty.usbmodem* -b 460800 \
  write_flash 0x0 bootloader.bin 0x8000 partitions.bin 0x10000 firmware.bin
```

SuperMini 没有自动下载电路，如果报 `Failed to connect`：**按住 BOOT → 插 USB → 松开**，进下载模式再刷。

## 组装

1. 屏平放，**发光面朝上**
2. 棱镜以 45° 胶合面朝向观察者，坐在屏上，只盖住中间 25.4 mm
3. 棱镜以外露出的屏沿必须挡黑（固件已把最外 10 px 强制画黑，外壳再压一道边更稳）
4. 观察者从 45° 斜上方看，鱼悬浮在方块内

亮环境和暗环境差别很大。若棱镜是普通胶合（无分光膜），反射率只有 8~10%，需要关灯；棱镜背面贴黑绒布能提高对比。

## 串口命令（115200）

接上 USB，`pio device monitor` 或任意串口工具：

| 命令 | 作用 |
|---|---|
| `SET 1 GPY` | 第 1 号位放孔雀鱼，重启后生效 |
| `SET ALL NEO GPY GPY CLO BET` | 五个位一次设完 |
| `SHOW` | 看当前配置（含访客那一行） |
| `RESET` | 全部回到随机 |
| `HELP` | 列出所有鱼种代码 |
| `VIS SEA` | 立刻叫一只海马来（`VIS OCT` 章鱼，`VIS OFF` 送走，`VIS` 随机） |

新加的三个代码：`CLO` 小丑鱼、`BET` 斗鱼、`GOU` 蓝曼龙。虾和蟹不占位置，也不是鱼，它们常驻水草带，跟着固件一起来。海马和章鱼更不进编制——它们按自己的节奏来去，`VIS` 只是帮你跳过等待。

## 相对上游的三处改动

| 改动 | 位置 | 原因 |
|---|---|---|
| 画布 320×240 → **240×240** | `gfx.h`、`sim.h`、`lgfx_setup.h` | 方形屏 + 方棱镜；`setRotation(1)` 改为 `0` |
| 删掉 7 张水草背景照片（~1MB）→ **纯黑底** | `gfx.cpp` `fbBackdrop()`、删除 `bg565.cpp` | 照片会让整块屏发光，棱镜里变成一块亮板，鱼失去悬浮感 |
| 最外圈 10 px **强制黑** | `.ino` `maskBorder()` | 屏 27.72 mm 比棱镜 25.4 mm 宽，露出的 1.16 mm 边缘会直接漏光 |

顺带：删掉背景图后 flash 占用大幅下降，4MB 板子从"刚好"变成宽裕。

## 后来改的美术

| 改动 | 位置 | 原因 |
|---|---|---|
| **删掉 6 种灰调的鱼**（黑裙、鼠鱼、大和藻虾、银燕、玻璃猫、帆鳍玛丽） | `fish_art.cpp`、`rig.cpp`、`sim.cpp` | 24px 下它们的照片抠图在纯黑底上只剩灰糊，看不出是鱼。剩下 12 种：霓虹、5 个品系孔雀、小丑鳅、河豚、月光、斑马、火鳞、EBI 幼鱼 |
| **加一只海天使**（Clione limacina，40px，8 帧） | `clione.cpp`、`clione_art.h`、`tools/make_clione.py` | 它不是鱼，没有脊骨也没有尾鳍，走不了条带渲染，所以单独一条路径：按翅拍时钟贴 8 帧位图 |
| **加三条手绘鱼**（小丑鱼、斗鱼、蓝曼龙） | `rig.cpp`、`critter_fish_art.h`、`tools/make_critters.py` | 原项目的鱼是照片抠图，但原图早就不在仓库里了，新物种只能自己画；三条各补一种坦克里没有的东西：白条纹、大尾扇、冷色身体 |
| **加虾和蟹**（极火虾 ×2、迷你蟹 ×1） | `critters.cpp`、`critter_art.h`、`tools/make_critters.py` | 水草带此前是空的。两个都不游泳，也走不了条带渲染，所以和水母一样单独贴图；它们贴着草走，画在水草之后、鱼之前 |
| **加海马和章鱼两只稀客**（海马 18×28、章鱼 24×23，各 2 帧） | `visitors.cpp`、`visitor_art.h`、`tools/make_visitors.py` | 都不进鱼群：不占 16 个位子、不进抽取池。隔 90~240 秒来一只，在中层待 45~110 秒再游出去，两者永不同框 |

海天使的素材来自 [mochimochi-man/Aquarium_Clione_ESP32](https://github.com/mochimochi-man/Aquarium_Clione_ESP32)（MIT）：8 帧 96×96，`make_clione.py` 按覆盖率精确面积平均降到 40×40（颜色按 alpha 加权，否则边缘发黑），alpha 乘 2.2 —— 原素材翅膀只有 3~10（满分 32），在黑底上根本看不见。绘制顺序在背景水草之后、所有鱼之前，每帧只碰 ~340 个不透明像素。

尺寸改过一次：先做 48px，上机后在一缸 24~32px 的鱼旁边像个手掌大的东西，遂降到 40px。降采样因此从硬编码的 2×2 换成通用的面积平均（96→40 不是整数比），flash 也从 54KB 降到 37.5KB。

手绘的那五种走的是另一条路：`make_critters.py` 用 Pillow 在 10 倍画布上画矢量形状，再按 alpha 加权盒式降到实际尺寸 —— 跟照片 sprite 落在同一档柔度里。它们在 24px 上能读出来靠的是剪影和一个主色，所以挑物种时优先挑"轮廓不一样"的，而不是挑"好看"的。三条鱼进的是原来那五个位置的抽取池（`sim.cpp` 的 `MATE8` / `G9` / `MID7`），所以每缸的组合更多样，但鱼的总数不变（C3 每帧的预算就那么多）。

海马和章鱼是**稀客，不是居民**：它们不进那个抽出池，也不占 16 条鱼的任何一个位子，大部分时间根本不在缸里。状态机是「走开（90~240 秒）→ 进场 → 停留（45~110 秒）→ 离开」，一次只有一只，所以这一缸能容下两只这么大的动物而不显拥挤。海马竖着慢漂（4.5~6 px/s），靠下层；章鱼会「喷水冲刺」——每 4.5~10 秒加速 3.2 倍、持续 0.55 秒，冲刺时腕的动画也跟着快一倍。串口 `VIS SEA` / `VIS OCT` / `VIS OFF` 可以立刻召唤或送走一只，不用等那个间隔。

两者都走不了条带渲染，理由和海马本身一样：那个渲染器要求一条从吻到尾的轴、一道沿轴传播的波。海马是竖直的、尾巴卷在身下；章鱼是七条腕从一个毂上散开。硬塞进去只会得到一条躺着戴道具的鱼。所以都是两帧位图直接贴，绘制顺序在虾蟹之后、鱼之前——它们又大又浅，鱼从前面过是对的。

## 可能遇到的问题

**画面偏移、底部有一条残影** —— 部分 240×240 的 ST7789 面板有 80 行显存偏移。改 `lgfx_setup.h`：

```cpp
cfg.offset_y = 80;   // 或 0 / 80，试出来为止
```

**颜色反了（红蓝对调）** —— `cfg.rgb_order = true;`

**全白或全黑** —— 先查 BLK 有没有接 3V3，再查 USB 线是不是只能供电。

## 许可

上游为 MIT，本改造同样 MIT。原作者：mochimochi-man（X: @MochimochimanEX）。
