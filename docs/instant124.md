# Falcon Instant124 結論一頁（2026-12-22）

不墜地路線驗 scenery 像素：無鍵路線跑到 tick52001 仍在空中（高度欄 ds29w=0x110d，姿態 yaw/pitch/roll 約 10302/-54/0，driver 428530、flip 2297），未觸地、未墜毀。還沒起飛，不可宣稱起飛。

## 像素證據

- 地形 scenery 有畫出：slot12 多邊形每 flip 22 筆，顏色 117/118/122/135/136/137/143/144/146/147/148/149/152 為地形／座艙色；最佳幀（flip39，page0）視窗 y33–58 有顏色 136 共 5329 px、147 共 899 px，y59–112 有 147 共 8760 px、149 共 1858 px，天空地平線顏色 186 在 y0–32 共 9016 px。地平線 slot74 全程 rows 72891、pixels 18686693、abcd 0。
- 建築／船隻逐棟仍未確認：後段 flip>1000 的小 slot12 多邊形（area<1000、寬<120、y25–112）平均每 flip 2.23 筆，幾乎全是固定位置 x170–183、y89–111、area150、顏色 143/144 的座艙／HUD 元素，不是移動中的 scenery 物件；slot9 線條以顏色 58（HUD）為主。無鍵下降路線到高度欄 0x110d 仍未見建築／船隻小多邊形，不宣稱畫出。
- 頁面 RGB dump 因色盤未齊多為黑，改以索引像素（PGM，hidden_local，不交付）與 slot12 逐筆 census 為證。

## 工具與重現

- `tools/probe124.py`（env 配方同 Instant123，STOP_TICKS=52000，無鍵；harness 以 HARNESS116 指定）、`tools/scene124-falcon_menu_host.patch`（host slot12/slot9 census＋flip 索引頁擷取，env FALCON_SCENE124=1 FALCON_SCENE124_LOG12=1）。
- 重建注意：resident 必須用 Instant120 gen120 的 resident_tu.o（disp8 SMC 修正），用舊 gen26 resident 會停在 tick30902 clip loop；res_1a3/res_7f7/res_be7/sec5extra 用 Instant123 gen123 物件。
- 下一步：加油門／拉桿維持高度的路線飛向低空或城市區，再驗建築／船隻小多邊形；或查 MAPOBJ 物件 culling 為何未產生小多邊形。未推 GitHub，無遊戲檔、無 generated code。
