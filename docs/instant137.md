# Falcon Instant137 說明（2026-12-22）

## 結論先行

Instant136 的新停點 sec12 pc=0xF41 已補 seed（sec12 原本只 lift War Room 入口 0x8CC，現加 0xF41，reachable 625 指令），飛行段越過 tick18659 到 tick18742，slot12 多邊形 733→736，flip 仍 36（每 flip slot12 分布 52×11、7×23、0×2，與 Instant136 相同），還沒起飛，建築是否畫出仍未確認，culling 沒有改。0xF41 反組譯是鍵盤文字輸入迴圈（讀 resident 0x5969/0x5ADB 取鍵、Enter ah=0x1C 結束、字元存 ds:0xAD5 緩衝），不是飛行邏輯；它很快返回後，呼叫鏈進 resident overlay loader 0x7949，在 resident pc=0x5 未 lift 停住，參數 ax=0001、cx=ffff、ds=0000，明顯是飛行段結束後載入下一段時狀態不對。下一步查飛行段為何只轉 36 flip 就結束、loader 0x7949 的 ds/參數來源，而不是再 seed pc=0x5。

## 鍵盤中斷檢查

IRQ9 resident handler 0x5C0D 比照 IRQ8 改 sentinel 中斷框（env FALCON_F137_IRQ9_SENTINEL，值是 tick 門檻，patch 在 tools/patch_f137.py）：門檻 1（全程 sentinel）會在 tick340 早退，autokey 早期鍵盤路徑需要真實 return 框；門檻 18000（只飛行段 sentinel）與不開完全相同（tick18742、同停點），因為飛行段沒有鍵盤 IRQ 送達（irq9_delivered 只有早期 3 次）。另外在 tick18000 後注入 F/+/+/W/Enter 鍵，flip 反而從 36 縮到 14、slot12 736→582、同停點提前到 tick18691，表示目前鍵盤輸入會讓飛行段提早結束，鍵盤路徑還沒通，不能宣稱油門或起飛操作有效。

## 證據與重跑

對照組 noirq9 與 irq9late 兩跑結果逐項相同：driver 8376、slot73 48、slot74 624、SCENE124 best_nonhorizon=33768（flip2 page1）、S126HIST12 max=52。throttle 跑 driver 7496、slot12 582。停點 log：F135RESFAIL tick=18742 off=7949 err=target not lifted resident pc=0x5 ds=0000 ax=0001 cx=ffff，呼叫鏈 01a3:0fc1→0f54:7949→2aab:00ba→01a3:0cef→0f54:43d3 循環。重編：hidden_local/f137 跑 python3 tools/build_harness.py --work work --out menu_harness137 --jobs 2（sec12 header 已用 overlay_lift.py --section 12 --only-entries 0x8cc,0xf41 重生，generate_lifted.py 已同步）。重跑 tools/run137.py "$(cat tools/script137.txt)" irq9late 340 加 Instant136 全部 env 再加 FALCON_F137_IRQ9_SENTINEL=18000，約 179 秒。tools/ 只有自寫 script 與 patch，無遊戲檔、generated code、截圖。未推 GitHub。
