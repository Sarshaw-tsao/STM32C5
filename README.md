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
  HSIDIV3 48 MHz 更正見 IO 評估 §2.3），未上板。
- 下一步：燒最小 LED 映像驗證板子 → bitbang 單線 19200 →
  configurator 搜尋（先用上游原生 64K 等效佈局）→ 刷 fw。
