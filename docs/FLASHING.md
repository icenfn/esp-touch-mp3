# 只烧录，不在本地编译

适用 **ESP32-S3-Touch-AMOLED-2.06 N32R8（32MB Flash / 8MB PSRAM）**。

1. 在 GitHub Actions 的成功运行中下载固件 artifact，解压并进入 `dist/`。
2. 按住 BOOT 接入 USB，松开 BOOT；选择实际串口。建议先备份原固件和 NVS。首次烧录将替换应用与分区表；如果已有数据布局不同，请先备份。
3. 电脑仅安装烧录工具：

```sh
python -m pip install 'esptool>=4.8,<5'
python -m esptool --chip esp32s3 --port PORT --baud 460800 write_flash 0x0 esp-touch-mp3-n32r8.bin
```

把 `PORT` 换成 `COM5`、`/dev/ttyACM0` 等实际端口。合并镜像地址为 **0x0**，**不要**把合并镜像写到 0x10000。

也可以使用官方 Flash Download Tool：ESP32-S3 / USB或UART，加载合并镜像到 `0x0`，32MB Flash，QIO；优先遵循产物 `flasher_args.json` 参数。无需执行 `idf.py flash`，避免触发本地构建。

校验下载完整性：

```sh
sha256sum -c SHA256SUMS
```

烧录不需要擦除整片 Flash。常规升级保留 NVS；如需恢复出厂设置，应先备份，勿误擦 SD 卡。不要在低电量或电源不稳时烧录。

## 开机

- FAT32 SD 卡内创建 `/Music/`，放入无 DRM 的 MP3 或 AAC M4A。
- 开机在音乐页扫描；无 SD 卡仍可进入设置。
- 时间未设置/RTC 振荡停止时显示 `--:--`，在“设置 → 系统”设置完整日期时间。
- 首次用 20–40% 音量试音，测试录音 10 秒，确认生成 WAV 可回放后再长时间录音。
- 不支持热插拔；停止音频、取消预约并关机后取卡。
