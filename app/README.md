# STM32C5 AM32 App Firmware v0.3（bench bring-up）

2026-12-26。Bootloader v0.2（`5dd0f3e1`）search/read/write
已上板驗證功能正常後的第一版 app。Copy-over 方式：
整個 `app/` 資料夾複製走就能建置，不用 patch、不用
上游 AM32 樹。

## 這版做什麼（與不做什麼）

- 訊號腳 **PA15**、LED **PA5**、PA4 強制 analog
  （C532EB multibond），HSI 48 MHz，與 bootloader
  同一組共用腳位，EVB 與 C532EB 同一映像。
- 64K 佈局：app 燒在 **0x08004000**（約 40 KB 上限），
  EEPROM/settings 在 0x0800E000 不動。版本字串
  `AM32_STM32C5_APP_V0.3` 固定在 app+0x800
  （v0.2 .text 長大，版本字串由 +0x400 移至 +0x800）。
- PA15 GPIO polling 解 DShot 幀（CRC 驗證、油門值、
  telemetry request bit）。DShot150/300 可靠；
  DShot600 是 polling 極限，可能掉幀，下一階段改
  TIM2_CH1 capture（PA15 AF1）。
- v0.2 修 v0.1 上板「有 DShot、LED 亮比暗短、不隨
  油門變」：該圖案與 bootloader 等待單閃（100 ms/秒）
  無法區分，v0.2 開機先恆亮 1.5 秒作 app 已進入標記；
  解幀接受雙向 DShot 反相 CRC（v0.1 全拒）、以幀間
  idle gap 同步（v0.1 任意上升沿起抓會相位鎖死）、
  polling loop 去除法（每 poll 除 48 吃脈寬預算）。
- settings page 只做存在檢查，不寫入。
- **不做**：gate driver、comparator、換相、馬達轉動、
  雙向 DShot telemetry TX、settings 寫入。
  Gate/comparator 腳位未定，本映像**不配置任何馬達
  輸出**，物理上轉不了馬達。**不要接馬達動力**，
  等腳位定案逐腳驗證後才進功率級。

## 燈號判讀（單一意義）

| 看到 | 意義 |
|---|---|
| 開機恆亮 1 秒、滅 0.3 秒 ×3 | app 已進入（v0.3 標記）；沒出現 = 還在 bootloader，先確認 CMD_RUN/跳轉 |
| 之後三閃 | settings page 是空的（0xFF） |
| 每 2 秒 1 閃（100 ms） | PA15 完全無訊號邊沿 |
| 每 2 秒 3 閃 | 有邊沿但無 CRC 有效幀（速率不對/線反相/不是 DShot） |
| 恆亮 | 收到 DShot、油門 0（telemetry request 時每秒短滅一下） |
| 100/100 ms 快閃 | 收到 DShot、油門 > 0（馬達不會轉，輸出未配置） |
| 100/100 ms 快閃且拔訊號不變 | fault |

注意 app 的 DShot 是 idle-low（PA15 pull-down）；
bootloader passthrough 是 idle-high，兩階段電氣
定義不同，屬正常。

## 建置與燒錄

```sh
make            # 需要 arm-none-eabi-gcc，產出 app.bin + app.hex
```

燒錄二選一：
1. Configurator passthrough 刷 app.bin（走已驗證的
   bootloader write 路徑）。
2. ST-LINK / CubeProgrammer 直接燒 0x08004000。

燒完 reset：bootloader v0.2 不自動跳 app，需
configurator CMD_RUN 或直接以 app 向量啟動驗證；
判讀看 LED 是否進入上表圖案、FC 送 DShot 後
圖案是否隨油門變化。

## 驗證狀態

- v0.1 上板：有 DShot 但 LED 亮比暗短、不隨油門變
  （KKo 回報），無法區分 app 無有效幀與未跳入 app。
- v0.2 上板：開機 1.5 秒標記未看到、油門有收到但不穩定（KKo 回報）——油門到證明 app 已進入，標記是跳轉時錯過；不穩定是 polling 漏掉 DShot600 位間低電平。v0.3 標記改 ×3、解幀改單一 tight loop 記錄 32 邊沿。
- v0.3 本機 clang（arm-none-eabi / cortex-m33，
  -Wall -Wextra -Werror）+ ld.lld link 通過，
  版本字串在 +0x800。未用 arm-none-eabi-gcc build、
  **v0.3 未上板**。
- 未確認：DShot600 polling 掉幀率、PA15 板上負載、
  LED 極性（沿用 active-high 假設）、settings
  結構（AM32 settings 欄位對齊是下一階段）、
  gate/comparator 腳位（未定，勿接馬達）。
- 下一階段順序建議：上板判 LED/DShot → TIM2_CH1
  capture + 雙向 telemetry → settings 結構與寫入 →
  gate/comparator 腳位定案後才進功率級。

- v0.4: .file_name record at 0x0800DFE0 (32 B, "STM32C5") added; v0.3 hex lacked it and configurator rejected write ("File name not found in hex").
- v0.5: remove ". = 0x0800E000" from .file_name in linker script; GNU ld (arm-none-eabi-ld) adds section VMA to dot assignment inside a section, giving 0x1001BFE0 outside FLASH (v0.4 compile failed on KKo machine; lld linked it locally). file_name[32] already fills the 32 B record; ASSERT added.

- v0.6: app.hex 改 --change-addresses=-0x08000000 rebased offset 0（signature 0x1506 flash_offset=0，configurator 在 hex 0xDFE0 找 file name，v0.5 的 0x0800DFE0 找不到）；app-stlink.hex 保留絕對位址給 ST-LINK。版本字串 V0.6。configurator 請選 app.hex，不要選 app-stlink.hex。

- v0.7: bootloader v0.3 功能正常，但 app 解 DShot 不成功、LED 沒依 PWM 數值變化（KKo 2026-12-26）。兩個候選原因一起修：(1) 舊 LED 只分油門 0 與 >0，數值變化看不出來，改閃爍速度隨油門 permille 比例變化（半週期 500ms→50ms）；(2) 訊號源若是 PWM 家族（標準 PWM 1000–2000µs / OneShot125/42 / Multishot）而非 DShot，舊版全拒，改 burst 自動偵測：16 脈衝=DShot（CRC 含雙向反相）、1 脈衝=PWM 家族依寬度分類。開機標記改 400ms 亮/200ms 滅 ×3。判讀：每 2 秒 1 閃=無邊沿、3 閃=有邊沿解碼失敗、恆亮=DShot 油門 0、2 閃=PWM 值 0、閃爍速度隨數值變快=解碼成功。Debugger 變數 dbg_mode/dbg_pulse_us/dbg_throttle_permille/dbg_frame_count/dbg_fail_count/dbg_last_edges。訊號源實際是 DShot 還是 PWM 未確認，本版兩者都收。

- v0.8: v0.7 上板「剛接 FC 時 LED 頻率有變化、調整 PWM 無反應」（KKo 2026-12-26）。根因：v0.7 capture 是 blocking，每次 burst 前要求 ≥12µs idle-low、phase A/B 各等最多 25ms，led_update 只在 capture 返回後跑一次；訊號穩定後（高 PWM 值 idle gap 變短/連續 DShot）capture timeout 或相位鎖死，LED 與數值凍結在初始讀值。v0.8 改 non-blocking 邊沿狀態機：主迴圈緊密 poll PA15、邊沿即 timestamp、burst 完成即解碼、partial burst 遇 idle-low >25µs 丟棄重同步、長脈衝（>12µs 非 DShot）下降沿即解 PWM、LED 每 1ms 更新與訊號狀態無關、比例閃爍改 toggle 累加器。版本字串移 app+0xC00（.text 長大）。判讀：開機 400ms 亮×3 後，推油門/PWM 閃爍速度應即時隨數值變化；若仍不變，回報訊號源類型（DShot 150/300/600 或 PWM）與示波器脈寬/週期。clang -Werror + lld link 通過，未 arm-gcc build、未上板。

- v0.9: v0.8 上板仍只抓初始幀，KKo 確認 Betaflight DShot300（2026-12-26）。DShot300 bit-1 低電平只有 0.83µs（40 cycles），v0.8 poll loop 每圈函數呼叫+讀 CYCCNT 查 LED timer 可能漏邊沿合併位元、cap_n 相位偏移，且重同步靠 >25µs idle 丟棄，幀間 gap 不夠長就永遠 phase-lock。v0.9 改 burst capture：idle-low ≥6µs arm（DShot300 幀內最長低電平 2.08µs）、tight loop 只讀 IDR+compare（CYCCNT 只在邊沿讀）抓至多 64 邊沿、burst 結束後對所有 start offset 做 CRC 對齊搜尋（最新 32 邊沿優先），重同步不再依賴 gap 長度。幀計數 LED 診斷：每 8192 幀有效幀 LED 強制滅 50ms（blip，約 8kHz 幀率時約 1 次/秒，間隔隨幀率縮放）；blip 持續=還在解幀，blip 停+圖案凍結=真的停了。開機標記改 200ms 亮/滅 ×4（v0.7/v0.8 是 400/200×3，證明刷到新版）。判讀：開機 200ms×4 後推油門，閃爍速度即時隨值變 + 週期性 blip = 通；若仍凍結，回報 blip 有無、3 閃或恆亮。Debugger 變數加 dbg_burst_edges/dbg_align_start。clang cortex-m33 -Wall -Wextra -Werror + ld.lld link 通過，host 模擬對齊搜尋通過；未 arm-none-eabi-gcc build、v0.9 未上板。

- v0.10: v0.9 上板 Betaflight DShot300 調整油門沒反應、斷開 FC 有明顯閃爍反應（KKo 2026-12-26）。判讀：v0.9 arm 只認 idle-low ≥6µs、burst 結束也只認 idle-low；若 Betaflight 開雙向 DShot，波形反相 idle-high，arm 永遠等不到、capture 靠 1ms timeout 硬抓+64 邊沿上限結束，永遠不對齊幀、CRC 全拒，LED 停在解碼失敗 3 閃不隨油門變，斷開 FC 邊沿停止才變 1 閃——與上板現象吻合。FC 是否開 bidir 未確認，v0.10 不假設、改極性無關：arm/burst 結束認任一電平穩定 ≥6µs（DShot300 幀內最長穩定 2.5µs、150 為 5µs，6µs 只在幀間或無訊號出現），邊沿對脈寬公式兩種極性相同、解碼不變。Debugger 變數加 dbg_idle_high（1=反相/bidir 線、0=正常 idle-low）。開機標記改 100ms 亮/滅 ×6（v0.9 是 200ms×4），版本字串 V0.10。判讀：pull 後 app/ make，configurator 選 app.hex 刷；開機 100ms×6 = v0.10，推油門閃爍速度即時隨值變 + 週期 blip = 通；若仍 3 閃，回報 Betaflight 是否開 bidirectional DShot、示波器看 PA15 idle 是高還是低。clang cortex-m33 -Wall -Wextra -Werror + ld.lld link 通過，host 模擬正常/反相幀解碼通過；未 arm-none-eabi-gcc build、v0.10 未上板。TIM2_CH1 capture 未做（暫存器位址未上板核對，極性假設先以本版判別）。

- v0.11: bootloader v0.11 寫入已通（KKo 2026-12-26，寫入時 LED 長亮），但 app DShot300 提高油門 LED 閃爍沒變化。判讀：GPIO polling 讀 IDR 經 AHB bridge 的延遲/抖動與 DShot300 bit-1 低電平 0.83µs 同量級，漏邊沿合併位元、CRC 全拒，LED 看不到新值。改 TIM2 硬體 input capture：PA15 AF1=TIM2_CH1，CCR1 抓上升沿（CC1S=01）、CCR2 抓下降沿（CC2S=10 同映射 TI1），每通道 timestamp 保留一整個 bit 週期 3.33µs，CPU poll TIM2_SR 不會 overrun；burst 後依 timestamp 排序再走既有 CRC 對齊搜尋，極性無關不變。暫存器依 RM0522：TIM2 base 0x40000000（Table 3）、register offsets Table 327、RCC_APB1LENR 0x44020C9C bit0 TIM2EN、timer clock = HCLK 48MHz。TIM2 從未抓到邊沿時 fallback 回 v0.10 GPIO polling（AF 模式 IDR 仍可讀），不退步。另修 LED ms 用 CYCCNT 絕對值在 89.5 秒 wrap 後 underflow 凍結（改累加 ms），比例閃爍改非線性（半週期 400ms→25ms，低油門區變化看得見）。開機標記改 60ms 亮/滅 ×8，版本字串 V0.11。判讀：pull 後 app/ make，configurator 選 app.hex 刷；開機 60ms×8 = v0.11，推油門閃爍應即時變快（小油門就看得出來）+ 週期 blip；若仍 3 閃，回報示波器 PA15 idle 高/低與波形。clang cortex-m33 -Wall -Wextra -Werror + ld.lld link 通過（.text 結束 +0xA4E、file_name 0x0800DFE0、hex 含 DFE0 記錄）；未 arm-none-eabi-gcc build、v0.11 未上板，TIM2 capture 暫存器未上板核對。

- v0.12: v0.11 上板 DShot 油門 2000 影片（KKo 2026-12-26）：LD1 恆定微亮綠、無可見閃爍（6.1 秒影片逐幀量測亮度恆定）。判讀：油門 2000 = permille ~976，v0.11 比例閃爍半週期 ~25ms = 20Hz 閃爍，與眼睛/相機 aliasing 後只剩半亮度微亮，圖案本身不可讀——解碼可能已通、顯示設計錯誤。v0.12 半週期改 400ms→100ms（最高 5Hz，明確可數；permille 500 約 175ms）；幀計數 blip 只在油門 0 時出現，不再壓暗高油門閃爍；修 LED ms 累加丟棄 sub-ms 餘數使 ms 跑慢（改整 ms 推進保留餘數）。開機標記改 50ms 亮/滅 ×10，版本字串 V0.12。判讀：pull 後 app/ make，configurator 選 app.hex 刷；開機 50ms×10 = v0.12，油門 2000 應為 100/100ms 明確快閃（5Hz），降油門閃爍變慢，油門 0 恆亮+週期 blip；若油門 2000 仍微亮不閃，代表 LED 被每 ms toggle（解碼/顯示另有問題），回報並附影片。clang cortex-m33 -Wall -Wextra -Werror + ld.lld link 通過，hex 含 DFE0 file name 記錄；未 arm-none-eabi-gcc build、v0.12 未上板。

- v0.13: v0.12 上板影片（KKo 2026-12-26，3.1 秒 30fps 逐幀量 LD1）仍恆定微亮、無 5Hz 閃爍，看不出不同反應。查出真 bug：v0.10 自稱極性無關解碼是錯的——反相（雙向 DShot idle-high）線上量到的是低脈寬（bit-1 低=週期 25%、bit-0 低=62.5%），56% 門檻把每位元判反、CRC 全拒；若 FC 開 bidir，v0.10–v0.12 永遠解不出。v0.13 decode 同時試正常與反相（~frame）候選，各含正常/反相 CRC，並以量到的 idle 電平決定優先序（油門極端值時錯誤候選也 CRC 合法：反相油門 0 讀成 0xFFFF=油門 2047 合法幀，idle 電平破平手）。Debugger 加 dbg_inverted。LED 改 duty-cycle 編碼（1 秒週期，亮 100ms→900ms 隨 permille），不會 aliasing：油門 2000 = 每秒亮約 880ms 滅 120ms，半油門半亮。TIM2 有邊沿但久無有效幀時每 32 burst 取一 burst 走 GPIO polling，TIM2 專屬故障不能永久鎖死解碼。開機標記改 40ms 亮/滅 ×12，版本字串 V0.13。判讀：pull 後 app/ make，configurator 選 app.hex 刷；開機 40ms×12 = v0.13，油門 2000 LED 每秒大部分時間亮、短滅一下，降油門亮的時間比例變小，油門 0 恆亮；3 閃/2 秒 = 有邊沿解碼失敗，1 閃 = 無邊沿。host 模擬正常/反相/bidir CRC/idle 優先序全通過；clang cortex-m33 -Wall -Wextra -Werror + ld.lld link 通過（.text 結束 +0xAC0、file_name 0x0800DFE0、hex 含 DFE0 記錄）；未 arm-none-eabi-gcc build、v0.13 未上板。

- v0.14: v0.13 上板人眼看不出 LED 變化（KKo 2026-12-26）。依 KKo 指示參考 AM32 主程式解 DShot 作法重寫：AM32 用 timer/DMA input capture 記錄已知極性的 timestamp 邊沿、量每 bit 的 active 脈寬、以 bit 週期比例分類（bit-1 active 75%、bit-0 37.5%）、組 16 bit 後 CRC（反相 CRC = 雙向）。本版 cap_rising[] 保存邊沿極性（TIM2 CCR1 上升/CCR2 下降、GPIO 電平），幀必須嚴格交替邊沿，active 脈寬做 15%–85% 合理性檢查；反相（idle-high）線 active 是低電平段，bit-1 為短段（25% < 44% 門檻），正常線 bit-1 為長段（75% > 56%）。LED 改人眼可數的閃爍次數編碼：每 3 秒一組，閃 1+permille/200 次（1–6 次，250ms 亮/滅；油門 2000 = 6 閃、半油門約 3 閃、剛過 0 = 1 閃），油門 0 恆亮，解碼失敗連續 100/100 快閃，無邊沿每 2 秒 1 閃。新增 NUCLEO-C562RE user button B1（PC13，active-low、內部 pull-up、50ms debounce）：按下 restart app（跳 app reset handler、重播開機標記，不是 MCU reset、不動 bootloader）；C532EB UFQFPN24 無 PC13 腳，產品映像以 -DSTM32C532EB 編譯即整段移除按鈕功能。版本字串移 app+0x1000（.text 長大撞 +0xC00，linker 同步），開機標記 30ms×14。判讀：pull 後 app/ make，configurator 選 app.hex 刷；開機 30ms×14 = v0.14，推油門數每 3 秒閃爍次數應隨油門增減，按 B1 應重播開機標記。clang cortex-m33 -Wall -Wextra -Werror + ld.lld link 通過，-DSTM32C532EB 編譯通過；未 arm-none-eabi-gcc build、v0.14 未上板，PC13 按鈕極性/腳位依 Nucleo 慣例未上板核對。

- v0.15: 依 KKo 指示（2026-12-26）LED 閃爍頻率直接依 PWM 值：1000 以下 1Hz、1100 為 2Hz、1300 為 3Hz、1500 為 4Hz、1700 為 5Hz、1900 為 6Hz、2100 為 7Hz（<1100 = 1Hz，1100 起每 +200 加 1Hz，上限 7Hz；50% duty）。DShot 以 PWM 等效值 1000+permille（1000–2000）計，標準 PWM 用實際脈寬（可達 2100）。取代 v0.14 閃爍次數編碼；無邊沿每 2 秒 1 閃、解碼失敗連續 100/100 不變。Debugger 加 dbg_pwm_us/dbg_led_hz。開機標記 25ms×15，版本字串 V0.15。判讀：pull 後 app/ make，configurator 選 app.hex 刷；開機 25ms×15 = v0.15，PWM 1000 以下 LED 1Hz、推到 1100 變 2Hz、1300 變 3Hz，依此類推。clang cortex-m33 -Wall -Wextra -Werror + ld.lld link 通過，-DSTM32C532EB 編譯通過；未 arm-none-eabi-gcc build、v0.15 未上板。
- v0.16: v0.15 上板 LED 頻率看不出明顯變化。判讀根因不在 app 顯示：bootloader 從不自動跳 app、CMD_RUN 只在本 session 成功 PROG 後跳，reset/重連後 app 沒跑（bootloader v0.12 已加 DShot 快邊沿自動跳 app，passthrough 不受影響）。app 本版只改判讀性：開機標記改 200ms 亮/滅 ×4（25ms×15 人眼只見微亮、無法證明進 app）；解碼失敗圖案改每 2 秒 3 閃（原連續 100/100 = 5Hz 與 PWM 1700 成功圖案撞號）。PWM 頻率映射不變（1000 以下 1Hz、1100 2Hz、1300 3Hz、+200/Hz 至 2100 7Hz）。判讀：先燒 bootloader v0.12，再刷 app.hex；reset 後接 FC 送 DShot，應先見 200ms×4 開機標記，接著 PWM 1000 以下 1Hz、1100 2Hz、1300 3Hz 依此類推；每 2 秒 3 閃 = 有邊沿但解碼失敗、每 2 秒 1 閃 = 無邊沿、每秒七短閃 = 還在 bootloader（DShot 沒到 PA15 或 app 無效）。clang -Werror + lld link 通過、-DSTM32C532EB 編譯通過，未 arm-none-eabi-gcc build、未上板。
- v0.17: KKo 上板 PWM1000 沒有長亮。v0.15/v0.16 <1100 全段 1Hz，油門 0（PWM 等效 1000）也閃爍、無長亮。改 PWM ≤1000 LED 恆亮（dbg_led_hz=0），1001–1099 1Hz、1100 2Hz、1300 3Hz、+200/Hz 至 2100 7Hz 不變。開機標記改 300ms 亮/200ms 滅 ×4（v0.16 為 200/200×4），版本字串 V0.17。判讀：刷 app.hex，開機 300/200×4 = v0.17；PWM1000 恆亮，推到 1100 變 2Hz、1300 變 3Hz；若 PWM1000 仍閃爍（每 2 秒 3 閃 = 解碼失敗、每 2 秒 1 閃 = 無邊沿、每秒七短閃 = 還在 bootloader），回報圖案。
- v0.18: KKo 指示（2026-12-26）PWM 改為 1100 以下恆亮。改 PWM ≤1100 LED 恆亮（dbg_led_hz=0，v0.17 為 ≤1000 恆亮、1001–1099 1Hz）；1101–1299 2Hz、1300 3Hz、+200/Hz 至 2100 7Hz，錨點不變，1Hz 段取消。開機標記改 300ms 亮/200ms 滅 ×5（v0.17 為 ×4），版本字串 V0.18。判讀：刷 app.hex，開機 300/200×5 = v0.18；PWM 1100 以下恆亮，推過 1100 變 2Hz、1300 變 3Hz。
- v0.19: app v0.18 上板 PWM≤1100 沒恆亮、不接 FC 也快速閃爍。判讀快速閃爍為 bootloader 等待燈、app 未進入（bootloader v0.13 修 autojump：PWM 脈衝偵測 + 3 秒無 session 自動跳）。app 本版：PC13 按鈕改 high→low 才算按下（開機即低電平不再每 50ms restart app 重播開機標記成連續快閃）；開機標記改 300/200×6，版本字串 V0.19。判讀：先燒 bootloader v0.13 再刷 app.hex；不接 FC 每 2 秒 1 閃，PWM≤1100 恆亮、1101 起 2Hz。clang -Werror + lld、-DSTM32C532EB 通過，未上板。
