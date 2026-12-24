# STM32C562RE Nucleo — AM32 Bootloader IO 評估

日期：2026-12-25。狀態：文件評估，未上板、未編譯。
未確認事項逐項標註，AF 編號除註明查證者外一律待 datasheet DS14927 核對。

## 1. 晶片與板子

| 項目 | 值 | 來源 |
|---|---|---|
| 板子 | NUCLEO-C562RE，Nucleo-64，Arduino Uno V3 + ST morpho | Zephyr board 文件 |
| MCU | STM32C562RET6，LQFP64，52 I/O | ST datasheet DS14927 / Zephyr |
| 核心 | Cortex-M33 + FPU，最高 144 MHz，8 KB I-Cache | DS14927 |
| Flash | 512 KB dual-bank（2 bank read-while-write），ECC | DS14927 |
| SRAM | 128 KB（64+64，含 64 KB ECC） | DS14927 |
| EEPROM 模擬區 | 64 KB user data flash（EDATA，2 bank × 16 × 2 KB sector） | DS14927 |
| 時鐘 | 板上 HSE 24 MHz、LSE 32.768 kHz；HSI 144 MHz ±1% | Zephyr / DS14927 |
| 除錯 | 板上 STLINK-V3EC（VCOM + mass storage） | Zephyr |
| 其他 | USB FS Type-C、CAN FD 收發器（CN18）、user LED ×1、按鍵 user/reset/boot | Zephyr |

對照 AM32 bootloader 需求：bootloader 本體約 5.4 KB（MCXA174 實測
PROGRAM_FLASH 5420 B），app 約 40 KB（64K 佈局）。512 KB Flash /
128 KB SRAM 綽綽有餘，瓶頸不在容量，在 configurator 認不認得
新 MCU signature（見 §4）。

## 2. IO 評估

### 2.1 訊號腳（單線半雙工，bootloader 19200 8N1 bitbang + app DShot）

AM32 bootloader 是 GPIO bitbang，任意腳可做；但 app 雙向 DShot 需要
timer input capture + 同腳 TX 能力（MCXA174 的教訓：P1_6 無 SDI，
雙向不通）。STM32 上等效做法是 USART half-duplex（HDSEL 單線）
或 timer capture + GPIO 切換 TX。候選：

| 候選 | 功能 | 板上衝突 | 判定 |
|---|---|---|---|
| **PA9** | USART1_TX（AN6274 系統 bootloader 表確認 PA9/PA10） | morpho 引出，無板上功能占用（待 schematic 核對） | **首選**：USART1 half-duplex 單線，RX/TX 同腳 |
| PA2/PA3 | USART2_TX/RX，AF7（查證） | STLINK VCOM 占用 | 不用，保留 debug console |
| PA0/PA1 | UART4_TX/RX（AN6274 表確認） | Arduino A0/A1 類比腳 | 備選 |
| PB10/PB1 | USART3_TX/RX（Betaflight ACROBOC562 target，二手來源待核對） | morpho 引出 | 備選 |

注意：PA9 的 timer capture AF、USART1 HDSEL 在 C5 的確切行為
**未確認**，寫程式前查 DS14927 AF 表與 RM 的 USART 章節。
若 HDSEL 不順，退回 MCXA174 已驗證的純 GPIO bitbang
（任意腳，PA9 照用）。

### 2.2 LED 與按鍵

| 功能 | 腳位 | 備註 |
|---|---|---|
| User LED（綠） | **PA5**（Arduino D13） | ST 官方教學確認；與 SPI1_SCK 共用，不同時用 SPI1 即可。極性待上板確認（Nucleo 慣例高亮，未確認） |
| User button | PC13 | ST 官方教學確認，EXTI 下降緣 |

只有一顆 LED，MCXA174 的 RGB 三色編碼要改成閃爍次數/節奏編碼，
且每種圖案單一意義、版本標記圖案與狀態圖案互斥（12-24 教訓）。

### 2.3 時鐘與 timer tick

- HSE 24 MHz 板上現成，PLL 到 144 MHz 或直接用 HSI 144 MHz ±1%。
  bootloader bitbang 19200 對 ±1% 容忍度夠（MCXA174 auto-baud
  clamp 49–55 µs/bit 已涵蓋），但 timer tick 基準必須實測，
  不能假設（MCXA174 FRO_LF_DIV 假設錯誤浪費半天）。
- 建議：SysTick 或 basic timer 做 1 µs tick，上板先用 LED 1 Hz
  閃爍驗證 tick，再進協定。

### 2.4 Flash 佈局

- Flash base 0x08000000，512 KB dual-bank；sector 大小與
  program 單位（16 B quad-word 為二手來源）**待 RM 核對**。
- EDATA 64 KB EEPROM 模擬區是現成的 settings 區候選，
  但 AM32 configurator 的 EEPROM 位址是佈局相對值，
  要配合 signature 一起設計，不能直接套。
- **先用上游原生 64K 等效佈局起步**（bootloader 16 KB、
  app 0x4000 offset、EEPROM 0xE000 offset），configurator
  搜尋通了再擴大。MCXA174 外推 256K FLASH_SIZE_CODE 0x17
  不被認得、縮回 64K 才通，同一錯誤不犯第二次。
- C5 signature / FLASH_SIZE_CODE 在 am32-configurator
  `src/mcu.ts` 是否存在**未確認**；不存在的話需要新 signature，
  且 configurator 端也要配合，搜尋階段先借用已知 STM32
  variant 碼做 search-only 測試（禁止刷 fw，12-23 教訓）。

## 3. 從 MCXA174 帶過來的已驗證修正（直接套用，不重踩）

1. Auto-baud clamp 49–55 µs/bit；payload 接收期間凍結校準
   （FC inter-byte gap 會把 TX 拖慢）。
2. TX 用 RX 校準速率，不用 nominal（nominal 版 FC 連線直接斷）。
3. ACK stop bit 保持 1 bit time；2 bit 會吃掉下一指令 start edge。
4. FC PROG_FLASH ACK 窗口只有約 40 ms：寫入必須冪等
   （目標已是相同資料直接回成功）、sector 全 0xFF 跳過 erase、
   verify 用 memcmp 不用全掃描；erase 超窗靠 retry 落地。
5. BootInit 簽名串流掃描（每 byte 後檢查最後 9 bytes），
   不用固定偏移、不用 burst-end decode。
6. Verify 前清 cache（C5 有 8 KB I-Cache，同 LPCAC 教訓）。
7. 診斷不能被被測程式自己觸發；LED 圖案互斥；等待圖案即版本標記。
8. 完整檔案覆蓋交付，不用 patch（上游版本漂移教訓）。
9. 先最小 LED 映像證明板子，再上 bootloader；
   移植母本的 init 路徑逐行 diff（MCXA174 的 IFR0 直讀就是
   母本帶入的雷；C5 對應風險是 TrustZone/RDP/flash 保護設定，
   未確認前不碰 option bytes）。

## 4. 未確認清單

- PA9 timer capture AF、USART1 HDSEL 行為、LED 極性
- Flash sector 大小、program 單位、dual-bank 切換方式
- am32-configurator 對 C5 signature 的支援
- HAL2 vs 暫存器直寫的取捨（bootloader 建議暫存器直寫，
  體積小、無 HAL 版本漂移；app 再評估）
- Nucleo schematic 上 PA9 是否有其他板上負載

## 5. 來源

- ST DS14927 STM32C562xx datasheet：https://www.st.com/resource/en/datasheet/stm32c562ce.pdf
- ST 產品頁：https://www.st.com/en/microcontrollers-microprocessors/stm32c562re.html
- Zephyr NUCLEO-C562RE：https://docs.zephyrproject.org/latest/boards/st/nucleo_c562re/doc/index.html
- AN6274 STM32C5 硬體開發：https://embedded.fel.cvut.cz/sites/default/files/procesory/STM32/AN6274_Started_STM32C5_Hardware_Development.pdf
- ST Community NUCLEO-C562RE 教學（PA5 LED / PC13 按鍵 / PA2-PA3 VCOM）
