# STM32C5 AM32 Bootloader 初版 v0.1（PA15 bitbang 單線）

2026-12-26。最小 LED 映像已上板驗證：user LED 閃爍約 1 Hz
（tick 與 reset SYSCLK = HSIDIV3 48 MHz 成立；200/800 ms
亮暗比例未回報，LED 極性仍以 active-high 假設，圖案反相
也分得出來）。

## 這版做什麼

- 訊號腳 **PA15**（EVB morpho CN7-17；C532EB pin 19），
  GPIO bitbang 19200 8N1 idle-high，LED **PA5**，
  PA4 強制 analog（C532EB multibond 約束）。
- HSI 48 MHz，不碰 HSE/PLL/option bytes；DWT CYCCNT
  做絕對時間取樣與 TX 邊沿。
- 64K 等效佈局：bootloader 16 KB（0x08000000）、
  app +0x4000、file name +0xDFE0、EEPROM +0xE000。
- 協定完整移植 MCXA174 通了版 85d503d5：串流 BootInit
  掃描、deviceInfo、SET_ADDRESS（含 magic
  EEPROM/file name/continue/devinfo）、SET_BUFFER +
  payload、PROG_FLASH、READ_FLASH、ERASE_FLASH
  （no-op ACK，page 起始 PROG 才 erase）、KEEP_ALIVE、
  CMD_RUN。九項修正全套（見 main.c 檔頭）。
- Flash 寫入：RM0522 §6.10 暫存器直寫（FLASH
  0x40022000、KEYR 解鎖、8 KB page erase、128-bit
  program），冪等寫入 + 空 page 跳 erase + memcmp
  verify，寫入範圍鎖在佈局內（含 payload 尾端）。

## SEARCH-ONLY 警告

deviceInfo 的 FLASH_SIZE_CODE 0x15 是借用已知 NXP 64K
variant（signature 0x1506、佈局相同）讓 configurator
搜尋/read 先通。**這不是最終 C5 signature**，上游
configurator 尚無 C5 支援。搜尋通了不代表可以刷
app/settings；signature 定案前只做搜尋與 read 驗證。

## 燈號判讀（單一意義）

| 看到 | 意義 |
|---|---|
| 每秒雙閃（100/100/100 ms） | 等待中，v0.1 版本標記 |
| 500 ms 亮 / 500 ms 滅 | session 已建立（deviceInfo 已送） |
| 三閃後回原圖案 | BAD 指令或 CRC 錯 |
| 恆亮 | 正在寫 flash |
| 100/100 ms 快閃不停 | fault（HardFault 等） |

## 建置與燒錄

```sh
make            # 需要 arm-none-eabi-gcc，產出 bootloader.bin
```

燒到 0x08000000（ST-LINK / CubeProgrammer）。訊號線接
PA15（morpho CN7-17），與 FC 共地。v0.1 不自動跳 app：
上電後停在 bootloader 等 BootInit，CMD_RUN 才跳
（app 向量不合法回 BAD）。

## 判讀步驟（KKo）

1. 上電看雙閃 = 映像有跑、版本正確。
2. 接 FC、configurator connect/read：LED 轉 500/500
   且搜尋到 device = BootInit + deviceInfo 通。
3. read settings/file name 成功 = SET_ADDRESS/READ 通。
4. 三閃 = 指令或 CRC 被拒；快閃不停 = fault，
   回報在哪一步出現。
5. 先不要刷 fw（search-only signature，見上）。

## 驗證狀態

- 本機 clang（arm-none-eabi / cortex-m33，
  -Wall -Wextra -Werror）編譯通過，ld.lld link 通過：
  .isr_vector 0x08000000、SP 0x20010000、reset
  0x080000E1、devinfo bytes `34 37 31 0F 15 06 06 03 30`
  （PIN_CODE 0x0F = PA15）、.text 約 3.6 KB。
  未用 arm-none-eabi-gcc build，未上板。
- 未確認：GPIO OTYPER/OSPEEDR/PUPDR/IDR offset
  （標準 STM32 佈局，RM0522 只核對過 MODER/BSRR）、
  PA15 板上負載、LED 極性、8 KB page erase 耗時、
  SWAP_BANK 預設值、configurator signature。
- 來源：RM0522 §2.2.2 Table 3（FLASH 0x40022000）、
  §6.3.5/§6.3.6（program/erase 流程）、§6.10
  （暫存器 offset 與位元），鏡像
  https://docs.dirba.io/rm0522-stm32c5/06-embedded-flash-memory-flash/
  正式版以 ST 官網 RM0522 為準。
