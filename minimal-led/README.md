# STM32C562RE 最小 LED 映像

目的只有三件：板子能燒能跑、PA5 LED 極性、SysTick 1 ms tick。
不碰 PLL/HSE、option bytes、TrustZone/RDP 設定。

## 圖案與判讀（單一意義）

PA5 高 200 ms、低 800 ms，週期 1 s 重複。

| 看到 | 結論 |
|---|---|
| 短亮、長暗，週期約 1 s | LED 高亮（active-high），tick 正確（reset SYSCLK = HSIDIV3 48 MHz） |
| 長亮、短暗，週期約 1 s | LED 低亮（active-low），tick 正確 |
| 週期約 3 s | SYSCLK 不是 48 MHz，tick 假設錯，先查 RCC_CFGR 再進協定 |
| 完全不亮 | 映像沒跑，或 PA5 不是這塊板的 LED；先確認燒錄位址 0x08000000 與 BOOT 設定 |

## 更正一個先前筆記

先前查證筆記寫「reset 後預設 HSI 144 MHz」——那是振盪器頻率，
不是 SYSCLK。RM0522 §9.4：reset 後 SYSCLK = HSIDIV3 = 144/3 = 48 MHz。
本映像的 SysTick 以 48 MHz 計算，週期 1 s 即同時驗證這一點。

## 建置與燒錄

```sh
make            # 需要 arm-none-eabi-gcc，產出 minimal-led.bin
```

燒到 flash 起始位址 0x08000000（ST-LINK / CubeProgrammer / mass storage
拖放皆可，依板上 STLINK-V3EC 的方式）。映像只有幾百 bytes，
暫存器直寫、無 HAL、無 .data/.bss 依賴。

## 暫存器依據（RM0522 Rev 1）

- GPIOA 0x42020000、RCC 0x44020C00（Table 3）
- RCC_AHB2ENR offset 0x08C、bit 0 = GPIOAEN（§9.8.16）
- GPIOx_MODER offset 0x00、01 = 輸出（§11.4.1）；GPIOx_BSRR offset 0x18（§11.4.7）
- Flash 0x08000000、SRAM1 0x20000000 64 KB（Figure 3）
- 來源：https://co.mouser.com/pdfDocs/STM32C5-RM.pdf （RM0522，正式版以 ST 官網為準）

## 驗證狀態

- 本機 clang（arm-none-eabi / cortex-m33，-Wall -Wextra -Werror）
  編譯通過，lld link 通過：.isr_vector 在 0x08000000，
  SP = 0x20010000、reset = 0x08000019（Thumb），.text 104 bytes。
  未用 arm-none-eabi-gcc build，未上板。
- 2026-12-26 上板：KKo 回報 user LED 閃爍約 1 Hz，
  tick 與 48 MHz 假設成立。200/800 ms 亮暗比例未回報，
  LED 極性仍未確認（bootloader 圖案反相也分得出來）。
- PA15 板上負載、configurator signature 仍未確認。
