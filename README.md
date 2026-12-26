# STM32C5 — AM32 Bootloader 移植（STM32C562RE Nucleo）

把 2026-12-23/24 FRDM-MCXA174 AM32 bootloader 研究（通了版 commit
`85d503d5`，P1_6、64K 佈局、configurator read + 刷 fw 全通）移植到
STM32C562RE Nucleo 板。第一步 IO 評估見
[docs/IO-EVALUATION.md](docs/IO-EVALUATION.md)；EVB 與產品晶片
STM32C532EB（UFQFPN24）的共用腳位評估見
[docs/COMMON-PINS-C562RE-C532EB.md](docs/COMMON-PINS-C562RE-C532EB.md)
（PA9 在 C532EB 未 bond，訊號腳改 PA15）。

## 結論

可行，且條件比 MCXA174 好：512 KB dual-bank Flash、128 KB SRAM、
144 MHz Cortex-M33、板上 24 MHz HSE、STLINK-V3EC。AM32 上游已有
STM32G071 支援可作移植母本（C5 是新系列、HAL2，無 HAL1，
暫存器層需重寫，不能直接套 G071 HAL 碼）。

## 狀態

- 2026-12-25：IO 評估完成，尚未寫 bootloader 程式碼、未上板。
- 2026-12-25：最小 LED 映像已備好（[minimal-led/](minimal-led/)，
  PA5 高 200 ms／低 800 ms 判極性與 tick；reset SYSCLK =
  HSIDIV3 48 MHz 更正見 IO 評估 §2.3）。
- 2026-12-26：最小 LED 上板驗證，user LED 約 1 Hz
  （tick / 48 MHz 成立；亮暗比例未回報，極性仍假設
  active-high）。Bootloader 初版 v0.1 已備好
  （[bootloader/](bootloader/)，PA15 bitbang 單線、
  64K 佈局、search-only signature 0x15），未上板。
- 2026-12-26：v0.1 上板 configurator search 已通。
  Bootloader v0.2 read/write 驗證版已備好（單閃版本
  標記、read/write 成功燈號、寫入安全門檻），
  上板 read/write 功能正常（KKo 回報）。
- 2026-12-26：App firmware 初版 v0.1 上板，有 DShot
  但 LED 亮比暗短、不隨油門變。v0.2 已備好：開機
  恆亮 1.5 秒 app 進入標記、雙向 DShot 反相 CRC、
  幀間 gap 同步、polling 去除法、燈號計數編碼
  （1 閃無邊沿/3 閃解幀失敗/恆亮油門 0/快閃油門>0）。
  Gate/comparator 腳位未定，不配置馬達輸出、
  勿接馬達動力；v0.2 未上板。
- 下一步：app v0.2 上板判燈號 → TIM2_CH1 capture
  + 雙向 telemetry → settings 結構 →
  gate/comparator 定案後進功率級；signature 定案。

- 2026-12-26：app v0.5 hex 仍被 configurator 拒寫
  （File name not found）。根因：借用 signature 0x1506
  在官方 configurator 的 flash_offset = 0，它在 hex
  位址 0xDFE0 找 file name，我們的 hex 在 0x0800DFE0。
  Bootloader v0.3 + app v0.6：兩邊都帶 .file_name
  32 B 記錄（+0xDFE0，"STM32C5"）與 version
  （bootloader 版本字串 + EEPROM byte 2、app 版本
  字串 app+0x800）；app.hex 改 rebased offset 0 給
  configurator，app-stlink.hex 保留絕對位址。
  未上板驗證。
- 2026-12-26：燒錄 app 卡 1%。Bootloader v0.4：
  ERASE_FLASH 真 erase（blank 跳過）、BAD 三閃非阻塞、
  TX 前等線 idle 700 µs 防遲到 ACK 撞 FC retry、
  PROG 冪等 retry 不變。等待燈每秒亮 200 ms。
  clang+lld 通過，未上板。
- 2026-12-26：Bootloader v0.4 上板 read 卡
  cmd_DeviceInitFlash、FC 斷線偶爾崩潰。v0.5：
  idle-drain 只用於 PROG/ERASE 回覆，deviceInfo 立即
  回覆；BootInit 前短命令沉默、CMD_RUN 恰 4 bytes
  防斷線暫態跳 app。等待燈每秒亮 150 ms。
  clang+lld 通過，未上板。
- 2026-12-26：Bootloader v0.5 上板 InitFlash 已過、
  寫入卡 cmd_DeviceWrite。v0.6：寫入路徑退回 v0.2/v0.3
  已驗證形式——ERASE_FLASH 改回 no-op ACK、PROG/ERASE
  回覆取消 700 µs idle-drain（兩者為 v0.4 新增嫌疑，
  假設未證實）；v0.5 InitFlash/斷線修正保留。
  等待燈每秒亮 100 ms。clang+lld 通過，未上板。
- 2026-12-26：Bootloader v0.6 上板仍卡 cmd_DeviceWrite、
  LED 快閃（fault/read/BAD 重複觸發分不出）。v0.7：
  串流命令解析（SET_BUFFER+payload 黏成一 burst 的
  嫌疑修正）、payload partial 續收、save_flash 非
  16 對齊合併；燈號分工 fault 40/40 極快閃、BAD
  慢閃計數表原因（2 CRC/3 範圍/4 寫入失敗/5 未知）、
  read 雙閃、等待每秒雙短閃。clang+lld 通過，
  未上板。
- 2026-12-26：Bootloader v0.7 上板仍卡 cmd_DeviceWrite
  1%、LED 比 idle 快、拔 FC 更快。v0.8：FLASH_ACR
  開機設 48 MHz 正確值（LATENCY 1 WS + WRHIGHFREQ 0，
  reset 值 0x27 是 136–144 MHz 列、拉長 program/erase
  嫌疑）；ERASE_FLASH 真 erase 無 drain，erase 移到
  DevicePageErase 步驟；flash 序列照 RM0522（等
  BSY+DBNE+WBNE、清 op bit、erase/program 後驗證）；
  BAD 計數分 4 erase/6 program/7 verify 且 latch 不
  被 retry/噪聲重啟；LED 節流。等待每秒三短閃。
  clang+lld 通過，未上板。
- 2026-12-26：Bootloader v0.8 上板仍卡 cmd_DeviceWrite
  1%、LED 持續快閃。v0.9：BAD latch 加 1.2 秒暗
  pause 使計數可讀（retry 重觸發曾使 200/200 閃爍
  連續）、fault 改恆亮每秒暗 blip；payload 等待
  gap 容許 50 ms（原 5-bit 門檻可能切開 SET_BUFFER
  後的 payload）；CMD_RUN 僅在本 session 成功 PROG
  後才跳 app（垃圾解碼跳 app 嫌疑）。等待每秒四
  短閃。clang+lld 通過，未上板。
- 2026-12-26：Bootloader v0.9 上板仍卡 cmd_DeviceWrite
  1%、LED 持續每秒四短閃（等待燈）、無 BAD。等待燈
  證明該次開機沒進 session，但 configurator 已在
  retry DeviceWrite——板子/host session 認知不一致，
  v0.5 pre-BootInit 沉默吞掉所有 retry。v0.10：
  CRC 正確的已知命令自動恢復 session 並回覆，CRC
  錯誤/未知仍沉默，CMD_RUN 門檻不變，streaming
  decode pre-session 啟用。等待每秒五短閃。
  clang+lld 通過，未上板。
- 2026-12-26：bootloader v0.10 上板仍卡
  cmd_DeviceWrite 1%。影片 LED 分析：100/100 ms ×6
  是 app v0.10 開機標記（舊 app 還在、已跳進 app）。
  v0.11 修 page 首 chunk 相同資料跳過 erase（後續
  chunk program 在舊資料上失敗）與 partial payload
  續收相位鎖死；BAD 次數重複播放、寫入失敗不跳
  app。等待燈每秒六短閃。clang+lld 通過，未上板。
- 2026-12-26：Bootloader v0.11 上板寫入已通（KKo 回報，寫入時 LED 長亮）。App v0.11：DShot300 提高油門 LED 沒變化，判讀 GPIO polling IDR 延遲漏 0.83µs 低電平，改 TIM2_CH1 雙通道硬體 capture（CCR1 上升/CCR2 下降同映射 TI1，PA15 AF1，RM0522 base/offset 查證），TIM2 無邊沿 fallback v0.10 polling；修 LED ms CYCCNT wrap 凍結、比例改非線性；開機 60ms×8。clang+lld 通過，未上板。
- 2026-12-26：App v0.11 上板 DShot 油門 2000 影片 LD1 恆定微亮無可見閃爍。判讀 permille ~976 半週期 ~25ms = 20Hz aliasing 成半亮度，顯示不可讀。App v0.12：半週期 400→100ms（最高 5Hz）、blip 只在油門 0、LED ms 餘數保留、開機 50ms×10。clang+lld 通過，未上板。
- 2026-12-26：App v0.12 上板影片 LD1 仍恆定微亮無不同反應。查出 v0.10 極性無關解碼為假：反相（bidir idle-high）線低脈寬使每位元判反、CRC 全拒。App v0.13：decode 試正常+反相候選（idle 電平定優先序）、LED 改 duty-cycle 編碼（油門 2000 每秒亮約 880ms）、TIM2 久無幀時每 32 burst 混一 GPIO burst、開機 40ms×12。host 模擬+clang/lld 通過，未上板。
- 2026-12-26：App v0.13 上板人眼看不出 LED 變化。App v0.14 依 AM32 主程式作法重寫解碼（capture 保存邊沿極性、active 脈寬比例分類、嚴格交替、反相線短段為 bit-1）、LED 改每 3 秒閃爍次數編碼（1–6 次隨油門）、新增 Nucleo user button PC13 按下 restart app（C532EB 無此腳，-DSTM32C532EB 移除）、開機 30ms×14、版本字串移 +0x1000。clang+lld 通過，未上板。
- 2026-12-26：AM32 主程式移植初版 v0.1（am32/ overlay，
  比照 APESCN copy-over：Makefile + Inc/targets.h +
  c5makefile.mk + Mcu/c5/，make NUCLEO_C562；PA15/PA5/
  PC13、HSI 48MHz、64K 佈局；gate/comparator 未定，
  phaseouts/comparator/ADC/DMA/telemetry 安全 stub，
  不可轉馬達、勿接動力）。Mcu/c5 clang -Werror + lld
  link 通過；完整上游 build 與上板未驗證。
- 2026-12-26：App v0.15 依 KKo 指示 LED 閃爍頻率依 PWM 值（1000 以下 1Hz、1100 2Hz、1300 3Hz、1500 4Hz、1700 5Hz、1900 6Hz、2100 7Hz；DShot 用 PWM 等效 1000+permille），取代 v0.14 次數編碼，開機 25ms×15。clang+lld 通過，未上板。
- 2026-12-26：App v0.15 上板 LED 頻率看不出明顯變化。根因判讀：bootloader 不自動跳 app、CMD_RUN 僅本 session 成功 PROG 後跳，reset/重連後 app 沒跑。Bootloader v0.12：session 前偵測 DShot 快邊沿（≥8 個 <10µs 間隔）自動跳有效 app，19200 passthrough/PWM 不觸發、session 後不偵測，等待燈每秒七短閃。App v0.16：開機標記 200ms×4、解碼失敗改每 2 秒 3 閃（原 100/100 與 PWM1700 撞號），PWM 頻率映射不變。clang+lld 通過，未上板。
