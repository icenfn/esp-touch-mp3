# esp-touch-mp3

面向 **Waveshare ESP32-S3-Touch-AMOLED-2.06 N32R8** 的离线音乐 / 录音触摸终端。

![带壳界面设计预览](docs/preview.svg)

> 图为按当前界面结构绘制的带壳设计预览，不是实机照片，也不是固件截图。外壳仅为概念设计，没有提供可打印 CAD/STL。**固件需按 [实机验收清单](docs/TEST_PLAN.md) 验证，不能用 CI 编译成功代替硬件测试。**

## 功能

| 模块 | 当前实现 |
|---|---|
| 状态栏 | 子页面返回、居中时间、AXP2101 电量百分比内嵌电池图形；无电池/读取失败显示 `--` |
| 音乐 | 递归扫描 `/Music/`、搜索、收藏、MP3 / M4A / WAV 解码、板载扬声器输出 |
| 播放模式 | 顺序播放（末尾停止）、单曲循环、硬件熵源随机播放（无取模偏差、不连续重复当前曲目）、随机历史回退 |
| 媒体信息 | 文件名标题、同名 LRC 同步歌词、同名或目录封面 JPEG/PNG |
| 定时关闭 | 15 / 30 / 60 分钟、自定义 0–1440 分钟；结束后停止音频、落盘录音，再请求 PMU 关机 |
| 录音 | ES7210 双麦混音至 24kHz / 16-bit / mono WAV；倒计时开始 + 时长结束可同时设置；2 / 30 / 60 分钟及自定义；文件重命名 |
| 文件管理 | SD 目录浏览、新建目录、重命名、删除文件/空目录、文本预览、支持录音回放 |
| 输入法 | 所有文本框复用输入服务；26 键 / 9 键 / 数字符号；中/英切换；拼音候选、9 键拼音、英文多击输入 |
| 设置 | NVS 持久化音量、亮度、字号、录音目录、噪声门、省电、播放模式、收藏 |
| 系统 | PCF85063 RTC 日期时间设置/读取（UTC+8）、空闲调暗、放电趋势续航估算、版本信息 |

### 硬件限制和明确未实现的内容

- **ESP32-S3 无经典蓝牙 A2DP，不能直接连接普通蓝牙耳机。** 蓝牙页面说明此限制，不伪造扫描、配对或延时关闭功能；需要外置音频发射模块才能扩展。
- M4A 是容器，不保证所有编码都能播放。本版目标是**无 DRM 的 AAC-LC / HE-AAC M4A**；当前播放链路仅接受解码后的 **8–96kHz、16-bit、1/2 声道 PCM**。不支持加密媒体。
- 封面和歌词为**外置同名文件**，未解析 ID3 / MP4 内嵌封面、歌词或歌手标签；不提供拖动进度跳播。
- 中文输入内置的是**精简词库**，不是 Android 级别输入法；支持拼音精确/前缀候选，不支持智能分词、联想学习、模糊音。可在 SD 卡添加词库。
- UI 使用 Noto Sans CJK SC 的 LVGL 14px / 16px 字体子集，覆盖 GB2312 一级常用字、标点及应用内中文字符串；个人媒体标题中的生僻字仍依靠 CJK fallback，极少数字符可能显示占位符。
- “降噪”是**简单噪声门**，不是 AI 降噪。LingASR 是参考项目，本版不集成语音识别，不下载或冒充已集成其 Release SDK。
- 不支持 SD 热插拔、OTA、后台跨关机录音预约。USB 供电时 PMU 可能不能完全切断电源，定时至少停止音频并熄屏。

## 开发环境选择

- ESP-IDF **v5.5.5**：与官方 factory 当前选择一致；暂不同时适配 6.x。
- LVGL **9.5.0**；音频 `espressif/esp_audio_codec` **2.7.0**；`esp_codec_dev ~1.5`。
- 本地保留官方 factory 修订版 BSP 和 `bsp_extra`，包含 ES8311 STD TX / ES7210 4-slot TDM RX、共享音频资源管理和 QSPI 刷新修正。
- **32MB QIO Flash + 8MB OPI PSRAM**。不要把此分区表烧到 N16R8 / N8R8 设备。
- `dependencies.lock` 已从云端解析结果归档到仓库；直接与传递依赖均锁定。构建产物也附带该次实际依赖锁文件。

## SD 卡准备

使用 FAT32。设备内挂载点为 `/sdcard`，以下是 SD 卡根目录（**不要再建一层 sdcard**）：

```text
/
├── Music/
│   ├── 夜空.mp3
│   ├── 夜空.lrc             # UTF-8、标准 [mm:ss.xx] 时间戳
│   ├── 夜空.jpg             # 或 .png，推荐 256×256
│   └── 专辑/
│       ├── demo.m4a
│       └── cover.jpg
├── Recordings/              # 默认录音目录，可在设置修改
└── System/
    └── pinyin.tsv           # 可选，自定义拼音词库
```

词库每行 `小写完整拼音<空格或Tab>中文词`，例如：

```text
wangyiyun 网易云
wodege 我的歌
```

内置 + 自定义总计最多 6000 条，文件最多读取 512 KiB。插卡启动或“设置 → SD 卡 → 挂载 / 重新扫描”时加载。

### 容量和保护

- 最多扫描 1500 首；递归深度 12；单目录最多保留 512 个待递归子目录；超限或不可读目录会提示部分扫描。
- 单个路径小于 512 字节；列表每页 40 首；文件目录最多显示前 500 项。
- 收藏最多 256 首；设置和收藏合计最多 24 KiB，超限或 NVS 写入失败会提示，收藏会回滚本次更改。
- 播放/录音/预约/扫描期间禁用文件改名和删除。删除需要确认；不递归删除目录，不提供格式化按钮。
- 录音先写 `.wav.part`，每 5 秒更新 WAV 头并同步，正常停止后改成 `.wav`。异常掉电可能留下 `.part`，不会自动覆盖；可在电脑上修复/检查后改名。仍可能损失缓存内数据，应正常停止后再断电。
- 单次录音最多约 3.5 GiB（约 21.7 小时），防止超出 WAV/FAT32 文件长度边界。
- 封面最大 512 KiB、最多 262144 像素、宽高各 ≤1024，仅接受基线 JPEG / 非交错 PNG；加载前校验尺寸以控制内存。建议 256×256 或 ≤410×502。

## 云端构建、下载、烧录

**不需要、也不要在本地编译。** 推送代码或在 GitHub **Actions → Firmware → Run workflow** 触发：

1. 在 GitHub Runner 安装 **ESP-IDF v5.5.5 + 仅 ESP32-S3 工具链**，执行 `idf.py set-target esp32s3` 和 `build`。避免全目标 Docker 镜像占满 Runner 磁盘。
2. 打包合并固件、分体固件、烧录参数、配置、校验和与依赖锁文件。
3. 在成功的运行中下载 `esp-touch-mp3-n32r8-<commit>` artifact，固件位于 `dist/`。
4. 按 [FLASHING.md](docs/FLASHING.md) 在本地**只烧录**；不调用任何本地构建命令。

`Core tests` 工作流在 GitHub 编译并运行独立 C++ 核心测试（路径边界、LRC、T9、随机采样、WAV 头），开启 ASan/UBSan。编译失败时也尽量上传日志，便于定位。

## 代码结构

```text
main/
  main.cpp       启动与硬件熵源
  core.*         可移植路径、歌词、T9、WAV、随机采样逻辑
  storage.*      SD / 扫描 / 文件操作 / NVS
  audio.*        单一音频工作任务、命令队列、解码和录音
  board.*        共用 I2C 上的 PMU / RTC
  ime.*          文本框输入服务及候选词
  ui.*           Android / Material 深色风格页面、状态栏、底部导航
components/      保留上游许可的官方板级代码
tests/           云端核心单元测试
.github/workflows/  云端固件和测试
```

音频工作任务独占打开的媒体文件、解码器和 Codec；UI 通过有界队列发命令、通过互斥快照读取状态。扫描由独立低优先级任务执行。所有 LVGL 调用在 BSP 显示锁或 LVGL 回调线程内执行。

## 验证状态

以仓库 **Actions 的实际结果**为准；开发环境不运行编译。项目无连接的实物板卡，触摸方向、音频采样率切换、双麦声道映射、RTC/PMU 行为与断电恢复仍需 [TEST_PLAN.md](docs/TEST_PLAN.md) 实机验收。

## 参考与许可

- [微雪板卡资料](https://docs.waveshare.net/ESP32-S3-Touch-AMOLED-2.06/Resources-And-Documents/)
- [官方 factory](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/tree/main/examples/factory)
- [Espressif 音频 Codec](https://components.espressif.com/components/espressif/esp_audio_codec)
- [LingASR 参考](https://github.com/LingCoreX-AI/LingASR)

原创应用代码采用 MIT；Noto Sans CJK SC 字体遵循 OFL 1.1；上游组件及二进制音频库各自许可不变，见 [THIRD_PARTY.md](THIRD_PARTY.md) 和 [字体许可说明](THIRD_PARTY_FONTS.md)。本项目不包含音乐内容和商业平台服务。
