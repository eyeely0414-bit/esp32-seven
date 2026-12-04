# ESP32-S3 计数器原型测试

日期：2026-12-04

这是一份独立的 PlatformIO 测试程序，用 ESP32-S3 读取 KY-024 霍尔模块的 DO 输出、在 ST7789 屏幕显示计数，并通过 MAX98357A 在每次计数后播放短提示音。它不替换仓库根目录的语音程序。

## 接线

所有模块共地；插拔导线前先断开 ESP32 USB。

| 模块 | 引脚 | ESP32-S3 / 电源 |
|---|---|---|
| KY-024 | VCC | 3V3 |
| KY-024 | GND | GND |
| KY-024 | DO | GPIO18 |
| MAX98357A | VIN | 5V |
| MAX98357A | GND | GND |
| MAX98357A | SD | 3V3（使能功放） |
| MAX98357A | BCLK | GPIO15 |
| MAX98357A | LRC | GPIO16 |
| MAX98357A | DIN | GPIO7 |
| MAX98357A | GAIN | 悬空 |
| 扬声器 | 两根线 | MAX98357A 的 `+`、`-` 输出端 |
| ST7789 240×240 | SCK / MOSI | GPIO21 / GPIO47 |
| ST7789 240×240 | DC / RST / CS / BL | GPIO40 / GPIO45 / GPIO41 / GPIO42 |

## 功能

- 霍尔模块 DO 的下降沿计数；中断去抖 50 ms。
- 每次计数后屏幕刷新，并播放 880 Hz、140 ms 短音。
- 串口波特率 115200；`t` 测试音、`c` 查询计数、`r` 清零。

## 编译与烧录

```sh
pio run
pio run -t upload --upload-port <ESP32-S3串口>
pio device monitor -p <ESP32-S3串口> -b 115200
```

本原型已实测：屏幕同步计数、扬声器每次计数播放短音。功放的 SD 脚接到 3V3 后才正常发声；VIN 保持 5V。
