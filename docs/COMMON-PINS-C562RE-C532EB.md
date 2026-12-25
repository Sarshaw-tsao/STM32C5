# NUCLEO-C562RE (EVB) × STM32C532EB 共用腳位評估

日期：2026-12-25。狀態：文件評估，未上板、未編譯。
結論先講：**原 IO 評估的 PA9 訊號腳不能共用**——STM32C532EB 是
UFQFPN24，PA9 根本沒有 bond 出來。改用 **PA15** 後，bootloader
同一映像兩邊跑的路線成立：PA15 兩顆晶片 AF 完全相同
（AF11 = USART1_TX、AF1 = TIM2_CH1 capture），LED 的 PA5 也兩邊
都有。差異只剩 Flash/SRAM 容量與周邊數量，bootloader 用到的
子集（GPIO、USART1、TIM2、Flash、SysTick）兩邊都有且同屬
RM0522。

## 1. STM32C532EB 是什麼

不是 EVB 板名，是晶片型號（完整訂購料號 STM32C532EBU6）：

| 項目 | STM32C532EB(U6) | NUCLEO-C562RE 上的 STM32C562RET6 |
|---|---|---|
| 系列 | STM32C53x（C532 = 含 dual FDCAN） | STM32C562 |
| 封裝 | UFQFPN24，4×4 mm，16 GPIO | LQFP64，52 GPIO |
| Flash | 128 KB dual-bank | 512 KB dual-bank |
| SRAM | 64 KB（含 32 KB ECC） | 128 KB（含 64 KB ECC） |
| 核心 | Cortex-M33 + FPU，144 MHz，8 KB I-Cache | 同 |
| USART | 2（USART1/2 Full）+ 2 UART + LPUART | 3 USART + 2 UART + LPUART |
| ADC | 1× 12-bit | 2× 12-bit |
| FDCAN | 2 | 1 |
| EDATA | 64 KB user data flash | 64 KB |
| 參考手冊 | RM0522（C5 全系列共用） | RM0522 |
| Datasheet | DS15125 | DS14927 |

來源：ST eStore STM32C532EBU6（128 KB / 64 KB / UFQFPN24）、
DS15125 Table 1、DS14927、RM0522 相關文件清單。

## 2. UFQFPN24 實際 bond 出來的腳（DS15125 Figure 5）

| Pin | 名稱 | Pin | 名稱 |
|---|---|---|---|
| 1 | PH0-OSC_IN | 13 | VDD |
| 2 | PH1-OSC_OUT | 14 | PB15 |
| 3 | NRST | 15 | PA11 |
| 4 | VREF+ | 16 | PA12 |
| 5 | PA0 | 17 | PA13 (SWDIO) |
| 6 | PA1 | 18 | PA14 (SWCLK) |
| 7 | PA2/PA3（multibond） | 19 | PA15 |
| 8 | PA4/PA5（multibond） | 20 | PB3 |
| 9 | PA6/PA7/PC4（multibond） | 21 | PB4 |
| 10 | PB0 | 22 | PB5 |
| 11 | PB1/PB2（multibond） | 23 | PB7 |
| 12 | VCAP | 24 | PB8-BOOT0 |
| 25 | Exposed pad = GND（須焊地） | | |

沒有 bond 的關鍵腳：**PA9、PA10、PA8、PC13**（EVB 的訊號首選
與 user button 在 C532EB 都不存在）、PB6、PB9、PB10、PC0–PC3 等。

Multibond 注意：同一 package pin 接多個 die pad（如 pin 8 =
PA4+PA5）。用其中一個 pad 時，其他 pad 必須保持不驅動
（analog/輸入），否則短路互打。這是 C532EB 特有、EVB 上
不存在的約束，韌體 init 要 explicitly 處理（見 §4）。

## 3. 共用腳位表（bootloader 需要的）

| 功能 | 共用腳 | C532EB | EVB (NUCLEO-C562RE) | 判定 |
|---|---|---|---|---|
| 訊號（單線） | **PA15** | pin 19，AF11 USART1_TX、AF1 TIM2_CH1 | morpho CN7-17，AF 相同（DS14927 Table 14） | **首選**：USART1 HDSEL 單線 + TIM2 capture 同腳，雙向 DShot 保留；JTDI 內部 pull-up，SWD 不受影響 |
| 訊號（備選） | PB3 | pin 20，AF11 USART1_TX、AF1 TIM2_CH2 | Arduino D3 + morpho，AF 相同 | 備選：EVB 接線方便；JTDO/TRACESWO pull-up |
| 訊號（備選） | PA6 | pin 9 multibond，AF7 USART1_TX（capture 靠同 pin 的 PA7 pad TIM15_CH1） | Arduino D12，AF7 USART1_TX | 不建議首選：multibond 三 pad（PA6/PA7/PC4）管理複雜 |
| 訊號（淘汰） | PA2 | pin 7 multibond，AF7 USART2_TX、AF1 TIM2_CH3 | STLINK VCOM 占用 | 淘汰：EVB 上衝突 |
| 訊號（淘汰） | PA11 | pin 15，AF0 USART2_TX | USB DM（Type-C） | 淘汰：EVB 上衝突 |
| LED | **PA5** | pin 8 multibond（PA4 pad 須不驅動） | Arduino D13 + 板上綠 LED | 共用成立；極性兩邊各自確認（EVB 待最小映像判讀，產品板由電路決定） |
| SWD | PA13/PA14 | pin 17/18 | STLINK-V3EC 板上 | 共用，標準 |
| NRST | NRST | pin 3 | 板上 reset 按鍵 | 共用 |
| BOOT0 | PB8 | pin 24（PB8-BOOT0） | morpho + boot 按鍵 | 共用；產品板 BOOT0 拉低，option byte BOOT_SEL 未確認前不碰 |
| 電源 | VDD/VSS/VCAP/VREF+ | VDD pin 13、VCAP pin 12、exposed pad GND | 板上供電 | 產品板需 VCAP 2.2 µF、VDD 去耦（DS15125 電源方案） |

## 4. 同一映像兩邊跑的條件與差異處理

成立條件（bootloader 子集）：
- 只用 GPIOA/B、USART1、TIM2、SysTick、Flash 控制器——
  兩顆都有，RM0522 同一本，暫存器位址預期相同
  （**未逐項核對 base address，上板前用兩邊 CMSIS header diff**）。
- Flash 佈局用 64K 等效（bootloader 16 KB、app 0x4000、
  EEPROM 0xE000）：C532EB 128 KB 裝得下，且整組落在前 64 KB。
  C562 的 8 KB page 邊界對齊已查證；C53 的 page 大小
  **未在 DS15125 查到明文**（預期同為 8 KB，未確認）。
- SRAM linker 上限壓到 64 KB（C532EB 上限），SP 不超過
  0x20010000；EVB 上多出來的 64 KB 不用。
- 時鐘用 HSI（兩邊都有 144 MHz ±1%、reset HSIDIV3 48 MHz）；
  不依賴 EVB 的 24 MHz HSE（C532EB 產品板未必有晶體，
  PH0/PH1 可留空或當 GPIO，**未確認產品板設計**）。

差異處理：
- Multibond pad 管理：PA5 LED 時 PA4 設 analog；若用 PA6
  訊號，PA7/PC4 同理。EVB 上這些腳是獨立的，同一份 init
  在 EVB 上把 PA4 設 analog 無害——**init 寫法以 C532EB
  約束為準，EVB 相容**。
- PA15/PB3 的 JTAG 預設功能與內部 pull-up：init 時切 AF
  即可，SWD（PA13/PA14）保留除錯。
- Device ID / signature：C53 與 C56 的 IDCODE 預期不同
  （**未確認**）；AM32 deviceInfo signature 本來就要新增，
  建議兩顆共用同一個 signature + 64K 佈局，configurator
  視為同一 target，app 韌體自行分辨（或 app 也只用共用子集）。
- App 層差異不在 bootloader 範圍：ADC 數量（1 vs 2）、
  FDCAN 數量（2 vs 1）、USART3（C532EB 無）——app 移植時
  另行評估，gate/comparator 腳位分配以 UFQFPN24 的 16 GPIO
  為準回推 EVB 驗證，不要反過來。

## 5. 對原 IO 評估的修正

- `docs/IO-EVALUATION.md` §2.1 的 PA9 首選**只適用 EVB 單獨
  驗證**；若目標是 C532EB 產品，訊號腳改 PA15，EVB 驗證也
  直接用 PA15（morpho CN7-17 接線），避免驗證完換腳重驗
  （MCXA174 P1_2→P1_6 換腳教訓）。
- PA5 LED、64K 佈局、九項 MCXA174 修正、未確認清單不變；
  新增未確認：C53 flash page 大小、兩邊暫存器 base address
  diff、IDCODE、產品板 HSE 有無、PA15 在 EVB schematic 的
  板上負載（morpho 引出，預期無負載，未查 schematic 明文）。

## 6. 來源

- DS15125 STM32C53xxx datasheet（Figure 5 UFQFPN24 pinout、
  Table 1、Table 12 AF）：https://log.st.com/resource/en/datasheet/stm32c531cc.pdf
- ST eStore STM32C532EBU6：https://estore.st.com/en/stm32c532ebu6-cpn.html
- DS14927 Table 14 AF（PA15/PB3/PA6）：https://www.st.com/content/st_com/en/technical-documents/stm32c562ce_asset/chunk-009-topic-stm32c5xx-db-ds-alternate-functions.html
- RM0522（C53/C56 共用，USART1 Full 兩邊皆是）：https://docs.dirba.io/rm0522-stm32c5/44-low-power-universal-asynchronous-receiver-transmitter-lpuart/
  （內容鏡像，正式版以 ST 官網 RM0522 為準）
- NUCLEO-C562RE morpho/Arduino 腳位：第三方板文件
  https://sniffylab.com/documents/datasheets/Nucleo-C562RE_Module_Datasheet.pdf
  （PA15 = CN7-17、PB3 = D3、PA6 = D12、PA5 = D13；
  正式版以 ST UM 為準，未核對）
