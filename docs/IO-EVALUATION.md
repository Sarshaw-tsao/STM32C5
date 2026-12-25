# STM32C562RE Nucleo — AM32 Bootloader IO 評估

日期：2026-12-25。狀態：文件評估，未上板、未編譯。
2026-12-25 查證併入：PA9 AF、USART1 HDSEL、Flash 幾何與
64K 佈局 page 邊界已查證（§2.1、§2.4）；未確認事項逐項標註（§4）。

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
| **PA9** | AF7 = USART1_TX、AF1 = TIM1_CH2 capture、AF4 = TIM15_CH1N、AF8 = TIM5_ETR（DS14927 Table 14 查證） | morpho 引出，板上負載待 schematic 核對（§4） | **首選**：USART1 half-duplex 單線，RX/TX 同腳，且同腳有 timer capture，雙向 DShot 不必先天放棄 |
| PA2/PA3 | USART2_TX/RX，AF7（查證） | STLINK VCOM 占用 | 不用，保留 debug console |
| PA0/PA1 | UART4_TX/RX（AN6274 表確認） | Arduino A0/A1 類比腳 | 備選 |
| PB10/PB1 | USART3_TX/RX（Betaflight ACROBOC562 target，二手來源待核對） | morpho 引出 | 備選 |

USART1 HDSEL 已查證存在（RM0522 §43.5.16）：CR3.HDSEL 選
single-wire half-duplex，TX 腳同時收發；LINEN/CLKEN/SCEN/IREN
必須清零。USART1 在 C55x/C56x 是 Full 實作。若 HDSEL 不順，
退回 MCXA174 已驗證的純 GPIO bitbang（任意腳，PA9 照用）；
HDSEL 與 TIM1_CH2 capture 留給 app 雙向 DShot 階段。

### 2.2 LED 與按鍵

| 功能 | 腳位 | 備註 |
|---|---|---|
| User LED（綠） | **PA5**（Arduino D13） | ST 官方教學確認；與 SPI1_SCK 共用，不同時用 SPI1 即可。極性待上板確認（Nucleo 慣例高亮，未確認） |
| User button | PC13 | ST 官方教學確認，EXTI 下降緣 |

只有一顆 LED，MCXA174 的 RGB 三色編碼要改成閃爍次數/節奏編碼，
且每種圖案單一意義、版本標記圖案與狀態圖案互斥（12-24 教訓）。
LED 極性未確認：最小映像用「亮 200 ms / 滅 800 ms」不對稱圖案，
一眼分得出極性反沒反，同時驗 tick。

### 2.3 時鐘與 timer tick

- HSE 24 MHz 板上現成，PLL 到 144 MHz 或直接用 HSI 144 MHz ±1%。
  bootloader bitbang 19200 對 ±1% 容忍度夠（MCXA174 auto-baud
  clamp 49–55 µs/bit 已涵蓋），但 timer tick 基準必須實測，
  不能假設（MCXA174 FRO_LF_DIV 假設錯誤浪費半天）。
- 更正（2026-12-25 下午，RM0522 §9.4）：reset 後 SYSCLK =
  HSIDIV3 = 144/3 = 48 MHz，不是 144 MHz（那是 HSI 振盪器頻率）。
  最小映像以 48 MHz 算 SysTick、不用先碰 PLL/HSE 就能驗 tick；
  HSI ±1% 在 auto-baud clamp 49–55 µs/bit 覆蓋範圍內。
- 建議：SysTick 或 basic timer 做 1 µs tick，上板先用 LED
  不對稱閃爍（200/800 ms）驗證 tick 與極性，再進協定。

### 2.4 Flash 佈局

- Flash 幾何已查證（DS14927 §3.4.1、RM0522 §6.2）：512 KB、
  2 bank RWW、每 bank 32 × 8 KB page；user data flash 64 KB =
  2 bank × 16 × 2 KB sector；user area 以 128-bit（16 B
  quad-word）programming、8 KB page erase。
- EDATA 64 KB EEPROM 模擬區是現成的 settings 區候選，
  但 AM32 configurator 的 EEPROM 位址是佈局相對值，
  要配合 signature 一起設計，不能直接套。
- **先用上游原生 64K 等效佈局起步**（bootloader 16 KB、
  app 0x4000 offset、EEPROM 0xE000 offset），configurator
  搜尋通了再擴大。MCXA174 外推 256K FLASH_SIZE_CODE 0x17
  不被認得、縮回 64K 才通，同一錯誤不犯第二次。
- 64K 佈局對齊已查證：bootloader 0x0000–0x3FFF = page 0–1、
  app 0x4000 = page 2 起、EEPROM 0xE000 = page 7 起，三個邊界
  都是 8 KB page 邊界，不會跨 page 誤擦。注意 settings 若用
  主 flash 0xE000，每次更新要擦整 8 KB page，且 128-bit 單位
  不能局部重寫同一 quad-word；EDATA 是現成替代，但 EDATA_EN
  option byte 未確認前不碰（§3.9）。
- C5 signature / FLASH_SIZE_CODE：am32-configurator 上游支援
  清單（F051/G071/GD32E230/AT32F415/F421/MCXA133）沒有 C5，
  signature 幾乎確定要新增，configurator 端也要配合；搜尋
  階段先借用已知 STM32 variant 碼做 search-only 測試
  （禁止刷 fw，12-23 教訓）。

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

2026-12-25 查證後已移除：PA9 AF（AF1 TIM1_CH2 / AF7 USART1_TX）、
USART1 HDSEL 存在、Flash 幾何（8 KB page、128-bit program）、
64K 佈局 page 邊界對齊、reset SYSCLK = HSIDIV3 48 MHz（更正見 §2.3）。仍未確認：

- PA5 LED 極性（Nucleo 慣例高亮，C562RE 板未查到官方明文；
  最小映像 200/800 ms 圖案判讀）
- Nucleo schematic 上 PA9 是否有其他板上負載（上板前量一次
  對地/對 3.3 V 阻抗）
- am32-configurator 對 C5 signature 的支援（上游清單無 C5，
  幾乎確定要新增）
- 8 KB page erase 實際耗時（未查到 datasheet 明文；若超過 FC
  約 40 ms ACK 窗口，靠冪等寫入 + retry 落地，第一次刷 fw
  時盯這一點）
- dual-bank 切換方式
- HAL2 vs 暫存器直寫的取捨（bootloader 建議暫存器直寫，
  體積小、無 HAL 版本漂移；app 再評估）

## 5. 來源

- ST DS14927 STM32C562xx datasheet：https://www.st.com/resource/en/datasheet/stm32c562ce.pdf
- ST 產品頁：https://www.st.com/en/microcontrollers-microprocessors/stm32c562re.html
- Zephyr NUCLEO-C562RE：https://docs.zephyrproject.org/latest/boards/st/nucleo_c562re/doc/index.html
- AN6274 STM32C5 硬體開發：https://embedded.fel.cvut.cz/sites/default/files/procesory/STM32/AN6274_Started_STM32C5_Hardware_Development.pdf
- ST Community NUCLEO-C562RE 教學（PA5 LED / PC13 按鍵 / PA2-PA3 VCOM）
- DS14927 Table 14 AF 表：https://www.st.com/content/st_com/en/technical-documents/stm32c562ce_asset/chunk-009-topic-stm32c5xx-db-ds-alternate-functions.html
- RM0522 §43.5.16 USART HDSEL（內容鏡像，正式版以 ST 官網 RM0522 為準）：https://docs.dirba.io/rm0522-stm32c5/43-universal-synchronous-asynchronous-receiver-transmitter-usar/
