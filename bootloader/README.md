# STM32C5 AM32 Bootloader v0.3 file name/version 版（PA15 bitbang 單線）

2026-12-26。最小 LED 映像已上板驗證（約 1 Hz，tick /
HSIDIV3 48 MHz 成立），v0.1 上板後 configurator
**search 已通**（KKo 回報可以 search 得到，BootInit +
deviceInfo 路徑成立）。v0.2 進入 read/write 驗證：
等待燈改單閃作版本標記，read/write 成功各有專屬
非阻塞燈號，寫入加 initialized 門檻與尾端 unit 合併
（partial write 不覆蓋鄰近 byte），READ 加佈局邊界檢查。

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
variant（signature 0x1506、佈局相同），search 已實測通。
**這不是最終 C5 signature**，上游 configurator 尚無
C5 支援。v0.2 順序：先 read 驗證，read 通後才在
可犧牲板上試刷 fw；signature 定案前不要刷飛行板。

## 燈號判讀（單一意義）

| 看到 | 意義 |
|---|---|
| 每秒單閃 100 ms | 等待中，v0.2 版本標記（v0.1 是雙閃） |
| 500 ms 亮 / 500 ms 滅 | session 已建立（deviceInfo 已送） |
| 100/100 ms 快閃 1 秒後回 session | READ 成功 |
| 恆亮 500 ms 後回 session | PROG 寫入成功（ACK 已送） |
| 恆亮不滅 | 正在寫 flash（erase/program 中） |
| 三閃後回原圖案 | BAD 指令或 CRC 錯 |
| 100/100 ms 快閃不停（>1 秒） | fault（HardFault 等） |

## 建置與燒錄

```sh
make            # 需要 arm-none-eabi-gcc，產出 bootloader.bin
```

燒到 0x08000000（ST-LINK / CubeProgrammer）。訊號線接
PA15（morpho CN7-17），與 FC 共地。不自動跳 app：
上電後停在 bootloader 等 BootInit，CMD_RUN 才跳
（app 向量不合法回 BAD）。

## 判讀步驟（KKo）

1. 上電看每秒單閃 = v0.2 映像有跑（雙閃是舊 v0.1）。
2. 接 FC、configurator connect：LED 轉 500/500，
   search 到 device（v0.1 已驗證）。
3. 按 Read：快閃 1 秒 = READ 成功，configurator
   顯示 settings/file name = SET_ADDRESS/READ 全通。
4. Read 通後才試刷 fw（可犧牲板）：進度跑、每頁
   恆亮 500 ms = 寫入成功；8 KB page 邊界短暫
   retry 正常（40 ms ACK 窗口，冪等寫入吸收）。
5. 三閃 = 指令或 CRC 被拒；恆亮不滅 = 卡在
   erase/program；快閃 >1 秒不停 = fault。
   回報卡在第幾步、刷到第幾 %。

## 驗證狀態

- 本機 clang（arm-none-eabi / cortex-m33，
  -Wall -Wextra -Werror）編譯通過，ld.lld link 通過：
  .isr_vector 0x08000000、SP 0x20010000、reset
  0x080000E1、devinfo bytes `34 37 31 0F 15 06 06 03 30`
  （PIN_CODE 0x0F = PA15）。v0.1 已上板 search 通；
  v0.2 本機 clang -Werror + lld link 通過，
  未用 arm-none-eabi-gcc build，read/write 未上板。
- 未確認：GPIO OTYPER/OSPEEDR/PUPDR/IDR offset
  （標準 STM32 佈局，RM0522 只核對過 MODER/BSRR）、
  PA15 板上負載、LED 極性、8 KB page erase 耗時、
  SWAP_BANK 預設值、configurator signature。
- 來源：RM0522 §2.2.2 Table 3（FLASH 0x40022000）、
  §6.3.5/§6.3.6（program/erase 流程）、§6.10
  （暫存器 offset 與位元），鏡像
  https://docs.dirba.io/rm0522-stm32c5/06-embedded-flash-memory-flash/
  正式版以 ST 官網 RM0522 為準。

- v0.3: 補 .file_name 32 B 記錄（0x0800DFE0，"STM32C5"，官方 AM32 位置 EEPROM-32）與 version（版本字串 0x08003F00 + EEPROM byte 2 = 3，官方 bootloader 擁有該 byte）。等待燈改每秒亮 300 ms 作 v0.3 標記。bootloader.hex（ST-LINK）含 file name seed；bootloader.bin 排除 .file_name，不覆蓋 app 區。判讀：先 ST-LINK 燒 bootloader.hex，再 configurator 刷 app 的 app.hex（offset 0 版），不應再報 File name not found。

- v0.4（2026-12-26，燒錄 app 卡 1%）：ERASE_FLASH 改真 erase
  （cur_address 所在 page，blank 跳過），page erase 不再只能
  落在 PROG 的 ~40 ms ACK 窗口內（PROG page 起始 erase 保留
  作 fallback）；BAD 三閃改非阻塞（舊版 blocking 480 ms 會
  吃掉 FC retry）；所有 TX 前等線 idle-high 穩定 700 µs，
  遲到 ACK 不撞 FC retry burst；PROG 成功只更新
  continue_address、cur_address 不動，FC 重送 PROG 仍命中
  相同資料快速 ACK。等待燈改每秒亮 200 ms 作 v0.4 標記，
  版本字串 V0.4、EEPROM byte 2 = 4。判讀：ST-LINK 燒
  bootloader.hex（每秒亮 200 ms = v0.4），再 configurator
  刷 app.hex；進度應過 1% 連續跑，page 邊界短暫停頓正常。
  clang -Werror + lld link 通過，未 arm-gcc build、未上板。

- v0.5（2026-12-26，v0.4 上板：啟動燈正常、接 FC 閃爍加快後
  恢復、read 卡 cmd_DeviceInitFlash、FC 斷線偶爾崩潰）：
  700 µs idle-drain 只保留在 PROG/ERASE 回覆前（遲到 ACK
  防撞的原用途）；deviceInfo/READ/一般 ACK 立即回覆如
  v0.3——判讀為 drain 把 deviceInfo 延過 FC InitFlash
  回覆窗口（假設：session 燈顯示 deviceInfo 已送、
  configurator 沒接受）。BootInit 前的短命令改沉默：
  DShot 垃圾解碼不再回 BAD 跟 FC 對驅，斷線暫態解成
  00 00 00 00 不再 CMD_RUN 跳進 app（看起來像崩潰）；
  CMD_RUN 要求恰 4 bytes。Vector table 補滿 16 個 core
  entries，異常進 fault 燈而非跳進 .devinfo。等待燈
  每秒亮 150 ms 作 v0.5 標記，版本字串 V0.5、EEPROM
  byte 2 = 5。判讀：ST-LINK 燒 bootloader.hex（每秒亮
  150 ms = v0.5）；接 FC 不應再閃爍加快；configurator
  Read 應過 cmd_DeviceInitFlash；斷開 FC 不應崩潰/跳
  app。若仍卡 InitFlash，回報 LED 是 session 500/500、
  三閃還是等待單閃。clang -Werror + lld link 通過，
  未 arm-gcc build、未上板。

- v0.6（2026-12-26，v0.5 上板：InitFlash 已過、寫入卡
  cmd_DeviceWrite）：寫入路徑退回已驗證的 v0.2/v0.3 形式。
  v0.4 在此路徑新增的兩項是嫌疑（假設，未上板證實）：
  ERASE_FLASH 真 page erase（erase 時間對 FC ACK 窗口
  未量測）、PROG/ERASE ACK 前 700 µs idle-drain。
  ERASE_FLASH 改回 no-op ACK；page erase 在 save_flash
  頁首做，blank 跳過＋相同資料快速 ACK（v0.2 已寫入
  成功）。PROG/ERASE 回覆立即送出、無 drain。v0.5 的
  InitFlash/斷線修正保留。等待燈每秒亮 100 ms 作 v0.6
  標記，版本字串 V0.6、EEPROM byte 2 = 6。判讀：
  ST-LINK 燒 bootloader.hex（每秒亮 100 ms = v0.6），
  configurator 刷 app.hex 應過 cmd_DeviceWrite 連續跑；
  若仍卡，回報卡在幾 %、LED 是恆亮、三閃還是
  session 500/500。clang -Werror + lld link 通過，
  未 arm-gcc build、未上板。

- v0.7（2026-12-26，v0.6 上板：仍卡 cmd_DeviceWrite、
  LED 快閃）：快閃判讀含糊——fault、read 成功、BAD
  三閃被 retry 連續觸發都長一樣。判讀最可能是重複
  BAD：SET_BUFFER 無 ACK，FC 緊接送 payload，間隔
  若小於 5-bit burst 結束門檻，兩者黏成一個長 burst
  被當垃圾沉默，FC retry 無限迴圈（read 每步都等
  ACK、有間隔，所以 read 正常）。修正：串流命令
  解析，命令長度到齊立即 decode 不等 gap；payload
  被 gap 切開也保留 partial 續收（200 ms 過期）。
  save_flash 接受非 16 對齊 offset（合併進周圍
  128-bit unit）。燈號全面分工：fault 40/40 ms
  極快閃不停；BAD 慢閃計數表原因（2=CRC、
  3=位址/範圍、4=save_flash 失敗、5=未知/長
  burst），200 ms 亮滅；read 成功雙閃 150 ms×2；
  write 成功恆亮 500 ms；寫入中恆亮；等待改每秒
  雙短閃 60 ms 作 v0.7 標記，版本字串 V0.7、
  EEPROM byte 2 = 7。判讀：ST-LINK 燒
  bootloader.hex（每秒雙短閃 = v0.7），configurator
  刷 app.hex 應過 cmd_DeviceWrite；若仍卡，數 BAD
  慢閃次數回報（2/3/4/5），極快閃不停才是 fault。
  clang -Werror + lld link 通過，未 arm-gcc build、
  未上板。

- v0.8（2026-12-26，v0.7 上板：仍卡 cmd_DeviceWrite 1%、
  LED 比 idle 快、拔 FC 更快）：判讀兩嫌疑。(1) FLASH_ACR
  reset 值 0x27 = LATENCY 7 WS + WRHIGHFREQ 2（RM0522
  Table 20 的 136–144 MHz 列），48 MHz 正確值是 1 WS +
  WRHIGHFREQ 0（34–68 MHz 列）；太鬆的 WRHIGHFREQ 拉長
  每次 program/erase，erase+256 B 寫入可能每輪都爆
  FC 約 40 ms ACK 窗口。開機設定 ACR 為 48 MHz 值。
  ERASE_FLASH 改回真 erase（blank 跳過、無 idle-drain——
  drain 才是 v0.4 InitFlash 嫌疑），page erase 在
  DevicePageErase 步驟吸收、不佔 PROG 窗口，FC retry
  撞 blank page 立即 ACK。Flash 序列照 RM0522
  §6.3.5/§6.3.6：等 BSY+DBNE+WBNE、清 error flag、
  unlock、設定前清其他 op bit（PG/PER/BER/MER/FW 同時
  設定會 PGSERR 取消操作）、erase 後驗 blank、每
  128-bit unit 驗證。BAD 慢閃計數分寫入失敗原因：
  4=erase、6=program、7=verify（2=CRC、3=範圍、
  5=未知不變）。(2) LED 比 idle 快 = BAD 事件被 FC
  retry（拔 FC 後是浮空線噪聲）不斷重觸發重啟，計數
  讀不出來。BAD 改 latch：事件進行中不重啟，第一個
  原因以固定 200/200 ms 播完。led_set 只在變化時寫
  BSRR、led_update 節流 1 ms，RX 等待迴圈不再 hammer
  GPIO/除法。等待燈改每秒三短閃作 v0.8 標記，版本
  字串 V0.8、EEPROM byte 2 = 8。判讀：ST-LINK 燒
  bootloader.hex（每秒三短閃 = v0.8），configurator
  刷 app.hex 應過 1% 連續跑；若仍卡，數 BAD 慢閃
  次數（4/6/7 分 erase/program/verify），拔 FC 後
  閃爍不應再加速。clang -Werror + lld link 通過
  （.text 0x1393、.file_name 0x0800DFE0），未
  arm-none-eabi-gcc build、未上板。

- v0.9（2026-12-26，v0.8 上板：仍卡 cmd_DeviceWrite 1%、
  LED 持續快閃）：v0.8 BAD latch 無事件間隔，FC retry 在
  計數播完後立即重觸發，200/200 ms 閃爍看起來連續，
  原因次數仍讀不出來，fault 40/40 也分不出。BAD 事件
  尾端加 1.2 秒暗 pause（latch 內），次數可數；fault
  改恆亮為主、每秒 100 ms 暗 blip，與其他圖案全不同。
  寫入路徑兩嫌疑一起修：(1) payload 接收等第一個
  payload byte（SET_BUFFER 後）與 payload byte 間原用
  5-bit burst-gap timeout，FC 停頓超過約 260 µs 就切開
  payload、retry 相位鎖死；payload 等待改容許 50 ms
  gap。(2) 垃圾解碼成 CMD_RUN 可能在刷機中跳進 app
  （LED 變 app 圖案、configurator 卡 DeviceWrite）；
  CMD_RUN 改為本 session 有成功 PROG 後才跳，否則
  ACK 留在 bootloader。等待燈改每秒四短閃作 v0.9
  標記，版本字串 V0.9、EEPROM byte 2 = 9。判讀：
  ST-LINK 燒 bootloader.hex（每秒四短閃 = v0.9），
  configurator 刷 app.hex 應過 1%；若仍卡，數 BAD
  慢閃次數回報（2=CRC、3=範圍、4=erase、5=未知、
  6=program、7=verify，計數後有 1.2 秒暗 pause），
  恆亮每秒暗 blip 才是 fault。clang -Werror + lld
  link 通過，未 arm-none-eabi-gcc build、未上板。

- v0.10（2026-12-26，v0.9 上板：仍卡 cmd_DeviceWrite 1%、
  LED 持續每秒四短閃、無 BAD 慢閃）：四短閃是等待燈，
  證明這次開機 send_device_info() 從未執行、沒有
  session；但 configurator 已過 InitFlash 在 retry
  DeviceWrite，板子與 host 對 session 狀態認知不一致
  （connect 與 write 之間板子 reset/重燒，或刷機中
  reset；確切觸發未確認）。v0.5 起 pre-BootInit 短命令
  一律沉默，於是每次 write retry 都無 ACK、無 BAD、
  等待燈永遠不變。修法 session recovery：CRC 正確的
  已知命令即證明是真 FC（DShot 垃圾過不了 CRC），
  直接建立 session 並回覆，不必等 BootInit；CRC 錯誤/
  未知命令 pre-session 仍沉默（保留 v0.5 教訓），
  CMD_RUN 仍需 session + 本 session 成功 PROG。
  Streaming decode pre-session 也啟用，否則
  SET_BUFFER+payload 黏成一長 burst 被整包丟棄。
  等待燈改每秒五短閃作 v0.10 標記，版本字串 V0.10、
  EEPROM byte 2 = 10。判讀：ST-LINK 燒
  bootloader.hex（每秒五短閃 = v0.10），configurator
  重新 connect 後刷 app.hex 應過 1%；接上 FC 開始
  刷機後 LED 應離開五短閃（session 500/500 或寫入
  圖案）。若仍卡且 LED 變 session/BAD 計數，數 BAD
  次數回報（2=CRC、3=範圍、4=erase、5=未知、
  6=program、7=verify）。clang -Werror + lld link
  通過（.text 0x158b、.file_name 0x0800DFE0），未
  arm-none-eabi-gcc build、未上板。
- v0.11（2026-12-26，v0.10 上板仍卡 cmd_DeviceWrite 1%；
  影片 LED 分析：100/100 ms ×6 是 app v0.10 開機標記，
  舊 app 還在、板子已跳進 app，BAD 次數看不到）：修兩個
  寫入 bug。(1) page 首 chunk 資料與 flash 相同就快速
  ACK、不 erase；configurator writeHex 不送
  DevicePageErase（官方 four_way.ts 核對），bootloader
  必須在 PROG 時 erase。重刷同一版 app 時首 chunk 相同、
  後續不同 chunk 直接 program 在舊資料上，每次 retry
  都 program/ECC 失敗。改 page 首 chunk 除非本 session
  已 erase 該 page（mask），一律 erase+重寫，retry 仍
  冪等；Betaflight BL_WriteFlash ACK 窗口是 500 ms
  （serial_4way_avrootloader.c），不是約 40 ms，
  erase+256 B 放得下。(2) partial payload 保留續收會把
  retry 的 SET_ADDRESS 吃成 payload 延續、相位鎖死；
  改 payload 首 byte 等 12 ms（FC 在 SET_BUFFER 後等
  4 ms 無 ACK）、後續 byte gap 只容許 2 ms，不完整
  payload 直接丟棄+BAD CRC、不續收。診斷：BAD 慢閃
  次數重複播放到下一個 ACK 為止；本 session 有寫入
  失敗時 CMD_RUN 不跳 app，失敗次數留在 LED 上可數。
  等待燈改每秒六短閃作 v0.11 標記，版本字串 V0.11、
  EEPROM byte 2 = 11。判讀：ST-LINK 燒 bootloader.hex
  （每秒六短閃 = v0.11），configurator 重新 connect 後
  刷 app.hex 應過 1% 連續跑。若仍卡，LED 會重複播
  BAD 次數（2=CRC、3=範圍、4=erase、5=未知、
  6=program、7=verify，計數後 1.2 秒暗 pause），
  數次數回報；不會再跳 app 蓋掉。clang -Werror + lld
  link 通過，未 arm-none-eabi-gcc build、未上板。
- v0.12（2026-12-26，app v0.15 上板 LED 頻率看不出
  明顯變化）：根因判讀——bootloader 從不自動跳 app，
  CMD_RUN 又只在本 session 成功 PROG 後才跳（v0.9），
  所以 reset/斷電重連後板子永遠停在 bootloader 等待
  燈、app 根本沒跑，油門怎麼調 LED 都不變。修：
  session 建立前偵測 PA15 快邊沿（DShot 邊沿間隔
  0.42–5µs；19200 passthrough bit 52µs、PWM 間隔
  ≥100µs），250µs 取樣內 ≥8 個 <10µs 間隔即自動
  跳有效 app；遇慢間隔立即結束取樣，passthrough
  至多損失開頭一兩個 edge（BootInit 前導零、簽名
  尾端不受影響）；session 建立後不再偵測，search/
  read/write 路徑不動。無有效 app 時沉默留在
  bootloader。等待燈改每秒七短閃（40ms）作 v0.12
  標記，版本字串 V0.12、EEPROM byte 2 = 12。判讀：
  ST-LINK 燒 bootloader.hex（每秒七短閃 = v0.12），
  configurator 刷 app.hex 後 reset/接 FC 送 DShot，
  應自動進 app（開機標記 200ms×4）再依 PWM 閃爍；
  configurator search/read/write 應與 v0.11 相同。
  clang -Werror + lld link 通過（.text 0x1737、
  .file_name 0x0800DFE0），未 arm-none-eabi-gcc
  build、未上板。
- v0.13: app v0.18 上板 PWM≤1100 沒恆亮、不接 FC 也快速閃爍（KKo 2026-12-26）。判讀：快速閃爍是 bootloader 等待燈（每秒七短閃），app 根本沒跑——v0.12 autojump 只認 DShot 快邊沿，且 receive_burst 在 idle-high（無 FC pull-up）/PWM 線上永遠 block 在 rx_one，檢查不再重跑。修：(1) PWM 家族脈衝偵測（idle-low ≥1ms 後 100–2200µs 高脈衝，200ms 內 3 個即跳 app；passthrough idle-high、最長低段 ~470µs 不可能觸發）；(2) 開機 3 秒內無 session 自動跳有效 app（無 FC → app 無邊沿圖案每 2 秒 1 閃）；configurator 須在上電/reset 後 3 秒內開始 BootInit search，session 建立後搜尋/read/write 不受影響；(3) pre-session rx_one idle 300ms timeout 回主迴圈重查。等待燈改每秒八短閃作 v0.13 標記，版本字串 V0.13、EEPROM byte 2 = 13。判讀：ST-LINK 燒 bootloader.hex（每秒八短閃），3 秒後應自動進 app（開機標記 300/200×6）；不接 FC = 每 2 秒 1 閃；PWM≤1100 恆亮。clang -Werror + lld 通過，未上板。
