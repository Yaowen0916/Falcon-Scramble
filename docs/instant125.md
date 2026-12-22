# Falcon Instant125 結論一頁（2026-12-22）

建築／船隻仍未畫出，儀表／HUD 已確認在跑。還沒起飛，不可宣稱起飛。

## 建築／船隻：無，證據

- 無鍵基準（重現 Instant124，probe 600s timeout 截在 tick48370／flip1864）：後段每 flip slot12 恰 22 筆、顏色只 117/122/136/137/143/144/146/147/148/149/186/204，小多邊形全是固定 x170–183 座艙／HUD；slot9/18/19 線全是顏色 58 的 HUD pitch ladder（y30/42/55/67/79）與顏色 147 固定標記，無移動中的小多邊形。
- 油門 '+'（scan13）＋上箭頭（scan72）脈衝路線：上箭頭是推桿（pitch -55→-88，下降更快；拉桿應是下箭頭 80，下段改），tick47243 在 OBJECTS 重載後撞未 seed 的 sec5 入口 pc=0xf30d。seed 後（sec5extra 4426→7885 條，+3459，unsupported 0）同路線越過，跑到 tick60617（far_call_to_unserved_segment，觸地／彈跳段 pitch 約 1093），MAPOBJ 於 tick50482 重載、OBJECTS 多次重載，高度欄（HUD x204,y94）11932 一路降到 324 再彈回 1196。
- 即使低到高度 324，slot12 仍每 flip 22 筆（另一頁偶 28 筆，仍全是地形色帶 117/118/122/136/137/146–149，無新顏色、無小物件多邊形）；slot9 抽樣幾何仍只有 HUD ladder 與固定標記。MAPOBJ 檔案本身有 128 cells、平均 405 B，物件資料存在，不是空檔。
- 根因未定，候選：scenery detail 設定低／關、MAPOBJ cell 選擇或 culling 把物件全拒、航線下方 cell 本來空。下一卡點：對照玩家地圖座標（slot10 debug 座標欄）與 MAPOBJ cell 選擇／culling 條件，並查 detail 設定來源；tick60617 的 unserved segment 是觸地段入口，優先級次之。

## 儀表／HUD：有

- 每 flip slot24 文字約 28 筆（顏色 58）：高度 x204,y94 隨下降即時變（11932→324），航向帶 22/23/24、pitch ladder 標籤 25/30/0/-5、ARM/SRM/99、1.0/.42/2.3 固定欄位、XXXX 佔位欄；x204,y88 的 59D0→41D0 欄位語意未確認，不宣稱是速度。
- slot18/19 pitch ladder 線、slot41 HUD bitmap（136,30）、slot21 HUD 符號、slot27 座艙 blit 7 處固定位置＋slot40 面板（244,156）每 flip 都在畫。座艙是原版 blit，不是 Chang 的新座艙圖套用。

## 工具與重現

- `tools/probe125.py`（env 同 Instant124；路線 B 加 `FALCON_KEY114_HOLD` 油門／方向脈衝，`PROBE_TIMEOUT=1500`，harness 以 `HARNESS116` 指定）、`tools/analyze125.py`、`tools/gen_sec5extra125.py`（entries 加 0xf30d）、`tools/scene125-falcon_menu_host.patch`（slot12/9/文字/blit census＋slot 計數，env `FALCON_SCENE124_LOG12=1 FALCON_SCENE125_LOG=1`；面積／x 範圍需另加 `FALCON_SCENE124=1`）。
- 重建：resident 用 Instant120 gen120、res_1a3/res_7f7/res_be7 用 Instant123 gen123、sec5extra 用本段 gen125（0xf30d seed）。未推 GitHub，無遊戲檔、無 generated code、無截圖。
